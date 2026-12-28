#!/usr/bin/env python3
"""Build a local compatibility pack for Android's x86 GLES 1.1 translator.

Usage: python build-tools/generate_android_gles1.py etmain/pak0.pk3 output-dir

Put the generated PK3 in xmod/ on the affected emulator and, for sv_pure 1,
on its test server. Keep it separate from the main release and other clients.
It contains local copies of shader scripts from the supplied ET base game.
"""
import argparse
import re
import struct
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


MAPS = ("battery", "fueldump", "goldrush", "oasis", "radar", "railgun")
OUTPUT = "zz_xmod_android_gles1.pk3"
# ET shader files have one level of nested stage blocks inside each material.
MATERIAL = re.compile(r"([^\s{}]+)\s*(\{(?:[^{}]|\{[^{}]*\})*\})")
STAGE = re.compile(r"\{[^{}]*\}")
COMMENT = re.compile(r"/\*.*?\*/|//[^\r\n]*", re.S)
IMPLICIT = re.compile(r"\bimplicit(map|mask)\s+(\S+)", re.I)
FILTER = re.compile(r"blendfunc\s+(?:filter|gl_dst_color\s+gl_zero|gl_zero\s+gl_src_color)\b", re.I)


def surfaces(bsp):
    """Return only materials actually used by the stock BSP's draw surfaces."""
    if bsp[:8] != b"IBSP\x2f\x00\x00\x00":
        raise ValueError("Expected an ET BSP (version 47)")

    def lump(index):
        offset, size = struct.unpack_from("<II", bsp, 8 + 8 * index)
        if offset + size > len(bsp):
            raise ValueError("Truncated BSP lump")
        return memoryview(bsp)[offset:offset + size]

    names = [name.split(b"\0")[0].decode("ascii").lower()
             for (name,) in struct.iter_unpack("<64s8x", lump(1))]
    # dsurface_t (104 bytes): shaderNum at 0, lightmapNum at 28.
    for index, lightmap in struct.iter_unpack("<I24xi72x", lump(13)):
        name = names[index]
        if name.startswith(("textures/", "models/mapobjects/")):
            yield name, lightmap >= 0


def adapt(name, body, lightmapped, files):
    implicit = IMPLICIT.search(body)
    if implicit:
        image = implicit[2] if implicit[2] != "-" else name
        stem = re.sub(r"\.(jpg|tga)$", "", image.lower())
        if not any(stem + ext in files for ext in (".tga", ".jpg")):
            return None
        if implicit[1].lower() == "mask" and not lightmapped:
            # The emulator paints the transparent part of cutouts as solid.
            cull = "" if re.search(r"\bcull\s+", body, re.I) else "cull disable\n"
            stages = cull + "{\n map %s\n rgbGen exactVertex\n blendFunc blend\n}" % image
        elif implicit[1].lower() == "map" and lightmapped:
            # Keep ET's lightmap and base texture. The second pass must have a
            # distinct depth state so CollapseMultitexture cannot merge them.
            stages = ("{\n map $lightmap\n rgbGen identity\n}\n"
                      "{\n map %s\n rgbGen identity\n blendFunc filter\n depthFunc equal\n}" % image)
        else:
            return None
        return body[:implicit.start()] + stages + body[implicit.end():]

    # Preserve material-specific details and skip special passes such as water.
    stages = list(STAGE.finditer(body))
    if not lightmapped or len(stages) < 2:
        return None
    first, second = stages[:2]
    if "$lightmap" not in (first[0] + second[0]).lower():
        return None
    if re.search("depthFunc|alphaFunc|blendFunc", first[0], re.I):
        return None
    if re.search("depthFunc|alphaFunc", second[0], re.I) or not FILTER.search(second[0]):
        return None
    pos = second.start() + 1
    return body[:pos] + "\n depthFunc equal\n" + body[pos:]


def generate(source, destination):
    if source.resolve() == destination.resolve():
        raise ValueError("Refusing to overwrite the input archive")
    output = {}
    lit_names, masked_names = set(), set()
    with ZipFile(source) as pak:
        files = {path.lower(): path for path in pak.namelist()}
        materials = {}
        for level in MAPS:
            for name, lit in surfaces(pak.read(files[f"maps/{level}.bsp"])):
                materials[name] = materials.get(name, False) or lit

        seen = set()
        for path in sorted(files):
            if not re.fullmatch(r"scripts/[\w.-]+\.shader", path):
                continue
            original = pak.read(files[path]).decode("latin1")
            # Mask comments without moving offsets. Preserve unrelated shader
            # definitions byte-for-byte, including comments and line endings.
            parsed = COMMENT.sub(lambda m: " " * len(m[0]), original)
            changes = []
            for match in MATERIAL.finditer(parsed):
                name = match[1].lower()
                if name not in materials:
                    continue
                seen.add(name)
                body = adapt(name, match[2], materials[name], files)
                if body is not None:
                    (lit_names if materials[name] else masked_names).add(name)
                    changes.append((match.start(2), match.end(2), body))
            if changes:
                # A second script with the same material name can lose to
                # pak0's definition. Override its virtual file in this pack.
                for start, end, body in reversed(changes):
                    original = original[:start] + body + original[end:]
                output[path] = original.encode("latin1")

        implicit = []
        for name in sorted(materials.keys() - seen):
            if not materials[name]:
                continue
            body = adapt(name, "{\nimplicitMap -\n}", True, files)
            if body is not None:
                lit_names.add(name)
                implicit.append(f"{name}\n{body}\n")
        if implicit:
            output["scripts/xmod_android_gles1.shader"] = "\n".join(implicit).encode("ascii")

    if not lit_names or not masked_names:
        raise ValueError("No compatible ET materials found")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(destination, "w") as archive:
        for path, data in sorted(output.items()):
            archive.writestr(ZipInfo(path), data, compress_type=ZIP_DEFLATED)
    print(f"{destination}: {len(lit_names)} lightmapped, {len(masked_names)} masked materials")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pak0", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.pak0, args.output / OUTPUT)
