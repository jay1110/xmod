"""Preview an offline N!tmod migration or publish a new Xmod SQLite database."""
import argparse
import base64
from collections import Counter, defaultdict
from contextlib import closing
import csv
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import sqlite3
import struct
import sys
import tempfile
import time
import zlib
from zoneinfo import ZoneInfo, ZoneInfoNotFoundError


def read_csv(path, columns):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != columns.split():
            raise ValueError(f"{path.name}: expected columns {columns}")
        for row in reader:
            if None in row or None in row.values():
                raise ValueError(f"{path.name}: malformed row {reader.line_num}")
            yield [value.strip() for value in row.values()]


def read_ids(path):
    ids, targets = {}, set()
    for old, new in read_csv(path, "nitmod_guid xmod_guid"):
        old = old.lower()
        if not re.fullmatch("[0-9a-f]{32}", old) or not re.fullmatch("[0-9a-fA-F]{40}", new):
            raise ValueError("Both account identifiers must be full hexadecimal GUIDs")
        if old in ids or new.lower() in targets:
            raise ValueError("Duplicate account in GUID mapping")
        ids[old] = new
        targets.add(new.lower())
    if not ids:
        raise ValueError("Empty GUID mapping")
    return ids


def flags(value):
    return tuple(sorted(set((value or "").split())))


def level_definitions(path):
    # Both files use one key per line. Only the original uses star delimiters.
    records = {}
    number = None
    for line in path.read_text(encoding="latin-1").splitlines():
        line = line.partition("#")[0].partition("//")[0].strip()
        if line == "**********":
            number = None
        key, sep, value = line.partition("=")
        if not sep:
            continue
        key, value = key.strip().lower(), value.strip().strip('"')
        if key == "level":
            number = int(value)
            if number in records:
                raise ValueError(f"Duplicate level {number} in {path.name}")
            records[number] = {}
        elif key in ("flags", "acl"):
            if number is None or key in records[number]:
                raise ValueError(f"Misplaced {key} in {path.name}")
            records[number][key] = value
    if not records:
        raise ValueError(f"No levels found in {path.name}")
    return records


def roles(args):
    legacy = level_definitions(args.nitmod_levels)
    target = level_definitions(args.xmod_levels)
    mapping = {}
    for number, inherited, extra, dest in read_csv(args.roles, "nitmod_level level_flags user_flags xmod_level"):
        number, dest = int(number), int(dest)
        key = (number, flags(extra))
        if number not in legacy or flags(legacy[number].get("flags")) != flags(inherited):
            raise ValueError(f"N!tmod level {number}: inherited flags differ from reviewed role")
        if key in mapping or dest not in target or not 0 <= dest <= 998:
            raise ValueError(f"Duplicate role or unavailable Xmod level {dest}")
        mapping[key] = dest
        print(f"Role {number} [{inherited}] + [{extra}] -> {dest} [{target[dest].get('acl', '')}]")
    return mapping


def encode_xp(encoded, guid):
    if not encoded:
        return None
    text = base64.b64decode(encoded, validate=True).decode("ascii").strip("\\")
    parts = text.split("\\")
    skills = {}
    for key, value in zip(parts[::2], parts[1::2]):
        key = key.upper()
        if key in skills or not re.fullmatch(r"S[0-6]", key) or not re.fullmatch(r"-?\d{1,10}", value):
            raise ValueError("Invalid N!tmod XP field")
        skills[key] = int(value)
    if len(parts) != 14 or len(skills) != 7:
        raise ValueError("Incomplete N!tmod XP")
    if any(not -2147483648 <= n <= 2147483647 for n in [*skills.values(), sum(skills.values())]):
        raise ValueError("Incomplete or out-of-range N!tmod XP")
    crc = zlib.crc32(guid.encode("ascii"), 0xffffffff) ^ 0xffffffff
    data = struct.pack("<7fI", *(skills[f"S{i}"] for i in range(7)), crc)
    mask = bytes.fromhex("532197b4e600e923ea1fdf7d46c985dcfede2352679f31093e0cc35ef2a9089c")
    return base64.b64encode(bytes(x ^ y for x, y in zip(data, mask))).decode("ascii")


