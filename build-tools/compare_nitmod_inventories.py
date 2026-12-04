"""Reproduce the Nitmod/Xmod inventory from public project sources and local original artifacts."""
import argparse
import ast
import csv
import hashlib
import re
import struct
import zipfile
from collections import Counter, defaultdict
from pathlib import Path

import generate_server_configs as configs

ROOT = Path(__file__).resolve().parents[1]
MODULES = {"qagame": "game", "cgame": "cgame", "ui": "ui"}
IDENTIFIER = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
STRING = configs.STRING


def csv_rows(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def write_table(out, name, columns, rows):
    with (out / name).open("w", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(columns)
        writer.writerows(rows)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def verify_original_tables(nit):
    """Validate the reference rows against the actual little-endian i386 ELF images."""
    ref = nit / "reference/current-status"
    cvars = csv_rows(ref / "cvars.csv")
    symbols = csv_rows(ref / "original-symbols.csv")
    for module in MODULES:
        image = (nit / "original_nitmod_shared_objects_32bit" / f"{module}.mp.i386.so").read_bytes()
        if image[:6] != b"\x7fELF\x01\x01" or struct.unpack_from("<H", image, 18)[0] != 3:
            raise ValueError(f"{module}: expected ELF32 i386, little endian")
        phoff, shoff = struct.unpack_from("<II", image, 28)
        phsize, phcount, shsize, shcount = struct.unpack_from("<4H", image, 42)
        segments = [struct.unpack_from("<8I", image, phoff + i * phsize) for i in range(phcount)]
        sections = [struct.unpack_from("<10I", image, shoff + i * shsize) for i in range(shcount)]

        def file_offset(address):
            for kind, offset, virtual, _, size, *_ in segments:
                if kind == 1 and virtual <= address < virtual + size:
                    return offset + address - virtual
            raise ValueError(f"{module}: registration address {address:#x} is outside file-backed segments")

        def string_at(offset):
            return image[offset:image.index(0, offset)].decode("latin-1")

        def pointed_string(address):
            return string_at(file_offset(address)) if address else ""

        for row in (r for r in cvars if r["module"] == module):
            offset = file_offset(int(row["address"], 16))
            _, name, default, flags = struct.unpack_from("<4I", image, offset)
            if (pointed_string(name), pointed_string(default), flags) != (row["name"], row["default"], int(row["flags"])):
                raise ValueError(f"{module}: cvar mismatch at {row['address']} ({row['name']})")

        functions = set()
        for _, section_type, _, _, offset, size, link, _, _, stride in sections:
            if section_type != 2:  # SHT_SYMTAB links to its associated string table.
                continue
            strings_offset = sections[link][4]
            for position in range(offset, offset + size, stride):
                name, address, _, info, _, section = struct.unpack_from("<3IBBH", image, position)
                if section and info & 15 == 2:  # Defined STT_FUNC
                    functions.add((string_at(strings_offset + name), address))
        for row in (r for r in symbols if r["component"] == module):
            if (row["function"], int(row["address"], 16)) not in functions:
                raise ValueError(f"{module}: original symbol mismatch for {row['function']}")
    print(f"Original ELF tables verified: {len(cvars)} registrations and {len(symbols)} named symbols")


def xmod_sources():
    paths = sorted(p for p in (ROOT / "src").rglob("*")
                   if p.suffix in {".c", ".cpp", ".h", ".inc"}
                   and p.relative_to(ROOT / "src").parts[0] != "jsoncpp")
    words, calls = {}, {}
    for p in paths:
        name = p.relative_to(ROOT).as_posix()
        contents = configs.without_comments(p.read_text(encoding="utf-8", errors="replace"))
        for lineno, line in enumerate(contents.splitlines(), 1):
            for token in IDENTIFIER.findall(line):
                words.setdefault(token.lower(), (name, lineno))
            if p.suffix in {".cpp", ".c", ".inc"}:
                for match in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", line):
                    calls.setdefault(match[1], (name, lineno))
    return words, calls


def source_location(entry):
    if not entry:
        return ""
    filename, line = entry
    return f"{filename}:{line}" if line else filename


def unquote(raw):
    return ast.literal_eval(raw) if raw.startswith('"') else raw


def xmod_registrations():
    byname = defaultdict(list)

    def put(module, name, value, flags, source, line):
        entry = (module, str(value), flags, source_location((source, line)))
        if entry not in byname[name.lower()]:
            byname[name.lower()].append(entry)

    for item in configs.registrations():
        put("qagame", item.name, item.default, item.flags, item.source, item.line)
    definitions = (ROOT / "src/bgame/bg_public.h").read_text(encoding="utf-8")
    constants = {name: unquote(value) for name, value in re.findall(
        r"^#define\s+(\w+)\s+(" + STRING + r")", definitions, re.M)}
    for module, filename in (("cgame", "cg_main.cpp"), ("ui", "ui_main.cpp")):
        path = f"src/{module}/{filename}"
        source = configs.without_comments((ROOT / path).read_text(encoding="utf-8"))
        begin = source.index("cvarTable[]")
        end = source.index("\n};", begin)
        table = source[begin:end]
        pattern = r'\{\s*[^,{}]+,\s*"(\w*)"\s*,\s*(' + STRING + r'|\w+)\s*,\s*([^,}]+)'
        matches = list(re.finditer(pattern, table))
        if table.count("{") - 1 != len(matches):
            raise ValueError(f"Unparsed cvar table in {path}")
        for m in matches:
            if not m[1]:  # Private VM handles without public cvar names.
                continue
            put(module, m[1], constants.get(m[2], unquote(m[2])), m[3].strip(),
                path, source.count("\n", 0, begin + m.start()) + 1)
        path = f"src/{module}/static.cpp"
        source = configs.without_comments((ROOT / path).read_text(encoding="utf-8", errors="replace"))
        for m in re.finditer(r'\bCvar\s+\w+\s*\(\s*"(\w+)"\s*,\s*(' + STRING + r')\s*([^;]*?)\);', source):
            put(module, m[1], unquote(m[2]), m[3].lstrip(" ,") or "0", path, source.count("\n", 0, m.start()) + 1)
    # Capture literal registrations outside the three main tables as well.
    pattern = r'\btrap_Cvar_Register\s*\(\s*[^,]+,\s*"(\w+)"\s*,\s*(' + STRING + r')\s*,\s*([^;)]+)\)'
    for module, folder in MODULES.items():
        for p in sorted((ROOT / "src" / folder).rglob("*.cpp")):
            source = configs.without_comments(p.read_text(encoding="utf-8", errors="replace"))
            for m in re.finditer(pattern, source):
                put(module, m[1], unquote(m[2]), m[3].strip(), p.relative_to(ROOT).as_posix(), source.count("\n", 0, m.start()) + 1)
    return byname


def settings(out, nit, words, catalog):
    ref = nit / "reference/current-status"
    website = {row["name"].lower(): row for row in csv_rows(ref / "website-cvar-queue.csv")}
    original = csv_rows(ref / "cvars.csv")
    raw_aliases = {
        "n_SQLiteDBPath": "g_userConfig", "n_mapRecords": "g_mapRecords",
        "shoutcastPassword": "g_shoutcastpassword", "n_LogCurrentTime": "g_logOptions",
        "n_NxAC": "jxac_enable", "n_NxAC_CvarScan": "jxac_cvarScan",
        "n_NxAC_CvarScanWait": "jxac_cvarScanWait", "n_NxAC_CvarScanDelay": "jxac_cvarScanDelay",
        "n_NxAC_CvarScanInterval": "jxac_cvarScanInterval", "n_NxAC_CvarScanMaxWarnings": "jxac_cvarScanMaxWarnings",
        "cg_drawTime": "cg_drawClock", "sv_NxAC": "jxac_enable",
        "skill_battlesense": "g_levels_battlesense", "skill_lightweapons": "g_levels_lightweapons",
        "skill_covertops": "g_levels_covertops", "g_healthCabinetTime": "g_healthRechargeTime",
        "g_ammoCabinetTime": "g_ammoRechargeTime", "g_msgs": "g_banners",
        "g_throwDistance": "g_packDistance", "g_logAdmin": "g_adminLog",
        "g_constructiblexpsharing": "g_engineers", "g_XPSaveMaxAge": "g_xpSaveTimeout",
        "g_minHits": "g_teamDamageMinHits", "g_defaultMute": "g_muteTime",
    }
    aliases = {k.lower(): v for k, v in raw_aliases.items()}
    outrows = []
    for row in sorted(original, key=lambda x: (x["name"].lower(), x["module"], x["address"])):
        name, module = row["name"], row["module"]
        key = name.lower()
        allregs = catalog.get(key, [])
        same = [item for item in allregs if item[0] == module]
        entries = same or allregs
        alt = aliases.get(key, "")
        if not alt and key.startswith("n_") and "g_" + key[2:] in catalog:
            alt = "g_" + name[2:]
        if alt and (alt.lower() not in catalog or alt.lower() == key):
            alt = ""
        if not key:
            status = "anonymer VM-Tabelleneintrag"
        elif same:
            status = "im selben Modul registriert"
        elif allregs:
            status = "in anderem Modul registriert"
        elif alt:
            status = "anders benannter Vergleichskandidat"
        elif key in words:
            status = "nur Namensfund im Quelltext"
        else:
            status = "kein gleichnamiger Quellfund"
        if not entries and alt:
            entries = catalog[alt.lower()]
        nit_default = row["default"]
        if any(item[1] == nit_default for item in same):
            equality = "gleich"
        elif any(item[1] == "<build-dependent>" or item[1].startswith("MATCH_") for item in same):
            equality = "Ausdruck/buildabhängig"
        else:
            equality = "abweichend" if same else ""
        evidence = website.get(key, {}).get("evidence_reports", "")
        def values(column):
            return " / ".join(dict.fromkeys(item[column] for item in entries))
        outrows.append((name, module, row["address"], nit_default, row["flags"], "ja" if key in website else "",
                        status, alt, equality, values(1), values(0), values(2),
                        values(3) or source_location(words.get(key)), evidence))
    write_table(out, "cvars.csv",
                ("Nitmod-Name", "Originalmodul", "Tabellenadresse im Referenzexport", "Nitmod-Default",
                 "Nitmod-Flags (numerisch)", "Betreiberliste", "Xmod-Namensbefund", "Vergleichskandidat ohne Paritätszusage",
                 "Default-Text bei gleichem Modul", "Xmod-Default/Ausdruck", "Xmod-Modul", "Xmod-Flags", "Xmod-Fundstelle",
                 "Belege zur Betreiber-Cvar unter nitmod-master/reference/"), outrows)
    print("Cvars", len(original), len({r[0].lower() for r in outrows}), Counter(r[6] for r in outrows), Counter(r[8] for r in outrows))


def package_map(path):
    with zipfile.ZipFile(path) as archive:
        result = {}
        for file in archive.infolist():
            if file.is_dir():
                continue
            key = file.filename.replace("\\", "/").casefold()
            if key in result:
                raise ValueError(f"Ambiguous package key {key} in {path.name}")
            result[key] = (file.filename, sha(archive.read(file)))
    return result


def packtree(path):
    return {f.relative_to(path).as_posix().casefold(): (f.relative_to(path).as_posix(), sha(f.read_bytes()))
            for f in path.rglob("*") if f.is_file() and f.name not in {"pak.defs", "pak.rules"}}


def asset_result(member, index):
    name, digest = member
    match = index.get(name.casefold())
    if not match:
        return "Pfad fehlt"
    return "bytegleich" if match[1] == digest else "anderer Inhalt"


def assets(out, nit, original, xrelease, etmain):
    stock = {}
    for filename in ("pak0.pk3", "pak1.pk3", "pak2.pk3"):
        for key, entry in package_map(etmain / filename).items():
            stock[key] = (filename, entry[1])
    original_files = package_map(original)
    indexes = (packtree(nit / "pak"), packtree(ROOT / "pak"), package_map(xrelease))
    rows = []
    for member in sorted(original_files.values(), key=lambda entry: entry[0].casefold()):
        name, digest = member
        other_names = [p for p, h in indexes[1].values() if h == digest and p.casefold() != name.casefold()]
        base = stock.get(name.casefold())
        rows.append((name, digest, *(asset_result(member, index) for index in indexes),
                     base[0] if base else "", asset_result(member, stock), " | ".join(sorted(other_names))))
    write_table(out, "paketpfade.csv",
                ("Nitmod-Originalpfad", "SHA-256 Originaleintrag", "Nitmod-Port pak/", "Xmod pak/",
                 "Xmod 2.0.5 Windows-Test-PK3", "ET-Basispaket mit diesem Pfad", "Inhalt der ET-Basis gegenüber Nitmod",
                 "Bytegleich an anderem Xmod-Quellpfad"), rows)
    print("PK3", len(rows), [Counter(r[i] for r in rows) for i in range(2, 5)])


def symbols(out, nit, calls):
    original = csv_rows(nit / "reference/current-status/original-symbols.csv")
    rows = []
    for sym in sorted(original, key=lambda x: (x["component"], x["function"].casefold(), x["address"])):
        name = sym["function"]
        stem = re.sub(r"\.(?:isra|constprop|part)\.\d+.*$", "", name)
        location = calls.get(name) or calls.get(stem)
        rows.append((sym["component"], name, "gleichnamiger Codeverweis" if location else "keine Namenszuordnung",
                     source_location(location), sym["address"], sym["status"]))
    write_table(out, "symbolindex.csv", ("Nitmod-Originalmodul", "Originalsymbol", "Suchbefund", "Erster Xmod-Codeverweis",
                "Originaladresse im Symbolindex", "Zuordnungsstand der Nitmod-Rekonstruktion"), rows)
    print("Symbols", len(rows), Counter(r[2] for r in rows))


def named_tables(out, nit):
    rows = []
    for label, file, table in (("Spawnklasse", "game/g_spawn", "spawns"),
                               ("Mapskript-Aktion", "game/g_script", "gScriptActions"),
                               ("Mapskript-Ereignis", "game/g_script", "gScriptEvents"),
                               ("Client-Konsolentabelle", "cgame/cg_consolecmds", "commands")):
        found = []
        for root, relative in ((nit, "src_2.60/" + file + ".c"), (ROOT, "src/" + file + ".cpp")):
            source = configs.without_comments((root / relative).read_text(encoding="utf-8", errors="replace"))
            start = re.search(r"\b" + table + r"\[\]\s*=\s*\{", source).end()
            body = source[start:source.index("\n};", start)]
            registry = {}
            for entry in re.finditer(r'\{\s*"([^"]+)"\s*,\s*(\w+)', body):
                registry[entry[1].casefold()] = (entry[1], entry[2], source_location(
                    (relative, source.count("\n", 0, start + entry.start()) + 1)))
            if not registry:
                raise ValueError(f"No {table} entries in {relative}")
            found.append(registry)
        for key, (name, handler, link) in sorted(found[0].items()):
            other = found[1].get(key)
            rows.append((label, name, handler, link, other[1] if other else "", other[2] if other else ""))
    write_table(out, "skript-und-clientregister.csv", ("Register", "Nitmod-Name", "Nitmod-Port Handler",
                "Nitmod-Port Fundstelle", "Xmod Handler mit gleichem Schlüssel", "Xmod Fundstelle"), rows)
    print("Registry keys", Counter(row[0] for row in rows), "absent", Counter(row[0] for row in rows if not row[4]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("nitmod", type=Path)
    parser.add_argument("original_pk3", type=Path)
    parser.add_argument("xmod_pk3", type=Path)
    parser.add_argument("etmain", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    verify_original_tables(args.nitmod)
    words, calls = xmod_sources()
    settings(args.output, args.nitmod, words, xmod_registrations())
    assets(args.output, args.nitmod, args.original_pk3, args.xmod_pk3, args.etmain)
    symbols(args.output, args.nitmod, calls)
    named_tables(args.output, args.nitmod)


if __name__ == "__main__":
    main()

