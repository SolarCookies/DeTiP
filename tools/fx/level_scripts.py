#!/usr/bin/env python3
"""Viva Pinata: Trouble in Paradise level scripts: walk them op by op (docs/re/level_scripts.md).

A level, the scene a label like "aid_script_pinata_game_garden_arctic_base" loads, is a script asset: a flat list of
big endian ops, each a word naming the op, a word of argument and whatever more the op has, ending with op 0. Each op's
length is the game's op size table (82BF75C0, what scriptListTick 8227B6A0 steps by), copied below. Sub scripts (op
0xAE) are followed.

Commands:
  walk NAME [NAME ...]   each script's ops: offset, op, what it is, its argument and the assets it names
  ops NAME [NAME ...]    the same without following sub scripts

NAME is the full aid name ("aid_script_pinata_game_garden_base"). Run with python -I. The game data is found through
retip.toml ([title] game_root) unless --game-root is given.
"""
import argparse
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fx_assets  # noqa: E402

# The op size table at 82BF75C0, in bytes, by op.
OP_SIZES = [
    8, 32, 16, 16, 16, 8, 8, 8, 72, 72, 80, 16, 8, 16, 152, 8,  # 0x00
    8, 8, 8, 24, 152, 24, 144, 80, 8, 8, 8, 8, 72, 80, 8, 8,  # 0x10
    16, 72, 8, 8, 8, 344, 8, 8, 8, 24, 40, 16, 8, 8, 8, 8,  # 0x20
    8, 16, 8, 8, 72, 8, 72, 8, 8, 8, 16, 8, 8, 16, 16, 8,  # 0x30
    72, 16, 80, 16, 72, 8, 8, 8, 8, 8, 8, 24, 8, 24, 16, 16,  # 0x40
    352, 72, 16, 16, 24, 72, 8, 16, 136, 72, 80, 80, 72, 72, 80, 16,  # 0x50
    8, 24, 8, 8, 48, 16, 72, 16, 72, 16, 80, 72, 72, 72, 8, 8,  # 0x60
    80, 8, 16, 48, 8, 72, 8, 8, 72, 8, 72, 8, 8, 16, 72, 72,  # 0x70
    80, 8, 72, 16, 8, 8, 8, 8, 368, 8, 8, 80, 8, 8, 32, 8,  # 0x80
    72, 8, 8, 8, 72, 72, 8, 72, 16, 72, 8, 16, 16, 72, 80, 80,  # 0x90
    8, 8, 8, 8, 8, 8, 8, 64, 24, 16, 16, 16, 264, 8, 16, 16,  # 0xA0
    16, 24, 32, 8, 8, 16, 16, 88, 24, 8, 16, 16, 16, 8, 24, 8,  # 0xB0
    8, 8, 16, 16,  # 0xC0
]

# What the level ops are, by the beta's dbScript structures and handlers (docs/re/level_scripts.md, Format). Ops below
# 0xA0 not named here belong to other scripts (cutscenes, actors).
OP_NAMES = {
    0x00: "end", 0x01: "Setup_SetBackground", 0x02: "Setup_CreateSceneController", 0x03: "preload stats",
    0x04: "Setup_SetFlags", 0x4B: "Set_Light_Parameters", 0x52: "Setup_SetSkyDome", 0x8F: "Set_Shadow_DefaultLightDir",
    0xA8: "Setup_CreateSceneControllerWithParams", 0xA9: "Setup_SetBackgroundParams", 0xAA: "Setup_SetMarkerAsset",
    0xAB: "Setup_AddWeatherComponent", 0xAE: "Execute_ScriptAsset", 0xAF: "Set_Fog_Parameters",
    0xB0: "Set_FogNearFar_Parameters", 0xB1: "Set_DepthOfField", 0xB2: "Set_Light2_Parameters", 0xB3: "scene word +584",
    0xB4: "Setup_SetAppSceneId", 0xB5: "Set_Desaturation", 0xB6: "depends on", 0xB7: "post params",
    0xB8: "Pinata_SetGardenSize", 0xB9: "Pinata_SetHaveDiggableSurface", 0xBA: "Pinata_SetDefaultGardenDesc (none)",
    0xBB: "Pinata_SetTimeSpline", 0xBC: "Pinata_UIMasterScene", 0xBD: "Pinata_UnlockStuff",
    0xBE: "Pinata_SetGardenWidthFromProfile", 0xBF: "Pinata_SetHaveTables", 0xC0: "Pinata_RunTutorialOnBegin",
    0xC1: "Pinata_GrowthAnims", 0xC2: "Pinata_RunPinataScript", 0xC3: "Pinata_SetTimeOfDay",
}


class Scripts:
    def __init__(self, data_dir):
        self.index = fx_assets.AssetIndex(data_dir)
        self.pack = open(self.index.pack_path, "rb")

    def data(self, name):
        offset = self.index.offsets.get(self.index.aid(name))
        if offset is None:
            raise SystemExit(f"{name} isn't in the pack")
        return fx_assets.Caff(self.pack, offset).asset_data(0)

    def ops(self, name):
        """(offset, op, its bytes) for each op, the end op last."""
        data = self.data(name)
        at = 0
        while at + 8 <= len(data):
            op = struct.unpack_from(">I", data, at)[0]
            if op >= len(OP_SIZES):
                raise SystemExit(f"{name} +{at:#x}: op {op:#x} has no length in the table")
            size = OP_SIZES[op]
            yield at, op, data[at:at + size]
            if op == 0:
                return
            at += size

    def named(self, body):
        """The asset names an op's bytes hold, at any word."""
        names = []
        for i in range(0, len(body) - 7, 4):
            name = self.index.name_of(struct.unpack_from(">Q", body, i)[0])
            if name:
                names.append(name)
        return names

    def walk(self, name, follow, depth=0, seen=None):
        seen = set() if seen is None else seen
        pad = "  " * depth
        print(f"{pad}== {name}")
        if name in seen:
            print(f"{pad}  (walked above)")
            return
        seen.add(name)
        for at, op, body in self.ops(name):
            argument = struct.unpack_from(">I", body, 4)[0]
            names = self.named(body)
            print(f"{pad}  +{at:04x} {op:#04x} {OP_NAMES.get(op, ''):38} {argument:#010x}  {', '.join(names)}")
            if follow and op == 0xAE and names:
                self.walk(names[0], follow, depth + 1, seen)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--game-root", help="the game root (default: [title] game_root of retip.toml)")
    sub = parser.add_subparsers(dest="command", required=True)
    for command in ("walk", "ops"):
        p = sub.add_parser(command)
        p.add_argument("names", nargs="+")
    args = parser.parse_args(argv)
    scripts = Scripts(fx_assets.find_data_dir(args.game_root))
    for name in args.names:
        scripts.walk(name, follow=args.command == "walk")
    return 0


if __name__ == "__main__":
    sys.exit(main())
