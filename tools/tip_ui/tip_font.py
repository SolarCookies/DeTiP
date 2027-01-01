#!/usr/bin/env python3
"""The game's own UI font (the FontCache strike of docs/re/ui.md 7 and docs/re/ui_style.md 2) as a glyph atlas.

A language's vincedata/metafont_<language>.ini names an ABC metrics file (fontcacheabc/) and a strike bitmap file
(fontcachesbm/). The ABC file is a 5 byte header (u8 version 1, u8 ?, u8 line height, u8 ?, u8 em size; the game
scales a glyph by `point size * 4/3 / em`) and a zlib stream of 65535 eight byte records, one per character from
U+0001: a big endian u32 offset into the bitmap file (0 for a character the font does not have), a zero byte and the
signed A, B, C widths in pixels. At that offset the bitmap file holds one zlib stream per glyph: a 48 x 48 cell of
4 bit coverage, two pixels a byte with the left pixel in the low nibble, row 0 at the top of the line. The glyph's
pixels start at the cell's column 0, which is drawn at the pen position plus A; B is the drawn width (the glyph's ink
plus one pixel each side for the drop shadow) and A + B + C the advance.

Writes, for the characters below U+2E80 (Latin, Greek, Cyrillic, punctuation, symbols; --all for every glyph):
  <out>/tip_font_atlas.png     white glyphs, alpha = coverage, each cropped to its ink plus one pixel
  <out>/tip_font_metrics.json  line metrics and per glyph codepoint, atlas rect, offsets, advance, raw A B C
  <out>/tip_font_sample.png    a sample in the game's colours with its one pixel drop shadow, to look at

Run with python -I:  python -I tip_font.py [--language english] [--out DIR] [--all]
"""
import argparse
import json
import os
import struct
import sys
import zlib

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "fx"))
import fx_assets  # noqa: E402  (finds the game data folder through retip.toml)

CELL = 48
DEFAULT_OUT = os.path.join(HERE, "..", "..", "out", "tmp", "tip_ui", "font")


def metafont_paths(data_dir, language):
    """(abc path, bitmap path) of the language's European face, from vincedata/metafont_<language>.ini."""
    values = {}
    with open(os.path.join(data_dir, "vincedata", f"metafont_{language}.ini"), encoding="latin-1") as f:
        for line in f:
            if "=" in line and not line.startswith(";"):
                key, value = line.strip().split("=", 1)
                values[key] = value.split("{")[0]
    local = lambda game_path: os.path.join(data_dir, *game_path.replace("GAME:\\Beta\\", "").split("\\"))
    return local(values["euroabc"]), local(values["eurobitmap"])


