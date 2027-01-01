#!/usr/bin/env python3
"""Viva Pinata: Trouble in Paradise marker lists: the objects a level places, one by one (docs/re/marker_lists.md).

A marker list ("aid_marker_pinata_game_garden_arctic_base") is its markers back to back, ending at a marker of type 0.
Every marker starts with the same 44 byte header (the beta's marker_Common_Structure_s without its size word): its type
(u16), its unique id (u16, +2), a child id (u16, +4), its position (+8, three floats), its pitch, yaw and roll in radians
(+20) and its scale (+32). What follows is the type's own. Each type's length is the game's marker size table
(82117420), copied below; the names are the beta's (its marker enum, which retail keeps for types 0 to 36).

Commands:
  list NAME [NAME ...]    each marker: offset, type, id, child, place, and the assets or tag it names
  count NAME [NAME ...]   how many markers of each type

NAME is the full aid name. Run with python -I. The game data is found through retip.toml ([title] game_root) unless
--game-root is given.
"""
import argparse
import collections
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fx_assets  # noqa: E402

# The marker size table at 82117420, in bytes, by type.
MARKER_SIZES = [
    48, 48, 56, 88, 96, 128, 48, 136, 112, 48, 64, 48, 144, 56, 56, 48,
    48, 64, 56, 120, 120, 64, 48, 64, 96, 56, 80, 48, 88, 64, 96, 48,
    56, 48, 48, 48, 48, 48, 64, 64, 48, 48, 48, 48, 48, 96,
]

# The beta's marker enum; types past 36 are retail's own.
MARKER_NAMES = [
    "Null", "Dummy", "Player", "Avatar", "Actor", "Weapon", "SoundSource", "Region", "Emitter", "WalkInCamera",
    "Destination", "CameraStart", "RegionBox", "AvatarParams", "FakeTarget", "ThrowTo", "EvadeDestination",
    "Collectable", "ClimbPole", "CameraMoveTo", "BotCommandHint", "PinataSpawn", "PinataDestination", "Vehicle", "Gate",
    "PinataPlaceObj", "PinataCutsceneAnimal", "PinataPlaceTag", "PinataBackgroundProp", "VehicleBlock",
    "DestructibleProp", "Live_StartingPos", "PinataRacePodium", "PinataChallengeCrate", "PinataGardenFeatureAnimalPen",
    "PinataGardenFeatureFlowerBed", "PinataGardenFeaturePond",
]

HEADER = 44


def name_of_type(kind):
    return MARKER_NAMES[kind] if kind < len(MARKER_NAMES) else f"Type{kind}"


class Markers:
    def __init__(self, data_dir):
        self.index = fx_assets.AssetIndex(data_dir)
        self.pack = open(self.index.pack_path, "rb")

    def data(self, name):
        offset = self.index.offsets.get(self.index.aid(name))
        if offset is None:
            raise SystemExit(f"{name} isn't in the pack")
        return fx_assets.Caff(self.pack, offset).asset_data(0)

    def markers(self, name):
        """(offset, type, its bytes) for each marker, the end marker last."""
        data = self.data(name)
        at = 0
        while at + 4 <= len(data):
            kind = struct.unpack_from(">H", data, at)[0]
            if kind >= len(MARKER_SIZES):
                raise SystemExit(f"{name} +{at:#x}: type {kind} has no length in the table")
            size = MARKER_SIZES[kind]
            yield at, kind, data[at:at + size]
            if kind == 0:
                return
            at += size

    def named(self, body):
        """The asset names the marker's own part holds, at any word."""
        names = []
        for i in range(HEADER, len(body) - 7, 4):
            name = self.index.name_of(struct.unpack_from(">Q", body, i)[0])
            if name:
                names.append(f"+{i} {name}")
        return names

    def list(self, name):
        print(f"== {name}")
        for at, kind, body in self.markers(name):
            uid, child = struct.unpack_from(">HH", body, 2)
            x, y, z, p, yaw, r, scale = struct.unpack_from(">7f", body, 8)
            extra = self.named(body)
            if not extra and len(body) >= HEADER + 4:
                extra = [f"+44 {struct.unpack_from('>I', body, HEADER)[0]}"]
            degrees = " ".join(f"{math.degrees(v):7.1f}" for v in (p, yaw, r))
            print(f"  +{at:05x} {name_of_type(kind):28} id {uid:4} child {child:4}  ({x:8.2f} {y:7.2f} {z:8.2f})  pyr {degrees}  scale {scale:5.2f}  {', '.join(extra)}")

    def count(self, name):
        print(f"== {name}")
        counts = collections.Counter(name_of_type(kind) for _, kind, _ in self.markers(name))
        for kind, n in sorted(counts.items(), key=lambda item: -item[1]):
            print(f"  {n:5} {kind}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--game-root", help="the game root (default: [title] game_root of retip.toml)")
    sub = parser.add_subparsers(dest="command", required=True)
    for command in ("list", "count"):
        p = sub.add_parser(command)
        p.add_argument("names", nargs="+")
    args = parser.parse_args(argv)
    markers = Markers(fx_assets.find_data_dir(args.game_root))
    for name in args.names:
        getattr(markers, args.command)(name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
