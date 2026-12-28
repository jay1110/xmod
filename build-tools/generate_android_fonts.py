#!/usr/bin/env python3
"""Build the Android console fonts from an ETLegacy 2.86.2 APK (Pillow 13).

Usage: python build-tools/generate_android_fonts.py ETLegacy.apk output-dir

Check the generated xmod/ files into pak/. Install the legacy/ PK3 only on
Android clients that start in Legacy before switching to Xmod. The engine
loads its console fonts once in each game directory.
"""
import argparse
import io
import struct
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

from PIL import Image, ImageFont


GLYPH = struct.Struct("<7i4fi32s")
SIZE = 24  # 16 pt at 108 dpi. The engine scales the atlas using glyphScale.
FACES = {"JetBrainsMono-SemiBold": "etl_console", "ETL-icon-font": "etl_icons"}


def atlas(ttf, face, page):
    font = ImageFont.truetype(io.BytesIO(ttf), SIZE, layout_engine=ImageFont.Layout.BASIC)
    side = 512
    alpha = Image.new("L", (side, side))
    table = bytearray()
    shader = "fonts/" + page
    for code in range(256):
        # The console reserves the low 32 values for status icons.
        char = chr(code)
        mask, (left, top) = font.getmask2(char, mode="L", anchor="ls")
        w, h = mask.size
        x, y = 32 * (code % 16) + 1, 32 * (code // 16) + 1
        if w > 30 or h > 30:
            raise ValueError(f"{face} glyph {code} does not fit in the atlas")
        if w and h:
            alpha.paste(Image.frombytes("L", (w, h), bytes(mask)), (x, y))
        table.extend(GLYPH.pack(h, -top, 0, left, round(font.getlength(char)) + 1,
                                w, h, x / side, y / side, (x + w) / side, (y + h) / side,
                                0, shader.encode("ascii")))
    name = f"fonts/{face}_16.dat"
    table.extend(struct.pack("<f64s", 48.0 / SIZE, name.encode("ascii")))
    image = Image.new("RGBA", alpha.size, "white")
    image.putalpha(alpha)
    out = io.BytesIO()
    image.save(out, format="TGA", compression="tga_rle")
    return {name: bytes(table), shader + ".tga": out.getvalue()}


def build(apk, output):
    with ZipFile(apk) as app:
        source = app.read("assets/legacy_v2.86.2.pk3")
    with ZipFile(io.BytesIO(source)) as legacy:
        files = {}
        for face, page in FACES.items():
            files.update(atlas(legacy.read("fonts/" + face + ".ttf"), face, page))
        files["fonts/LICENSE-ETL-console.txt"] = (
            b"JetBrains Mono SemiBold\nCopyright 2020 The JetBrains Mono Project Authors "
            b"(https://github.com/JetBrains/JetBrainsMono)\n\n"
            b"ETL-icon-font and objective_red/blue sprites from ETLegacy 2.86.2\n"
            b"ETL-icon-font copyright (c) 2022, ET:Legacy Team\n\n"
            b"License for JetBrains Mono\n" + legacy.read("fonts/SIL Open Font License.txt"))
        for color in ("blue", "red"):
            name = f"sprites/objective_{color}.tga"
            (output / "xmod/sprites").mkdir(parents=True, exist_ok=True)
            (output / "xmod" / name).write_bytes(legacy.read(name))

    (output / "xmod/fonts").mkdir(parents=True, exist_ok=True)
    for name, data in files.items():
        (output / "xmod" / name).write_bytes(data)

    # Legacy has two single-layer crosshairs (S/T). Use the same transparent
    # secondary layer as its SVG versions. Xmod only registers A through P.
    files["scripts/etl_android_crosshairs.shader"] = "".join(
        f"gfx/2d/crosshair{letter}_alt\n"
        "{\n\tnopicmip\n\tnomipmaps\n\t{\n\t\tmap gfx/2d/crosshairf_alt.tga\n"
        "\t\tblendfunc blend\n\t\trgbGen vertex\n\t}\n}\n" for letter in "st"
    ).encode("ascii")
    (output / "legacy").mkdir(parents=True, exist_ok=True)
    with ZipFile(output / "legacy/etl-android-console.pk3", "w", ZIP_DEFLATED) as pack:
        for name, data in files.items():
            pack.writestr(name, data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    build(args.apk, args.output)
