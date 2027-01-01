#!/usr/bin/env python3
"""Game textures (aid_texture_* assets, docs/re/fx_assets.md 13) decoded to PNG: untiled, byte swapped and block
decoded on the CPU, so the UI pictures the XUI scenes use can be looked at and reused (docs/re/ui_style.md 4).

A texture's caff holds a .data section (the 28 byte dbTexture: u32 format index, u32 header offset, u16 width,
u16 height, u8 type, u8 flags, u8 user, u8 maxLOD, u8 frames per second, u8 frame count, ...) and a .gpu section
(the texels of every frame, sizeOfOneFrame apart). The format index picks a Direct3D format word from
dbTextureFormatLookupTable (0x82BF4F38): the low 6 bits are the GPU format, bits 6..7 the endian swap (1 swaps bytes
in 16 bit words, 2 in 32 bit words), bit 8 says the texels are tiled. Tiled addressing is XGAddress2DTiledOffset
(src/gpu/xg_layout.h TiledOffset2D, vectorised here).

  python -I tip_textures.py NAME [NAME ...] [--out DIR]     one PNG per texture (frame 0; --frames for every frame)
"""
import argparse
import os
import struct
import sys

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "fx"))
import fx_assets  # noqa: E402

FORMAT_WORDS = [0xFFFFFFFF, 0x1A200152, 0x1A200153, 0x1A200154, 0x18280186, 0x28280186, 0x18280086, 0x28280086, 0x28000102, 0x0800014A, 0x28280144, 0x1828014F, 0x1A200171, 0x1A20017A, 0x2D20014A, 0x1A20000B]

# GPU format: (block size in texels, bytes per block, name)
GPU_FORMATS = {
    0x02: (1, 1, "8"),
    0x04: (1, 2, "5_6_5"),
    0x06: (1, 4, "8_8_8_8"),
    0x0A: (1, 2, "8_8"),
    0x0F: (1, 2, "4_4_4_4"),
    0x12: (4, 8, "DXT1"),
    0x13: (4, 16, "DXT2_3"),
    0x14: (4, 16, "DXT4_5"),
}


def _align(value, alignment):
    return (value + alignment - 1) // alignment * alignment


def tiled_offsets(xs, ys, pitch, log_bpp):
    """TiledOffset2D for arrays of block coordinates: the byte offset of each block."""
    xs, ys = xs.astype(np.int64), ys.astype(np.int64)
    shift = log_bpp + 6
    macro = (((xs >> 5) + (ys >> 5) * (_align(pitch, 32) >> 5)) << shift) & 0x1FFFFFFF
    micro = (((xs & 7) + ((ys << 2) & 0x18)) << shift) >> 6
    offset = 2 * (macro + (micro & ~15)) + (micro & 15) + (((ys >> 3) & 1) << shift) + ((ys << 4) & 0x10)
    bank = ((((xs >> 3) + ((ys >> 2) & 2)) << 1) & 6) + ((ys >> 4) & 1)
    return 8 * (4 * (8 * (((bank << 3) & 8) + ((offset >> 6) & 7)) + (bank & ~1)) + (offset & ~0x1FF)) + (offset & 0x3F)


def _swap(raw, endian):
    a = np.frombuffer(raw, dtype=np.uint8)
    if endian == 1:
        return a.reshape(-1, 2)[:, ::-1].tobytes()
    if endian == 2:
        return a.reshape(-1, 4)[:, ::-1].tobytes()
    if endian == 3:
        return a.reshape(-1, 2, 2)[:, ::-1, :].tobytes()
    return raw


