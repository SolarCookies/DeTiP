#!/usr/bin/env python3
"""Extract the assembly source text of the shaders the game assembles at boot from default.xex.

The game assembles a number of shaders at boot from Xenon microcode assembly text (xvs_3_0 / xps_3_0,
and a few vs.1.1 / ps.1.1 / ps_2_0 ones) stored in the XEX (docs/re/terrain.md, section 3). Each shader has
a setup table entry next to the global that receives the created shader object:

  * vertex shaders (vertexShaderDx9SetupTable): {source, length, flags, shader}, so the source text
    pointer is at global-12 and its length at global-8;
  * pixel shaders (pixelShaderDx9SetupTable): {source, length, shader, flags}, so the pointer is at
    global-8 and the length at global-4.

All values are big endian. Three sets are known:

  * terrain: the garden ground shaders (docs/re/terrain_shaders.md), written to data/terrain_shaders/;
  * post: the post processing shaders (docs/re/post.md), written to data/post_shaders/;
  * effects: the particle, weather and scene effect shaders (docs/re/effects.md), written to data/effect_shaders/.

The text is written as is (the game pads lines with tabs; the terminating NUL is dropped), one file per
shader, named <global>_<vs|ps>_<role>.asm.

Three ways to read the XEX image (the XEX on disk is encrypted and compressed, so one of these is needed):

  1. Through a running IDA with ida-pro-mcp (the default):
       python tools/truenative/re/dump_terrain_shaders.py [--set terrain|post|effects|all] --mcp http://127.0.0.1:13337/mcp
  2. From a decoded memory image of the XEX (for example `xextool -b default.bin default.xex`, which
     writes the basefile laid out as it is in memory, loaded at 0x82000000):
       python tools/truenative/re/dump_terrain_shaders.py [--set ...] --image default.bin [--base 0x82000000]
  3. Inside IDA itself (File, Script file...), where ida_bytes is available. The set is taken from the
     RETIP_SHADER_SET environment variable (terrain by default); the output folder is the set's default
     folder below this repository, or RETIP_TERRAIN_SHADERS_OUT / RETIP_POST_SHADERS_OUT / RETIP_EFFECT_SHADERS_OUT.
"""
import argparse
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))

# (global address, stage, role). The role is the file name suffix; see docs/re/terrain_shaders.md.
TERRAIN_SHADERS = [
    (0x82BF2614, "vs", "tess_factor_memexport"),
    (0x82BF3E30, "ps", "tess_factor_dummy"),
    (0x82BF2454, "vs", "screen_mask_terrain"),
    (0x82BF3F40, "ps", "screen_mask_terrain"),
    (0x82BF2444, "vs", "screen_mask_perimeter"),
    (0x82BF3F30, "ps", "screen_mask_perimeter"),
    (0x82BF24D4, "vs", "reflection_depth"),
    (0x82BF2484, "vs", "reflection_depth_perimeter"),
    (0x82BF25A4, "vs", "long_grass_fins"),
    (0x82BF3FA0, "ps", "long_grass_fins"),
    (0x82BF25B4, "vs", "long_grass_patch"),
    (0x82BF3FB0, "ps", "long_grass_patch"),
    (0x82BF25D4, "vs", "ground_colour"),
    (0x82BF3F50, "ps", "ground_colour"),
    (0x82BF25E4, "vs", "ice"),
    (0x82BF3F60, "ps", "ice"),
    (0x82BF2474, "vs", "perimeter_colour"),
    (0x82BF3F70, "ps", "perimeter_colour"),
    (0x82BF26D4, "vs", "projected_decal"),
    (0x82BF26E4, "vs", "projected_decal_b"),
    (0x82BF3F20, "ps", "projected_decal"),
    (0x82BF2564, "vs", "water"),
    (0x82BF3FD0, "ps", "water"),
    (0x82BF2534, "vs", "grass_shell_terrain"),
    (0x82BF2524, "vs", "grass_shell_perimeter"),
    (0x82BF4010, "ps", "grass_shell_base"),
    (0x82BF3FE0, "ps", "grass_shell_terrain"),
    (0x82BF3FF0, "ps", "grass_shell_perimeter"),
]