class StrikeFont:
    def __init__(self, abc_path, bitmap_path):
        with open(abc_path, "rb") as f:
            raw = f.read()
        if raw[0] != 1:
            raise SystemExit(f"{abc_path}: ABC version {raw[0]}, expected 1")
        self.header = raw[:5]
        self.line_height, self.em = raw[2], raw[4]
        table = zlib.decompress(raw[5:])
        self.glyphs = {}
        for i in range(len(table) // 8):
            offset, _, a, b, c = struct.unpack_from(">IBbbb", table, 8 * i)
            if offset:
                self.glyphs[i + 1] = (offset, a, b, c)
        with open(bitmap_path, "rb") as f:
            self.bitmap = f.read()

    def cell(self, codepoint):
        """The glyph's 48 x 48 coverage, 0..15."""
        offset = self.glyphs[codepoint][0]
        packed = np.frombuffer(zlib.decompressobj().decompress(self.bitmap[offset:]), dtype=np.uint8)
        pixels = np.empty(packed.size * 2, dtype=np.uint8)
        pixels[0::2] = packed & 15
        pixels[1::2] = packed >> 4
        return pixels.reshape(CELL, CELL)


def baseline(font):
    """The baseline row: the bottom of the capitals and digits plus one."""
    rows = [int(np.nonzero(font.cell(ord(ch)).any(axis=1))[0].max()) + 1 for ch in "HEIMNTXZ0145" if ord(ch) in font.glyphs]
    return max(set(rows), key=rows.count)


def build_atlas(font, codepoints, width=1024):
    """Shelf packs every glyph's ink box plus one pixel. Returns the atlas (alpha 0..255) and the glyph records."""
    crops = []
    for cp in codepoints:
        cov = font.cell(cp)
        _, a, b, c = font.glyphs[cp]
        ys, xs = np.nonzero(cov)
        if xs.size:
            x0, x1 = max(xs.min() - 1, 0), min(xs.max() + 2, CELL)
            y0, y1 = max(ys.min() - 1, 0), min(ys.max() + 2, CELL)
        else:
            x0 = x1 = y0 = y1 = 0
        crops.append((cp, cov[y0:y1, x0:x1], x0, y0, a, b, c))
    order = sorted(range(len(crops)), key=lambda i: -crops[i][1].shape[0])
    placed, x, y, shelf = {}, 1, 1, 0
    for i in order:
        h, w = crops[i][1].shape
        if x + w + 1 > width:
            x, y, shelf = 1, y + shelf + 1, 0
        placed[i] = (x, y)
        x += w + 1
        shelf = max(shelf, h)
    height = 1 << (y + shelf + 1 - 1).bit_length()
    atlas = np.zeros((height, width), dtype=np.uint8)
    glyphs = []
    for i, (cp, crop, x0, y0, a, b, c) in enumerate(crops):
        ax, ay = placed[i]
        h, w = crop.shape
        atlas[ay:ay + h, ax:ax + w] = crop * 17
        glyphs.append({"codepoint": cp, "char": chr(cp), "x": ax, "y": ay, "w": w, "h": h, "offset_x": a + int(x0), "offset_y": int(y0), "advance": a + b + c, "abc": [a, b, c]})
    return atlas, glyphs


def render_sample(font, lines, colour, shadow, scale=1.0):
    """Text drawn as the game's PS 0x820AC7F8 does: the coverage, and where a neighbour's coverage is higher than the
    centre's the shadow colour (a one texel dilation, docs/re/ui.md 7.4)."""
    base = np.zeros((font.line_height * len(lines) + 8, 1400), dtype=np.float32)
    for row, text in enumerate(lines):
        pen = 4
        for ch in text:
            cp = ord(ch)
            if cp not in font.glyphs:
                continue
            _, a, b, c = font.glyphs[cp]
            cov = font.cell(cp)[:, :max(b, 0)].astype(np.float32) / 15
            x, y = pen + a, 4 + row * font.line_height
            if x >= 0 and x + cov.shape[1] <= base.shape[1]:
                region = base[y:y + CELL, x:x + cov.shape[1]]
                region[...] = np.maximum(region, cov[:region.shape[0]])
            pen += a + b + c
    padded = np.pad(base, 1)
    neighbours = np.max([padded[1 + dy:padded.shape[0] - 1 + dy, 1 + dx:padded.shape[1] - 1 + dx] for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dx or dy], axis=0)
    text_rgb, shadow_rgb = np.array(colour, np.float32), np.array(shadow, np.float32)
    shadow_a = np.where(neighbours > base, neighbours, 0)
    alpha = np.clip(shadow_a + base, 0, 1)
    rgb = shadow_rgb * (1 - base[..., None]) + text_rgb * base[..., None]
    paper = np.array((0xF4, 0xE9, 0xC8), np.float32)  # a parchment colour to show it on
    out = paper * (1 - alpha[..., None]) + rgb * alpha[..., None]
    img = Image.fromarray(out.astype(np.uint8))
    if scale != 1.0:
        img = img.resize((int(img.width * scale), int(img.height * scale)), Image.LANCZOS)
    return img


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--language", default="english")
    parser.add_argument("--out", default=DEFAULT_OUT)
    parser.add_argument("--all", action="store_true", help="every glyph, East Asian ones too (a very large atlas)")
    parser.add_argument("--game-root")
    args = parser.parse_args(argv)
    data_dir = fx_assets.find_data_dir(args.game_root)
    abc_path, bitmap_path = metafont_paths(data_dir, args.language)
    font = StrikeFont(abc_path, bitmap_path)
    codepoints = sorted(cp for cp in font.glyphs if args.all or cp < 0x2E80)
    atlas, glyphs = build_atlas(font, codepoints, width=4096 if args.all else 1024)
    os.makedirs(args.out, exist_ok=True)
    rgba = np.zeros(atlas.shape + (4,), dtype=np.uint8)
    rgba[..., :3] = 255
    rgba[..., 3] = atlas
    Image.fromarray(rgba).save(os.path.join(args.out, "tip_font_atlas.png"))
    line = {
        "source": {"abc": os.path.relpath(abc_path, data_dir), "bitmap": os.path.relpath(bitmap_path, data_dir), "abc_header": font.header.hex()},
        "pixel_size": font.em,
        "line_height": font.line_height,
        "ascent": baseline(font),
        "descent": font.line_height - baseline(font),
        "cap_height": int(np.ptp(np.nonzero(font.cell(ord("H")).any(axis=1))[0]) + 1),
        "x_height": int(np.ptp(np.nonzero(font.cell(ord("x")).any(axis=1))[0]) + 1),
        "coverage_levels": 16,
        "note": "pixels of the strike. offset_x, offset_y: from the pen position at the top of the line to the atlas rect's top left. An XUI point size p draws at p * 4/3 / pixel_size; an ImGui font size s (a line height) at s / line_height",
        "atlas": {"file": "tip_font_atlas.png", "width": int(atlas.shape[1]), "height": int(atlas.shape[0])},
        "glyphs": glyphs,
    }
    with open(os.path.join(args.out, "tip_font_metrics.json"), "w", encoding="utf-8") as f:
        json.dump(line, f, ensure_ascii=False, indent=1)
    sample = ["Viva Pinata: Trouble in Paradise", "ABCDEFGHIJKLM NOPQRSTUVWXYZ 0123456789", "abcdefghijklm nopqrstuvwxyz  !?&%$@#(),.:;'\"", "Garden  Journal  Shop  Options  Save Game  Continue"]
    render_sample(font, sample, (0x0F, 0x0F, 0x0F), (0x0F, 0x0F, 0x0F)).save(os.path.join(args.out, "tip_font_sample_dark.png"))
    render_sample(font, sample, (0xEB, 0xEB, 0xEB), (0x0F, 0x0F, 0x0F)).save(os.path.join(args.out, "tip_font_sample.png"))
    print(f"{len(glyphs)} glyphs, atlas {atlas.shape[1]} x {atlas.shape[0]}, em {font.em}, line {font.line_height}, ascent {line['ascent']} -> {args.out}")


if __name__ == "__main__":
    main()