def linear_blocks(texels, word, width, height):
    """The base level's blocks in row order, untiled and byte swapped: (bytes, blocks wide, blocks high, format)."""
    gpu, endian, tiled = word & 0x3F, (word >> 6) & 3, bool(word & 0x100)
    if gpu not in GPU_FORMATS:
        raise ValueError(f"GPU format {gpu:#x} is not decoded")
    block, bpp, _ = GPU_FORMATS[gpu]
    bw, bh = (width + block - 1) // block, (height + block - 1) // block
    log_bpp = bpp.bit_length() - 1
    if tiled:
        pitch = _align(bw, 32)
        ys, xs = np.mgrid[0:bh, 0:bw]
        offsets = tiled_offsets(xs.ravel(), ys.ravel(), pitch, log_bpp)
    else:
        pitch = _align(bw, max(32, 256 // bpp))
        ys, xs = np.mgrid[0:bh, 0:bw]
        offsets = (ys.ravel() * pitch + xs.ravel()) * bpp
    src = np.frombuffer(texels, dtype=np.uint8)
    gathered = src[(offsets[:, None] + np.arange(bpp)[None, :]).clip(0, src.size - 1)]
    return _swap(gathered.tobytes(), endian if bpp >= (2 if endian == 1 else 4) else 0), bw, bh, gpu


def decode(texels, word, width, height):
    """The base level as an RGBA PIL image."""
    data, bw, bh, gpu = linear_blocks(texels, word, width, height)
    if gpu in (0x12, 0x13, 0x14):
        n = {0x12: 1, 0x13: 2, 0x14: 3}[gpu]
        img = Image.frombytes("RGBA", (bw * 4, bh * 4), data, "bcn", n)
        return img.crop((0, 0, width, height))
    a = np.frombuffer(data, dtype=np.uint8)
    if gpu == 0x06:
        # after the 32 bit swap each texel is a little endian word A R G B: bytes B G R A
        px = a.reshape(bh, bw, 4)[:, :, [2, 1, 0, 3]]
        if word in (0x28280186, 0x28280086):
            px = px.copy()
            px[..., 3] = 255
    elif gpu == 0x02:
        px = np.repeat(a.reshape(bh, bw, 1), 4, axis=2).copy()
        px[..., 3] = 255
    elif gpu == 0x0A:
        la = a.reshape(bh, bw, 2)
        px = np.stack([la[..., 0], la[..., 0], la[..., 0], la[..., 1]], axis=2)
    elif gpu == 0x04:
        v = a.view("<u2").reshape(bh, bw).astype(np.uint32)
        px = np.stack([(v >> 11 & 31) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31, np.full_like(v, 255)], axis=2)
    elif gpu == 0x0F:
        v = a.view("<u2").reshape(bh, bw).astype(np.uint32)
        px = np.stack([(v >> 8 & 15) * 17, (v >> 4 & 15) * 17, (v & 15) * 17, (v >> 12 & 15) * 17], axis=2)
    else:
        raise ValueError(f"GPU format {gpu:#x} is not decoded")
    return Image.fromarray(px.astype(np.uint8), "RGBA").crop((0, 0, width, height))


class TextureReader:
    def __init__(self, index):
        self.index = index
        self.pack = open(index.pack_path, "rb")

    def info(self, name):
        caff = fx_assets.Caff(self.pack, self.index.offsets[self.index.aid(name)])
        data = caff.asset_data(0)
        fmt, _, width, height, kind, _, _, levels, fps, frames = struct.unpack_from(">IIHHBBBBBB", data, 0)
        frame_size = struct.unpack_from(">I", data, 0x18)[0]
        gpu = next((caff.block_data[1][start:start + size] for asset, start, size, section_type, _ in caff.sections if section_type == 2), b"")
        return {"format_index": fmt, "word": FORMAT_WORDS[fmt], "width": width, "height": height, "type": kind, "levels": levels, "fps": fps, "frames": frames, "frame_size": frame_size, "texels": gpu}

    def image(self, name, frame=0):
        info = self.info(name)
        start = frame * info["frame_size"]
        return decode(info["texels"][start:start + info["frame_size"]], info["word"], info["width"], info["height"]), info


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="+")
    parser.add_argument("--out", default=os.path.join(HERE, "..", "..", "out", "tmp", "tip_ui", "textures"))
    parser.add_argument("--frames", action="store_true")
    parser.add_argument("--game-root")
    args = parser.parse_args(argv)
    reader = TextureReader(fx_assets.AssetIndex(fx_assets.find_data_dir(args.game_root)))
    os.makedirs(args.out, exist_ok=True)
    for name in args.names:
        name = name if name.startswith("aid_") else f"aid_texture_{name}"
        img, info = reader.image(name)
        short = name.replace("aid_texture_pinata_", "")
        img.save(os.path.join(args.out, f"{short}.png"))
        if args.frames:
            for frame in range(1, info["frames"]):
                reader.image(name, frame)[0].save(os.path.join(args.out, f"{short}_{frame}.png"))
        print(f"{short}: {info['width']} x {info['height']}, format {info['word']:#010x}, {info['frames']} frame(s)")


if __name__ == "__main__":
    main()
