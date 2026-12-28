#!/usr/bin/env python3
"""Rebuild the optional ET 2.60b HUD pages with Pillow (13.0.0).

Run manually when the Barlow fonts change. Both input faces and the
resulting bitmaps are covered by pak/fonts/tce2_ui/LICENSE-Barlow*.txt.
The checked-in assets are sufficient for normal builds.
"""
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont


ROOT = Path(__file__).resolve().parents[1] / "pak/fonts/tce2_ui"
GLYPH = struct.Struct("<7i4fi32s")
FACES = {"c": ("BarlowCondensed-SemiBold", (16, 27)), "s": ("Barlow-SemiBold", (30,))}


def rasterize(font, code, metrics, density):
    _, top, _, pitch, _, width, height = metrics[:7]
    width *= density
    height *= density
    # Keep all glyphs on the same baseline. The 1x bitmap was hinted at a
    # different size, so allow small bearing differences at its four edges.
    tile = Image.new("L", (width + 16, height + 16))
    origin = (8 - pitch * density, 8 + top * density)
    if code:
        ImageDraw.Draw(tile).text(origin, chr(code), font=font, anchor="ls", fill=255)
    bounds = tile.getbbox()
    x = y = 8
    target = (width, height)
    if bounds:
        left, upper, right, bottom = bounds
        # Ø at 16 pt can overshoot the original rectangle by one texel.
        width, height = max(width, right - left), max(height, bottom - upper)
        x = max(right - width, min(x, left))
        y = max(bottom - height, min(y, upper))
    else:
        assert code in (0, 32, 160), code
    # RegisterShaderNoMip has no minification filter beyond bilinear. A
    # small prefilter suppresses aliasing on small, fractional HUD text.
    mask = tile.filter(ImageFilter.GaussianBlur(0.65)).crop((x, y, x + width, y + height))
    return mask.resize(target, Image.Resampling.LANCZOS) if mask.size != target else mask


def generate(family, face, sizes, density):
    name = f"hud_{family}{density}"
    shader = f"fonts/tce2_ui/{name}".encode("ascii")
    tables, tiles = {}, []
    for size in sizes:
        font = ImageFont.truetype(ROOT / f"{face}.ttf", size * density, layout_engine=ImageFont.Layout.BASIC)
        data = bytearray((ROOT / f"{face}_{size}.dat").read_bytes())
        assert len(data) == 256 * GLYPH.size + 68
        tables[size] = data
        for code in (0, 1, *range(32, 127), *range(160, 256)):
            metrics = GLYPH.unpack_from(data, code * GLYPH.size)
            tiles.append((size, code, rasterize(font, code, metrics, density)))

    # One page per family and tier. Keep one transparent texel on all
    # sides so a bilinear sample can never pick up a neighbouring glyph.
    width, height = 1024, 512 if density == 2 else 1024
    alpha = Image.new("L", (width, height))
    x = y = row = 0
    uv = {}
    for size, code, tile in sorted(tiles, key=lambda item: item[2].height, reverse=True):
        w, h = tile.size
        if x + w + 2 > width:
            x, y, row = 0, y + row, 0
        assert y + h + 2 <= height
        alpha.paste(tile, (x + 1, y + 1))
        uv[size, code] = ((x + 1) / width, (y + 1) / height, (x + 1 + w) / width, (y + 1 + h) / height)
        row = max(row, h + 2)
        x += w + 2

    image = Image.new("RGBA", alpha.size, "white")
    image.putalpha(alpha)
    image.save(ROOT / f"{name}.tga", compression="tga_rle")
    for size, data in tables.items():
        # Preserve *all* original metrics, including the 1x glyphScale.
        # Nonprinting control characters share the same missing-glyph tile.
        for code in range(256):
            coords = uv.get((size, code), uv[size, 1])
            struct.pack_into("<4fi32s", data, code * GLYPH.size + 28, *coords, 0, shader)
        filename = f"{name}_{size}.dat"
        struct.pack_into("<64s", data, len(data) - 64, f"fonts/tce2_ui/{filename}".encode("ascii"))
        (ROOT / filename).write_bytes(data)


if __name__ == "__main__":
    for family, (face, sizes) in FACES.items():
        for density in (2, 3):
            generate(family, face, sizes, density)