# (global address, stage, role). See docs/re/post.md for where each one is drawn.
POST_SHADERS = [
    (0x82BF2354, "vs", "screen_quad"),
    (0x82BF23B4, "vs", "screen_quad_two_uv"),
    (0x82BF4090, "ps", "light_volume"),
    (0x82BF4110, "ps", "dof_downsample"),
    (0x82BF4120, "ps", "dof_downsample_haze"),
    (0x82BF40F0, "ps", "dof_fog_composite"),
    (0x82BF3E50, "ps", "copy"),
    (0x82BF3E70, "ps", "luminance_downsample"),
    (0x82BF4100, "ps", "box9_downsample"),
    (0x82BF40E0, "ps", "bloom_bright_pass"),
    (0x82BF40D0, "ps", "final_composite"),
    (0x82BF3EE0, "ps", "screen_blur_blend"),
]

# (global address, stage, role). See docs/re/effects.md for where each one is drawn. The shared screen
# quad VS 0x82BF2354 and the PS 0x82BF3E50 / 0x82BF3EE0 / 0x82BF4100 are also used by effects; they are in the
# post set.
EFFECT_SHADERS = [
    # fxNextGen particle sprites and the draw25d sprite list (docs/re/effects.md sections 3 and 6)
    (0x82BF2664, "vs", "sprite_billboard"),
    (0x82BF2654, "vs", "sprite_oriented"),
    (0x82BF2684, "vs", "sprite_billboard_mask"),
    (0x82BF2674, "vs", "sprite_oriented_mask"),
    (0x82BF2644, "vs", "sprite_billboard_lit"),
    (0x82BF2634, "vs", "sprite_oriented_lit"),
    (0x82BF2344, "vs", "sprite_2d"),
    (0x82BF2384, "vs", "pos_colour"),
    (0x82BF4070, "ps", "sprite"),
    (0x82BF4080, "ps", "sprite_mask"),
    (0x82BF4060, "ps", "sprite_lit"),
    (0x82BF3E90, "ps", "tex_c0"),
    (0x82BF3E20, "ps", "colour"),
    # weather (docs/re/effects.md section 5)
    (0x82BF2784, "vs", "weather_sky"),
    (0x82BF4160, "ps", "weather_sky"),
    (0x82BF2774, "vs", "weather_dome"),
    (0x82BF3EC0, "ps", "colour_c0"),
    (0x82BF2794, "vs", "weather_cloud"),
    (0x82BF4170, "ps", "weather_cloud_halo"),
    (0x82BF4180, "ps", "weather_cloud_halo_dim"),
    (0x82BF4190, "ps", "weather_cloud_lit"),
    (0x82BF41A0, "ps", "weather_cloud_lit_halo"),
    (0x82BF2754, "vs", "weather_rain"),
    (0x82BF27A4, "vs", "weather_snow"),
    (0x82BF41B0, "ps", "weather_snow"),
    # scene effect classes (docs/re/effects.md section 4)
    (0x82BF2334, "vs", "pos_colour_uv"),
    (0x82BF23C4, "vs", "avatar_shatter"),
    (0x82BF26B4, "vs", "flat_distort_world"),
    (0x82BF26C4, "vs", "flat_distort_screen"),
    (0x82BF2764, "vs", "ground_mist_billboard"),
    (0x82BF26A4, "vs", "light_pillar"),
    (0x82BF3E80, "ps", "tex_diffuse"),
    (0x82BF3EA0, "ps", "tex_diffuse_c0"),
    (0x82BF3ED0, "ps", "ground_mist"),
    (0x82BF4050, "ps", "light_pillar"),
    (0x82BF4130, "ps", "flat_distort_world"),
    (0x82BF4140, "ps", "flat_distort_screen"),
]