def safe_text(value):
    value = value or ""
    if not isinstance(value, str) or re.search(r'[\x00-\x1f\x7f"]', value):
        raise ValueError("Invalid text in a selected source record")
    return value


def issue_time(value, tz):
    local = datetime.strptime(value, "%m/%d/%y %H:%M:%S")
    first = local.replace(tzinfo=tz)
    if first.utcoffset() != first.replace(fold=1).utcoffset():
        raise ValueError(f"Ambiguous or missing local penalty time {value}; verify its UTC offset")
    return first


def readonly(path):
    db = sqlite3.connect(path.resolve(strict=True).as_uri() + "?mode=ro", uri=True)
    db.row_factory = sqlite3.Row
    db.execute("PRAGMA query_only=ON")
    return db


def fingerprint(*values):
    return hashlib.sha256(json.dumps(values, separators=(",", ":")).encode()).hexdigest()


def migrate(source, db, ids, policies, offset, update):
    counts = Counter()
    seen, suffixes = set(), defaultdict(set)
    db.execute("""CREATE TABLE IF NOT EXISTS nitmod_imports (
        entry TEXT PRIMARY KEY, target_guid TEXT NOT NULL, content TEXT NOT NULL)""")

    def fresh(entry, guid, content):
        saved = db.execute("SELECT target_guid,content FROM nitmod_imports WHERE entry=?", (entry,)).fetchone()
        if saved:
            if saved != (guid, content):
                raise ValueError("Previously imported record or mapping changed; review the original snapshot")
            counts["previously imported"] += 1
            return False
        db.execute("INSERT INTO nitmod_imports VALUES (?,?,?)", (entry, guid, content))
        return True

    for r in source.execute("SELECT rowid, guid, name, level, flags, xp, timestamp FROM users ORDER BY rowid"):
        old = (r["guid"] or "").lower()
        if len(old) == 32:
            suffixes[old[-8:]].add(old)
        if old not in ids:
            counts["unmapped accounts"] += 1
            continue
        if old in seen:
            raise ValueError(f"Duplicate source account at row {r[0]}")
        seen.add(old)
        guid = ids[old]
        key = (r["level"], flags(r["flags"]))
        if key not in policies:
            raise ValueError(f"Unreviewed source role at user row {r[0]}: level={key[0]}, flags={key[1]}")
        level = policies[key]
        stamp = int(r["timestamp"] or 0)
        if stamp < 0:
            raise ValueError(f"Invalid timestamp at user row {r[0]}")
        name = safe_text(r["name"])
        xp = encode_xp(r["xp"], guid)
        if not fresh("user:" + old, guid, fingerprint(name, level, xp, stamp)):
            continue
        existing = db.execute("SELECT guid FROM users WHERE lower(guid)=lower(?)", (guid,)).fetchall()
        if len(existing) > 1 or (existing and existing[0][0] != guid):
            raise ValueError(f"Ambiguous target GUID spelling at user row {r[0]}")
        if existing and not update:
            raise ValueError(f"Target account already exists at user row {r[0]}; review --update-existing")
        if existing:
            db.execute("""UPDATE users SET level=?, lastSeen=max(coalesce(lastSeen,0),?),
                xp_skills=coalesce(?,xp_skills), xp_saved_at=CASE WHEN ? IS NULL THEN xp_saved_at ELSE ? END
                WHERE guid=?""", (level, stamp, xp, xp, stamp, guid))
            counts["updated accounts"] += 1
        else:
            db.execute("INSERT INTO users(guid,name,level,lastSeen,xp_skills,xp_saved_at) VALUES (?,?,?,?,?,?)",
                       (guid, name, level, stamp, xp, stamp if xp else None))
            counts["new accounts"] += 1
    for short, group in sorted(suffixes.items()):
        if len(group) > 1:
            print(f"Short ID {short}: {len(group)} different full GUIDs")
    now = int(time.time())
    for table, actor in (("bans", "banner"), ("mutes", "muter")):
        for r in source.execute(f"SELECT rowid,guid,name,reason,made,expires,{actor} FROM {table} ORDER BY rowid"):
            old = (r["guid"] or "").lower()
            expires = int(r["expires"])
            if expires < 0:
                raise ValueError(f"Invalid expiry at {table} row {r[0]}")
            if expires and expires <= now:
                counts["expired " + table] += 1
                continue
            if old not in ids:
                counts["unmapped active " + table] += 1
                continue
            seen.add(old)
            guid = ids[old]
            made = issue_time(r["made"], offset)
            name, reason, authority = map(safe_text, (r["name"], r["reason"], r[actor]))
            signature = fingerprint(table, old, r["made"], expires, name, reason, authority)
            if not fresh(signature, guid, str(int(made.timestamp()))):
                continue
            if table == "bans":
                db.execute("""INSERT INTO bans(guid,name,reason,banned_by,ban_date,expires)
                    VALUES (?,?,?,?,?,?)""", (guid, name, reason, authority,
                    made.astimezone(timezone.utc).strftime("%Y-%m-%d %H:%M:%S"), expires))
            else:
                current = db.execute("SELECT muted,muteExpiry FROM users WHERE guid=?", (guid,)).fetchone()
                if not current:
                    raise ValueError(f"No target account for mute at row {r[0]}")
                if current[0] and (not current[1] or (expires and current[1] >= expires)):
                    counts["retained stronger/equal mutes"] += 1
                    continue
                db.execute("""UPDATE users SET muted=1,muteTime=?,muteExpiry=?,muteReason=?,muteAuthority=?
                    WHERE guid=?""", (int(made.timestamp()), expires, reason, authority, guid))
            counts["imported " + table] += 1
    if set(ids) - seen:
        raise ValueError(f"{len(set(ids) - seen)} mapped GUID(s) absent from accounts and active penalties")
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("source", "target", "ids", "roles", "nitmod-levels", "xmod-levels"):
        parser.add_argument("--" + name, required=True, type=Path)
    zones = parser.add_mutually_exclusive_group(required=True)
    zones.add_argument("--timezone", help="Historical IANA timezone, e.g. Europe/Berlin")
    zones.add_argument("--utc-offset", help="N!tmod penalty issue time offset, e.g. +0100")
    parser.add_argument("--output", type=Path, help="Publish to this new file. Default: dry run.")
    parser.add_argument("--update-existing", action="store_true", help="Replace reviewed target roles and imported XP")
    parser.add_argument("--allow-unmapped", action="store_true", help="Publish only the selected account GUIDs")
    args = parser.parse_args()
    offset = ZoneInfo(args.timezone) if args.timezone else datetime.strptime(args.utc_offset, "%z").tzinfo
    ids, policies = read_ids(args.ids), roles(args)
    if args.source.samefile(args.target):
        raise ValueError("Source and target must be separate databases")
    if args.output and args.output.exists():
        raise FileExistsError(args.output)
    with tempfile.TemporaryDirectory(dir=args.output.parent if args.output else None) as temp:
        result = Path(temp) / "migration.sqlite"
        with closing(readonly(args.source)) as source, closing(sqlite3.connect(result)) as db:
            with closing(readonly(args.target)) as target:
                target.backup(db)
            db.execute("PRAGMA journal_mode=DELETE")
            db.execute("PRAGMA foreign_keys=ON")
            source.execute("BEGIN")
            with db:
                db.execute("BEGIN IMMEDIATE")
                counts = migrate(source, db, ids, policies, offset, args.update_existing)
                if db.execute("PRAGMA integrity_check").fetchall() != [("ok",)] or db.execute("PRAGMA foreign_key_check").fetchone():
                    raise ValueError("Target snapshot failed SQLite integrity checks")
        for label, count in sorted(counts.items()):
            print(f"{label}: {count}")
        if args.output:
            if not args.allow_unmapped and any(n for k, n in counts.items() if k.startswith("unmapped")):
                raise ValueError("Unmapped records; review the dry run before selecting --allow-unmapped")
            # Publish atomically without replacing a file another import may have just created.
            os.link(result, args.output)
            print(f"Published {args.output}")
        else:
            print("Dry run complete; both input databases are unchanged.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, sqlite3.Error, ValueError, ZoneInfoNotFoundError) as error:
        sys.exit(f"Migration stopped: {error}")