SHADER_SETS = {
    "terrain": (TERRAIN_SHADERS, os.path.join(ROOT, "data", "terrain_shaders"), "RETIP_TERRAIN_SHADERS_OUT"),
    "post": (POST_SHADERS, os.path.join(ROOT, "data", "post_shaders"), "RETIP_POST_SHADERS_OUT"),
    "effects": (EFFECT_SHADERS, os.path.join(ROOT, "data", "effect_shaders"), "RETIP_EFFECT_SHADERS_OUT"),
}


def source_slots(global_ea, stage):
    """Addresses of the source pointer and the length word in the setup table entry."""
    return (global_ea - 12, global_ea - 8) if stage == "vs" else (global_ea - 8, global_ea - 4)


class ImageReader:
    """A decoded XEX memory image on disk: file offset = address-base."""

    def __init__(self, path, base):
        with open(path, "rb") as f:
            self.data = f.read()
        self.base = base

    def read(self, ea, size):
        offset = ea - self.base
        if offset < 0 or offset + size > len(self.data):
            raise ValueError(f"0x{ea:08X}+{size} is outside the image")
        return self.data[offset:offset + size]


class IdaReader:
    """Running inside IDA."""

    def read(self, ea, size):
        import ida_bytes
        return ida_bytes.get_bytes(ea, size)


class McpReader:
    """A running IDA reached through ida-pro-mcp (the client from tools/dump_shaders.py)."""

    def __init__(self, url):
        sys.path.insert(0, os.path.join(ROOT, "tools"))
        from dump_shaders import McpClient
        self.client = McpClient(url)

    def read(self, ea, size):
        hex_text = self.client.py_eval(f"import ida_bytes; print(ida_bytes.get_bytes({ea}, {size}).hex())").strip()
        return bytes.fromhex(hex_text)


def extract(reader, shaders, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    for global_ea, stage, role in shaders:
        pointer_ea, length_ea = source_slots(global_ea, stage)
        (source_ea,) = struct.unpack(">I", reader.read(pointer_ea, 4))
        (length,) = struct.unpack(">I", reader.read(length_ea, 4))
        text = reader.read(source_ea, length).decode("ascii").rstrip("\0")
        name = f"{global_ea:08X}_{stage}_{role}.asm"
        with open(os.path.join(out_dir, name), "w", newline="\n") as f:
            f.write(f"; {stage.upper()} global 0x{global_ea:08X}, source text at 0x{source_ea:08X}, {length} bytes (default.xex)\n")
            f.write(text.replace("\r\n", "\n"))
            if not text.endswith("\n"):
                f.write("\n")
        print(f"{name}: 0x{source_ea:08X}, {length} bytes, starts with {text.split()[0]}")


def selected_sets(name):
    return list(SHADER_SETS) if name == "all" else [name]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--set", default="terrain", choices=[*SHADER_SETS, "all"], help="which shader set to extract")
    ap.add_argument("--mcp", default="http://127.0.0.1:13337/mcp", help="ida-pro-mcp endpoint (used when --image is not given)")
    ap.add_argument("--image", help="decoded XEX memory image (basefile)")
    ap.add_argument("--base", type=lambda s: int(s, 0), default=0x82000000, help="load address of --image")
    ap.add_argument("--out", help="output folder (only with a single set; default: the set's folder under data/)")
    args = ap.parse_args()
    if args.out and args.set == "all":
        ap.error("--out needs a single --set")
    reader = ImageReader(args.image, args.base) if args.image else McpReader(args.mcp)
    for name in selected_sets(args.set):
        shaders, default_out, _ = SHADER_SETS[name]
        extract(reader, shaders, args.out or default_out)


def main_in_ida():
    for name in selected_sets(os.environ.get("RETIP_SHADER_SET", "terrain")):
        shaders, default_out, out_variable = SHADER_SETS[name]
        extract(IdaReader(), shaders, os.environ.get(out_variable, default_out))


if __name__ == "__main__":
    try:
        import ida_bytes  # noqa: F401  (only importable inside IDA)
    except ImportError:
        main()
    else:
        main_in_ida()
