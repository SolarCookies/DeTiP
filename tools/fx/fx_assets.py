#!/usr/bin/env python3
"""Viva Pinata: Trouble in Paradise fxNextGen effect assets: decode to JSON, encode back, verify, dump and survey.

An effect is two assets (docs/re/fx_assets.md): an fx emitter ("aid_fxemitter_...", the emitter's opcode stream run by
fxNextGenEmitterOpcodeReExecEmitter 0x8221AC60) and the fx particle it names ("aid_fxparticle_...", the particle
program run by fxNextGenParticleOpcodeExec 0x8221EC20). Both are plain big endian opcode streams stored as the single
asset of an uncompressed caff in packed/debug_pack.bin, and again inside the package bundles (packages/*.pkg).

Commands:
  list                         every fx emitter and fx particle the pack holds
  decode NAME [-o FILE]        one asset as JSON (NAME is the full aid name or the part after aid_<type>_)
  encode FILE [-o OUT] [--caff] JSON back to the asset's bytes, or with --caff to a whole caff ready for the pack
  verify [--packages]          decode and re-encode every asset (and rebuild its caff), report the byte identical ones
  dump DIR                     every asset decoded into DIR/fxemitter/*.json and DIR/fxparticle/*.json
  survey                       what the assets use: opcodes, render types, blend modes, spawn shapes and more
  model NAME                   one game effect (an fx emitter and its particle program) as FX Emitter asset fields
  model-verify                 every game effect to asset fields and back, both assets compared with the game's bytes

Run with python -I. The game data is found through retip.toml ([title] game_root) unless --game-root is given.
"""
import argparse
import collections
import json
import math
import os
import struct
import sys
import tomllib
import zlib

# ---------------------------------------------------------------------------------------------------------------------
# Locating the game data

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DEFAULT_TOML = os.path.join(ROOT, "out", "build", "win-amd64-relwithdebinfo", "retip.toml")


def find_data_dir(game_root):
    """The folder that holds packed/ and packages/ (the game root itself or its one content subfolder, Beta)."""
    if game_root is None:
        with open(DEFAULT_TOML, "rb") as f:
            game_root = tomllib.load(f)["title"]["game_root"]
    for candidate in [game_root] + [os.path.join(game_root, d) for d in sorted(os.listdir(game_root))]:
        if os.path.isfile(os.path.join(candidate, "packed", "debug_pack.bin")):
            return candidate
    raise SystemExit(f"no packed/debug_pack.bin under {game_root}")


# ---------------------------------------------------------------------------------------------------------------------
# Asset ids (statsCommonGetStatsAidFromTag 0x821D1890, decomp/game/asset/asset_id.cpp)

def _crc_table():
    table = []
    for i in range(256):
        c = i
        for _ in range(8):
            c = (c >> 1) ^ 0xEDB88320 if c & 1 else c >> 1
        table.append(c)
    return table


CRC_TABLE = _crc_table()
AID_LOW_MASK = (1 << 57) - 1


def aid_rest(name):
    """The part of an aid name the hash covers: after aid_<type>_, minus the first 5 letters of a pinata/common prefix."""
    if not name.startswith("aid_"):
        raise ValueError(f"not an aid name: {name}")
    type_name = name[4:].split("_", 1)[0]
    rest = name[4 + len(type_name) + 1:]
    if rest.startswith("pinata") or rest.startswith("common"):
        rest = rest[5:]
    return type_name, rest


def aid_low(rest):
    """The low 57 bits: a 64 bit CRC whose table is the CRC32 table in the high words, over the case folded bytes."""
    h = 0xFFFFFFFFFFFFFFFF
    for c in rest.encode("latin-1"):
        h = ((CRC_TABLE[(c & 0xDF) ^ (h & 0xFF)] << 32) ^ (h >> 8)) & 0xFFFFFFFFFFFFFFFF
    return h & AID_LOW_MASK


# ---------------------------------------------------------------------------------------------------------------------
# The packed database: db_index.bin (every asset name) and debug_hash.bin (aid to caff offset in debug_pack.bin)

class AssetIndex:
    def __init__(self, data_dir):
        packed = os.path.join(data_dir, "packed")
        self.data_dir = data_dir
        self.pack_path = os.path.join(packed, "debug_pack.bin")
        with open(os.path.join(packed, "db_index.bin"), "rb") as f:
            raw = f.read()
        text = zlib.decompress(raw[4:])
        if len(text) != struct.unpack(">I", raw[:4])[0]:
            raise SystemExit("db_index.bin: size word and inflated size differ")
        self.names = {}  # name -> (timestamp, version) as db_index lists them
        for line in text.decode("latin-1").splitlines():
            parts = line.split()
            if parts and parts[0].startswith("aid_"):
                self.names[parts[0]] = (int(parts[1]), parts[2]) if len(parts) >= 3 else (0, "")
        with open(os.path.join(packed, "debug_hash.bin"), "rb") as f:
            raw = f.read()
        count = struct.unpack(">I", raw[:4])[0]
        if 4 + 12 * count != len(raw):
            raise SystemExit("debug_hash.bin is not a count, that many 64 bit aids and that many 32 bit offsets")
        aids = struct.unpack(f">{count}Q", raw[4:4 + 8 * count])
        offsets = struct.unpack(f">{count}I", raw[4 + 8 * count:])
        self.offsets = dict(zip(aids, offsets))
        self._learn_types()

    def _learn_types(self):
        """The type number of each type name (the top 7 bits of its aids), by a vote of the pack's own entries."""
        by_low = collections.defaultdict(list)
        for aid in self.offsets:
            by_low[aid & AID_LOW_MASK].append(aid >> 57)
        votes = collections.defaultdict(collections.Counter)
        self._name_low = {}
        for name in self.names:
            type_name, rest = aid_rest(name)
            low = aid_low(rest)
            self._name_low[name] = (type_name, low)
            for t in by_low.get(low, ()):
                votes[type_name][t] += 1
        # Types whose names share their tails (fxrumble and fxcamshake, say) vote for each other's numbers too, so the
        # strongest pairs are taken first and a number goes to one type only.
        pairs = sorted(((n, type_name, number) for type_name, counter in votes.items() for number, n in counter.items()), key=lambda p: (-p[0], p[1], p[2]))
        self.type_numbers, taken = {}, set()
        for _, type_name, number in pairs:
            if type_name not in self.type_numbers and number not in taken:
                self.type_numbers[type_name] = number
                taken.add(number)
        self.by_aid = {}
        for name, (type_name, low) in self._name_low.items():
            if type_name in self.type_numbers:
                self.by_aid.setdefault((self.type_numbers[type_name] << 57) | low, name)

    def aid(self, name):
        type_name, rest = aid_rest(name)
        if type_name not in self.type_numbers:
            raise ValueError(f"unknown asset type {type_name} in {name}")
        return (self.type_numbers[type_name] << 57) | aid_low(rest)

    def name_of(self, aid):
        return self.by_aid.get(aid)

    def names_of_type(self, type_name):
        prefix = f"aid_{type_name}_"
        return sorted(n for n in self.names if n.startswith(prefix))

    def resolve(self, name):
        """A full aid name for NAME, which may leave out aid_<type>_ (fx emitters are tried first)."""
        if name.startswith("aid_"):
            return name
        for type_name in ("fxemitter", "fxparticle"):
            if f"aid_{type_name}_{name}" in self.names:
                return f"aid_{type_name}_{name}"
        raise SystemExit(f"no fx asset named {name}")


# ---------------------------------------------------------------------------------------------------------------------
# Caff containers (the section library at 0x82930000; MeExtractModels caff.cpp / chunk.cpp)

CAFF_HEADER = struct.Struct(">4s16s13I4BI10I")
BLOCK_INFO = struct.Struct(">IBIIIIIII")
SECTION = struct.Struct(">IIIBB")
CAFF_VERSION = b"07.08.06.0036\0\0\0"


def caff_header_hash(header):
    """The header signature: an ELF hash over the 120 header bytes (taken signed) with the hash field zeroed."""
    h = 0
    for b in header[:24] + b"\0\0\0\0" + header[28:120]:
        h = ((b - 256 if b > 127 else b) + 16 * h) & 0xFFFFFFFF
        high = h & 0xF0000000
        if high:
            h ^= high | (high >> 24)
    return h


class Caff:
    """One caff: its header, the lookup table (table1), the byteswap/relocation table (table2) and its blocks."""

    def __init__(self, f, offset, wanted=None):
        """Reads the caff at `offset`. With `wanted` (a test on a tag), the blocks are only read when a tag passes."""
        f.seek(offset)
        self.header = f.read(CAFF_HEADER.size)
        v = CAFF_HEADER.unpack(self.header)
        if v[0] != b"CAFF":
            raise ValueError(f"no caff at {offset:#x}")
        self.version = v[1]
        (self.header_size, self.header_hash, self.num_assets, self.num_sections, *self.swap_reloc_counts) = v[2:14]
        self.num_pool_items = v[14]
        self.byteswap_flags, self.num_section_types, self.compression, self.num_pools = v[15:19]
        self.section_names_len = v[19]
        self.tables = [v[20:25], v[25:30]]
        self.table1 = self._load(f, self.tables[0][4], self.tables[0][0])
        self.table2 = self._load(f, self.tables[1][4], self.tables[1][0])
        self.blocks = [BLOCK_INFO.unpack_from(self.table1, 33 * i) for i in range(min(self.num_section_types, 2))]
        self.offset = offset
        self._parse_lookup()
        self.block_data = []
        if wanted is None or any(wanted(tag) for tag in self.tags):
            self.block_data = [self._load(f, b[8], b[3]) for b in self.blocks]
            self.end = f.tell()

    def _load(self, f, stored, size):
        raw = f.read(stored)
        return zlib.decompress(raw) if self.compression and stored != size else raw

    def _parse_lookup(self):
        t = self.table1
        at = 33 * self.num_section_types + self.section_names_len
        section_offset = struct.unpack_from(">I", t, at)[0]
        offsets_at = at + 4
        tags_at = offsets_at + 4 * self.num_assets
        starts = struct.unpack_from(f">{self.num_assets}I", t, offsets_at)
        self.tags = []
        for i, start in enumerate(starts):
            end = starts[i + 1] if i + 1 < self.num_assets else section_offset
            self.tags.append(t[tags_at + start:tags_at + end].split(b"\0")[0].decode("latin-1"))
        sections_at = tags_at + section_offset + 4
        self.sections = [SECTION.unpack_from(t, sections_at + SECTION.size * s) for s in range(self.num_sections)]

    def asset_data(self, index):
        """The .data section bytes of asset `index` (0 based)."""
        for asset, start, size, section_type, _ in self.sections:
            if asset == index + 1 and section_type == 1:
                return self.block_data[0][start:start + size]
        return None

    def is_plain_single(self):
        """One asset, one .data section, no byteswaps, relocations or pools: all the fx caffs are like this."""
        return self.num_assets == 1 and self.num_sections == 1 and self.num_section_types == 1 and not any(self.swap_reloc_counts) and not self.table2 and self.num_pools == 0


def build_single_caff(tag, data, alignment=2):
    """A caff holding one asset's .data, laid out as the pack's own single asset caffs are (uncompressed)."""
    name_buffer = b".data\0"
    tag_bytes = tag.encode("latin-1") + b"\0"
    block = BLOCK_INFO.pack(0, alignment, 0, len(data), 0, 0, 0, 0, len(data))
    table1 = block + name_buffer + struct.pack(">I", len(tag_bytes)) + struct.pack(">I", 0) + tag_bytes + b"\0\0\0\0" + SECTION.pack(1, 0, len(data), 1, alignment)
    table1 += b"\0" * (-len(table1) % 4)  # the lookup table is padded to a whole word
    tables = (len(table1), 0, 0, 0, len(table1)) + (0, 0, 0, 0, 0)
    fields = [b"CAFF", CAFF_VERSION, CAFF_HEADER.size, 0, 1, 1] + [0] * 8 + [0, 1, 1, 0, 0, len(name_buffer)] + list(tables)
    header = bytearray(CAFF_HEADER.pack(*fields))
    struct.pack_into(">I", header, 24, caff_header_hash(bytes(header)))
    return bytes(header) + table1 + data


def iter_package_caffs(data_dir, wanted):
    """Every caff of every package bundle (packages/N.pkg: version, caff count, then {?, offset, size} per caff) that
    holds an asset whose tag passes `wanted`: (package file name, caff)."""
    folder = os.path.join(data_dir, "packages")
    for name in sorted(os.listdir(folder), key=lambda n: (len(n), n)):
        if not name.endswith(".pkg"):
            continue
        with open(os.path.join(folder, name), "rb") as f:
            _, count = struct.unpack(">ii", f.read(8))
            infos = [struct.unpack(">iii", f.read(12)) for _ in range(count)]
            for _, offset, _ in infos:
                caff = Caff(f, offset, wanted)
                if caff.block_data:
                    yield name, caff


# ---------------------------------------------------------------------------------------------------------------------
# Opcode schema (the opcode table at 0x821096D0: opcode, name, size in bytes; docs/re/fx_assets.md 4 to 6)
#
# A field is (offset, type, name). Types: u8, u16, i32, u32, f32, bool (a 32 bit word, true/false when 0/1), aid (a 64
# bit asset id, written as its name), str128 / bytes64 (a NUL terminated 128 / 64 byte string), rgba (4 bytes R, G, B,
# A as "#RRGGBBAA"). Bytes no field covers are padding: kept in "padding" when they are not zero.

def _vec(offset, prefix, unit=""):
    return [(offset + 4 * i, "f32", f"{prefix}_{axis}{unit}") for i, axis in enumerate("xyz")]


def _pyr(offset, prefix, unit):
    return [(offset + 4 * i, "f32", f"{prefix}_{axis}{unit}") for i, axis in enumerate(("pitch", "yaw", "roll"))]


def _range(offset, prefix, unit=""):
    return [(offset, "f32", f"{prefix}_min{unit}"), (offset + 4, "f32", f"{prefix}_max{unit}")]


def _on_hit(extra):
    """The fields the OnHit opcodes share (meOnHit 0x8221FDB8): which hits they answer, and their chance."""
    return [(4, "bool", "flag_0x20"), (8, "i32", "hits_from"), (12, "i32", "hits_to"), (16, "f32", "chance")] + extra


OPCODES = {
    2: ("General_End", 8, []),
    3: ("General_ExitIfNot1InX", 8, []),
    4: ("General_SetNearFar", 16, []),
    5: ("General_ExecAsset", 16, []),
    2001: ("RunTime_SetWp", 8, []),
    2002: ("RunTime_SetPYR", 8, []),
    2003: ("RunTime_SetImpactScale", 8, []),
    4001: ("Debug_Tester_SetColour", 8, []),
    4002: ("Debug_Tester_SetFadeRate", 16, []),
    4003: ("Debug_Tester_SetLifeTime", 8, []),
    4004: ("Debug_Tester_SetLineWidth", 8, []),
    4005: ("Debug_Tester_RTSphere", 8, []),
    4006: ("Debug_Tester_RTAxisAlignCube", 8, []),
    4007: ("Debug_Tester_RTCube", 8, []),
    4008: ("Debug_Tester_RTCuboid", 16, []),
    # Particle program (fxparticle assets), run by fxNextGenParticleOpcodeExec 0x8221EC20 and meOnHit 0x8221FDB8.
    7001: ("Particle_SetRGBA", 16, [(4, "rgba", "colour"), (8, "u8", "channel5")]),
    7002: ("Particle_SetRGBARange", 16, [(4, "rgba", "colour_min"), (8, "u8", "channel5_min"), (9, "rgba", "colour_max"), (13, "u8", "channel5_max")]),
    7003: ("Particle_SetGravity", 8, [(4, "f32", "gravity")]),
    7004: ("Particle_SetGravityRange", 16, _range(4, "gravity")),
    7005: ("Particle_Initialise", 8, []),
    7006: ("Particle_ScriptPause", 8, [(4, "i32", "until")]),
    7007: ("Particle_Die", 8, []),
    7008: ("Particle_Disable", 8, []),
    7009: ("Particle_SetFadeAlpha", 16, [(4, "u8", "alpha"), (5, "u8", "channel5")] + _range(8, "time", "_s")),
    7010: ("Particle_SetFadeRGB", 16, [(4, "u8", "red"), (5, "u8", "green"), (6, "u8", "blue")] + _range(8, "time", "_s")),
    7011: ("Particle_SetMaxLifeTime", 8, [(4, "f32", "life_s")]),
    7012: ("Particle_SetMaxLifeTimeRange", 16, _range(4, "life", "_s")),
    7013: ("Particle_Set2DSpin", 8, [(4, "f32", "spin_deg_s")]),
    7014: ("Particle_Set2DSpinRange", 16, _range(4, "spin", "_deg_s")),
    7015: ("Particle_SetScale", 8, [(4, "f32", "scale")]),
    7016: ("Particle_SetScaleRange", 16, _range(4, "scale")),
    7017: ("Particle_SetFadeScale", 16, [(4, "f32", "scale")] + _range(8, "time", "_s")),
    7018: ("Particle_SetPYRWithVelocity", 16, [(4, "bool", "pitch_from_velocity"), (8, "bool", "yaw_from_velocity")]),
    7019: ("Particle_SetHitParameters", 8, [(4, "f32", "hit_radius_scale")]),
    7020: ("Particle_SetWibble", 56, _vec(4, "scale_min") + _vec(16, "scale_max") + [(28, "bool", "random_phase")] + _vec(32, "phase", "_deg") + _vec(44, "speed", "_deg_s")),
    7021: ("Particle_End", 8, [(4, "bool", "recycle")]),
    7022: ("Particle_SetDelay", 16, _range(4, "delay", "_s")),
    7023: ("Particle_SetSpinRange", 32, _pyr(4, "spin_min", "_deg_s") + _pyr(16, "spin_max", "_deg_s")),
    7024: ("Particle_SetHitVelocityScale", 16, [(4, "f32", "bounce_scale"), (8, "f32", "size")]),
    7025: ("Particle_SetRandomHitSpin", 8, []),
    7026: ("Particle_SetDrag", 8, [(4, "f32", "drag")]),
    7027: ("Particle_SetRock", 56, _pyr(4, "angle_min", "_rad") + _pyr(16, "angle_max", "_rad") + [(28, "bool", "random_start")] + _pyr(32, "start", "_rad") + _pyr(44, "speed", "_rad_s")),
    7028: ("Particle_OnHit_DebugPrint", 72, [(4, "bool", "flag_0x20"), (8, "bytes64", "text")]),
    7029: ("Particle_OnHit_ExecAsset", 40, _on_hit([(24, "aid", "effect"), (32, "bool", "yaw_from_velocity"), (36, "bool", "kill")])),
    7030: ("Particle_OnHit_InsertCheapSplat", 32, [(4, "bool", "flag_0x20"), (8, "u32", "word_8"), (12, "u32", "word_12"), (16, "u32", "word_16"), (20, "f32", "value_20"), (24, "u32", "word_24"), (28, "u32", "word_28")]),
    7031: ("Particle_OnHit_InsertWarp", 24, _on_hit([(20, "bool", "kill")])),
    7032: ("Particle_OnHit_Bounce", 40, _on_hit([(20, "f32", "bounce"), (24, "f32", "friction"), (28, "f32", "rock_damping"), (32, "bool", "random_spin")])),
    7033: ("Particle_OnHit_PlayCue", 152, _on_hit([(20, "str128", "cue")])),
    7034: ("Particle_OnHit_Die", 16, [(4, "bool", "flag_0x20"), (8, "i32", "hits_from"), (12, "f32", "chance")]),
    7035: ("Particle_OnHit_PlayFootStep", 24, _on_hit([])),
    7036: ("Particle_OnHit_InsertEmitter", 40, _on_hit([(24, "aid", "emitter"), (32, "bool", "yaw_from_velocity"), (36, "bool", "kill")])),
    7037: ("Particle_OnHit_InsertRumble", 40, _on_hit([(24, "aid", "rumble"), (32, "bool", "kill")])),
    # Emitter description (fxemitter assets), run by fxNextGenEmitterOpcodeReExecEmitter 0x8221AC60.
    8001: ("Emitter_SetPrimitivePoint", 8, []),
    8002: ("Emitter_SetPrimitiveLine", 8, [(4, "f32", "length")]),
    8003: ("Emitter_SetPrimitiveCircle", 24, [(4, "bool", "surface"), (8, "f32", "diameter")] + _range(12, "yaw", "_deg")),
    8004: ("Emitter_SetPrimitiveEllipse", 24, [(4, "bool", "surface"), (8, "f32", "diameter_x"), (12, "f32", "diameter_z")] + _range(16, "yaw", "_deg")),
    8005: ("Emitter_SetPrimitiveFrame", 24, [(4, "bool", "surface"), (8, "f32", "unused_8"), (12, "f32", "size_x"), (16, "f32", "size_z")]),
    8006: ("Emitter_SetPrimitiveCuboid", 24, [(4, "bool", "surface")] + _vec(8, "size")),
    8007: ("Emitter_SetPrimitiveSphere", 32, [(4, "bool", "surface"), (8, "f32", "diameter")] + _range(12, "yaw", "_deg") + _range(20, "pitch", "_deg")),
    8008: ("Emitter_SetPrimitiveEllipsoid", 40, [(4, "bool", "surface")] + _vec(8, "radius") + _range(20, "yaw", "_deg") + _range(28, "pitch", "_deg")),
    8009: ("Emitter_SetPrimitiveTube", 32, [(4, "bool", "surface")] + _vec(8, "size") + _range(20, "pitch", "_deg")),
    8010: ("Emitter_SetPrimitivePYR", 16, _pyr(4, "orientation", "_deg")),
    8011: ("Emitter_SetPrimitiveSpin", 16, _pyr(4, "spin", "_deg_s")),
    8012: ("Emitter_SetPrimitiveOffset", 16, _vec(4, "offset")),
    8013: ("Emitter_SetBasePYR", 16, _pyr(4, "base", "_deg")),
    8014: ("Emitter_SetBaseSpin", 16, _pyr(4, "base_spin", "_deg_s")),
    8015: ("Emitter_SetDraw25D", 104, [
        (8, "aid", "texture"), (16, "aid", "texture2"), (24, "bool", "distortion"), (28, "i32", "z_mode"),
        (32, "i32", "anim_mode"), (36, "f32", "anim_fps"), (40, "f32", "anim_fps_variance_pct"), (44, "bool", "anim_random_start"),
        (48, "bool", "billboard"), (52, "bool", "light_from_velocity"), (56, "i32", "blend"), (60, "bool", "sort"),
        (64, "rgba", "specular_colour"), (68, "f32", "specular_power"), (72, "f32", "distortion_strength"), (76, "rgba", "distortion_colour"),
        (80, "bool", "mask"), (84, "f32", "mask_radius"), (88, "f32", "unused_88"), (92, "bool", "alpha_revsubtract"),
        (96, "bool", "unlit"), (100, "bool", "alpha_to_mask")]),
    8016: ("Emitter_SetDrawPrimitive", 8, [(4, "i32", "render_type")]),
    8017: ("Emitter_Create", 152, [(4, "u8", "priority"), (6, "u16", "max_particles"), (8, "aid", "particle"), (16, "str128", "cue"), (144, "bool", "face_camera"), (148, "f32", "aspect")]),
    8018: ("Emitter_SetReleaseRate", 16, [(4, "f32", "rate_per_s"), (8, "bool", "burst")]),
    8019: ("Emitter_SetLifeTime", 16, [(4, "f32", "life_s"), (8, "bool", "forever")]),
    8020: ("Emitter_SetParticle", 16, [(8, "aid", "particle")]),
    8021: ("Emitter_SetHitSfx", 264, [(4, "str128", "cue_a"), (132, "str128", "cue_b")]),
    8022: ("Emitter_SetHitFx", 16, [(8, "aid", "effect")]),
    8023: ("Emitter_SetVelocityFromCentre", 24, [(4, "i32", "mode")] + _range(8, "speed") + [(16, "f32", "inherit_velocity")]),
    8024: ("Emitter_SetVelocitySpray", 120, [(4, "i32", "mode")] + _range(8, "speed") + [(16, "f32", "inherit_velocity")] + _range(20, "pitch", "_deg") + _range(28, "yaw", "_deg") + _range(36, "roll", "_deg")
           + _pyr(44, "spin", "_rad_s") + _pyr(56, "orientation", "_rad") + [(68, "bool", "orientation_from_facing"), (72, "i32", "shape")]
           + _vec(76, "shape_size") + [(88, "f32", "shape_pitch_min_rad"), (92, "f32", "shape_yaw_min_rad"), (96, "f32", "shape_unused_96"), (100, "f32", "shape_pitch_max_rad"), (104, "f32", "shape_yaw_max_rad"), (108, "f32", "shape_unused_108")]
           + [(112, "bool", "shape_surface"), (116, "bool", "from_position")]),
    8025: ("Emitter_SetJitter", 16, _vec(4, "jitter")),
    8026: ("Emitter_SetDrawModel", 16, [(8, "aid", "model")]),
    8027: ("Emitter_SetScaleVariation", 16, [(4, "f32", "scale"), (8, "f32", "variance")]),
}
OPCODE_BY_NAME = {name: op for op, (name, _, _) in OPCODES.items()}
END = 2
FIELD_SIZES = {"u8": 1, "u16": 2, "i32": 4, "u32": 4, "f32": 4, "bool": 4, "aid": 8, "str128": 128, "rgba": 4, "bytes64": 64}


def _check_schema():
    for op, (name, size, fields) in OPCODES.items():
        used = bytearray(size)
        used[0:4] = b"\1\1\1\1"
        for offset, kind, field in fields:
            end = offset + FIELD_SIZES[kind]
            if end > size or any(used[offset:end]):
                raise AssertionError(f"{name}.{field} overlaps or runs past the record")
            used[offset:end] = b"\1" * (end - offset)


_check_schema()

# ---------------------------------------------------------------------------------------------------------------------
# Values: float32 written as the shortest decimal that reads back to the same bits


def f32_to_json(bits):
    value = struct.unpack(">f", struct.pack(">I", bits))[0]
    if math.isnan(value) or math.isinf(value):
        return f"f32:{bits:08x}"
    for digits in range(1, 10):
        text = f"{value:.{digits}g}"
        if struct.unpack(">I", struct.pack(">f", float(text)))[0] == bits:
            return float(text)
    return value


def f32_from_json(value):
    if isinstance(value, str) and value.startswith("f32:"):
        return struct.pack(">I", int(value[4:], 16))
    return struct.pack(">f", float(value))


class Codec:
    """Opcode streams to JSON records and back. Asset ids are written as names when the index knows them."""

    def __init__(self, index):
        self.index = index

    # -- decoding --

    def decode_field(self, data, offset, kind):
        if kind == "u8":
            return data[offset]
        if kind == "u16":
            return struct.unpack_from(">H", data, offset)[0]
        if kind == "i32":
            return struct.unpack_from(">i", data, offset)[0]
        if kind == "u32":
            return struct.unpack_from(">I", data, offset)[0]
        if kind == "f32":
            return f32_to_json(struct.unpack_from(">I", data, offset)[0])
        if kind == "bool":
            word = struct.unpack_from(">I", data, offset)[0]
            return bool(word) if word in (0, 1) else word
        if kind == "aid":
            aid = struct.unpack_from(">Q", data, offset)[0]
            if aid == 0:
                return None
            name = self.index.name_of(aid)
            return name if name is not None else f"0x{aid:016x}"
        if kind == "rgba":
            return "#" + data[offset:offset + 4].hex()
        if kind in ("str128", "bytes64"):
            size = FIELD_SIZES[kind]
            raw = data[offset:offset + size]
            text = raw.split(b"\0", 1)[0]
            return text.decode("latin-1")
        raise ValueError(kind)

    def decode_record(self, data, at):
        op = struct.unpack_from(">I", data, at)[0]
        if op not in OPCODES:
            raise ValueError(f"unknown opcode {op} at {at}")
        name, size, fields = OPCODES[op]
        rec = data[at:at + size]
        if len(rec) != size:
            raise ValueError(f"{name} at {at} runs past the end of the asset")
        out = {"op": name}
        covered = bytearray(size)
        covered[0:4] = b"\1\1\1\1"
        for offset, kind, field in fields:
            out[field] = self.decode_field(rec, offset, kind)
            fsize = FIELD_SIZES[kind]
            covered[offset:offset + fsize] = b"\1" * fsize
            if kind in ("str128", "bytes64"):
                text_len = len(rec[offset:offset + fsize].split(b"\0", 1)[0])
                covered[offset + text_len + 1:offset + fsize] = b"\0" * (fsize - text_len - 1)  # what follows the NUL is padding
        padding = {}
        i = 0
        while i < size:
            if covered[i]:
                i += 1
                continue
            j = i
            while j < size and not covered[j]:
                j += 1
            run = rec[i:j]
            if any(run):
                first = next(k for k, b in enumerate(run) if b)
                last = max(k for k, b in enumerate(run) if b)
                padding[f"+{i + first}"] = run[first:last + 1].hex()
            i = j
        if padding:
            out["padding"] = padding
        return out, size, op

    def decode_stream(self, data):
        """The records up to and including opcode 2 (End), which is left out of the list; anything after it is kept."""
        records, at = [], 0
        while True:
            rec, size, op = self.decode_record(data, at)
            at += size
            if op == END and set(rec) == {"op"}:
                break
            records.append(rec)
            if op == END:
                break
        doc = {"records": records}
        if at != len(data):
            doc["trailing"] = data[at:].hex()
        return doc

    # -- encoding --

    def encode_field(self, buf, offset, kind, value, where):
        if kind == "u8":
            buf[offset] = int(value)
        elif kind == "u16":
            struct.pack_into(">H", buf, offset, int(value))
        elif kind == "i32":
            struct.pack_into(">i", buf, offset, int(value))
        elif kind == "u32":
            struct.pack_into(">I", buf, offset, int(value))
        elif kind == "f32":
            buf[offset:offset + 4] = f32_from_json(value)
        elif kind == "bool":
            struct.pack_into(">I", buf, offset, int(value))
        elif kind == "aid":
            if value is None:
                aid = 0
            elif value.startswith("0x"):
                aid = int(value, 16)
            else:
                aid = self.index.aid(value)
            struct.pack_into(">Q", buf, offset, aid)
        elif kind == "rgba":
            raw = bytes.fromhex(value.lstrip("#"))
            if len(raw) != 4:
                raise ValueError(f"{where}: a colour is #RRGGBBAA")
            buf[offset:offset + 4] = raw
        elif kind in ("str128", "bytes64"):
            raw = value.encode("latin-1")
            if len(raw) >= FIELD_SIZES[kind]:
                raise ValueError(f"{where}: text longer than {FIELD_SIZES[kind] - 1} bytes")
            buf[offset:offset + len(raw)] = raw
        else:
            raise ValueError(kind)

    def encode_record(self, rec):
        name = rec.get("op")
        if name not in OPCODE_BY_NAME:
            raise ValueError(f"unknown op {name!r}")
        op = OPCODE_BY_NAME[name]
        _, size, fields = OPCODES[op]
        known = {"op", "padding"} | {field for _, _, field in fields}
        extra = set(rec) - known
        if extra:
            raise ValueError(f"{name}: unknown fields {sorted(extra)}")
        buf = bytearray(size)
        struct.pack_into(">I", buf, 0, op)
        for offset, kind, field in fields:
            if field in rec:
                self.encode_field(buf, offset, kind, rec[field], f"{name}.{field}")
        for where, hex_bytes in rec.get("padding", {}).items():
            at = int(where.lstrip("+"))
            raw = bytes.fromhex(hex_bytes)
            buf[at:at + len(raw)] = raw
        return bytes(buf)

    def encode_stream(self, doc):
        out = b"".join(self.encode_record(rec) for rec in doc["records"])
        if not doc["records"] or doc["records"][-1]["op"] != "General_End":
            out += struct.pack(">II", END, 0)
        return out + bytes.fromhex(doc.get("trailing", ""))


# ---------------------------------------------------------------------------------------------------------------------
# Documents

FORMAT = "detip-fx/1"


class Library:
    """The fx assets of the packed database, decoded on demand."""

    KINDS = ("fxemitter", "fxparticle")

    def __init__(self, data_dir):
        self.index = AssetIndex(data_dir)
        self.codec = Codec(self.index)
        self._pack = open(self.index.pack_path, "rb")

    def names(self, kinds=KINDS):
        return [n for kind in kinds for n in self.index.names_of_type(kind)]

    def caff(self, name):
        aid = self.index.aid(name)
        if aid not in self.index.offsets:
            raise KeyError(f"{name} is not in debug_pack.bin")
        return Caff(self._pack, self.index.offsets[aid])

    def load(self, name):
        caff = self.caff(name)
        if not caff.is_plain_single():
            raise ValueError(f"{name}: its caff is not a plain single asset caff")
        return caff, caff.asset_data(0)

    def decode(self, name, caff=None, data=None):
        if data is None:
            caff, data = self.load(name)
        kind = aid_rest(name)[0]
        doc = {"format": FORMAT, "asset": name, "kind": kind}
        if caff is not None:
            tag_name, *rest = caff.tags[0].split(",")
            doc["caff_tag"] = {"asset": tag_name, "timestamp": int(rest[0]) if rest else 0, "version": rest[1] if len(rest) > 1 else ""}
        doc.update(self.codec.decode_stream(data))
        return doc

    def encode(self, doc):
        if doc.get("format") != FORMAT:
            raise ValueError(f"not a {FORMAT} document")
        return self.codec.encode_stream(doc)

    def encode_caff(self, doc, data=None):
        data = self.encode(doc) if data is None else data
        tag = doc.get("caff_tag", {})
        text = f"{tag.get('asset', doc['asset'])},{tag.get('timestamp', 0)},{tag.get('version', '1.00')}"
        return build_single_caff(text, data)


def doc_text(doc):
    return json.dumps(doc, indent=1, ensure_ascii=False) + "\n"


# ---------------------------------------------------------------------------------------------------------------------
# What the parser makes of an emitter (fxNextGenEmitterOpcodeReExecEmitter, fxNextGenEmitterSetSpriteParams)

RENDER_TYPES = {0: "billboard sprite", 1: "lit billboard sprite", 2: "oriented sprite", 3: "lit oriented sprite", 4: "distortion", 6: "triangle", 7: "model"}
SPRITE_BLEND = {0: "alpha", 1: "additive", 2: "subtractive"}
Z_MODES = {0: "no test, no write", 1: "test and write", 2: "test, no write", 3: "no test, write"}
SHAPES = {0: "point", 1: "line", 2: "xz ellipse", 3: "xz frame", 4: "cuboid", 5: "ellipsoid", 6: "x tube"}
SHAPE_OPS = {"Emitter_SetPrimitivePoint": 0, "Emitter_SetPrimitiveLine": 1, "Emitter_SetPrimitiveCircle": 2, "Emitter_SetPrimitiveEllipse": 2, "Emitter_SetPrimitiveFrame": 3, "Emitter_SetPrimitiveCuboid": 4, "Emitter_SetPrimitiveSphere": 5, "Emitter_SetPrimitiveEllipsoid": 5, "Emitter_SetPrimitiveTube": 6}
SPRAY_MODES = {0: 3, 1: 4, 2: 5}
VELOCITY_MODES = {0: "none", 1: "away from the base", 2: "away from the current position", 3: "spray", 4: "spray turned by the facing", 5: "spray (second form)"}
ANIM_MODES = {0: "once", 1: "loop", 2: "ping pong, random direction", 3: "none"}
PAUSE_UNTIL = {0: "falling", 1: "falling faster than 20", 2: "fades done", 3: "third hit", 4: "first hit", 5: "delay over"}


TEXTURE_TYPE = 1  # the type number of aid_texture_ ids: 8015 makes a model of any other asset


def aid_type(index, value):
    return (int(value, 16) if value.startswith("0x") else index.aid(value)) >> 57


def emitter_summary(doc, index):
    """Render type, blend, Z mode, spawn shape and velocity mode as the parser leaves them on the emitter (the render
    type starts at 6, as fxNextGenEmitterCreateInSlot sets it)."""
    s = {"render_type": 6, "blend": None, "z_mode": None, "shape": 0, "velocity_mode": 0}
    for rec in doc["records"]:
        op = rec["op"]
        if op == "Emitter_SetDraw25D" and rec["texture"] is not None:
            if aid_type(index, rec["texture"]) != TEXTURE_TYPE:
                s["render_type"], s["z_mode"] = 7, rec["z_mode"]
            elif rec["distortion"]:
                s["render_type"] = 4
            else:
                lit = rec["texture2"] is not None and not rec["mask"]
                s["render_type"] = (1 if rec["billboard"] else 3) if lit else (0 if rec["billboard"] else 2)
                s["blend"], s["z_mode"] = rec["blend"], rec["z_mode"]
        elif op == "Emitter_SetDrawPrimitive":
            s["render_type"] = rec["render_type"]
        elif op == "Emitter_SetDrawModel" and rec["model"] is not None:
            s["render_type"], s["z_mode"] = 7, 1
        elif op in SHAPE_OPS:
            s["shape"] = SHAPE_OPS[op]
        elif op == "Emitter_SetVelocitySpray":
            s["shape"] = rec["shape"]
            s["velocity_mode"] = 2 if rec["from_position"] else SPRAY_MODES.get(rec["mode"], 3)
        elif op == "Emitter_SetVelocityFromCentre":
            s["velocity_mode"] = {0: 1, 1: 2}.get(rec["mode"], s["velocity_mode"])
    return s


# ---------------------------------------------------------------------------------------------------------------------
# The FX Emitter asset's model (src/modding/fx/fx_model.h, which this mirrors): one asset is a whole effect, the emitter
# and its particle program, as a stack of modules, each a struct of one record's fields. The records are written in the
# order the game's own tool wrote them; an effect laid out any other way keeps its records as they are, in raw_records.

# The emitter's modules in record order: (asset field, record, the bool field saying whether it's there, or None).
EMITTER_MODULES = [
    ("create", "Emitter_Create", None),
    ("offset", "Emitter_SetPrimitiveOffset", "offset_on"),
    ("scale_variation", "Emitter_SetScaleVariation", None),
    ("spray", "Emitter_SetVelocitySpray", None),
    ("draw", "Emitter_SetDraw25D", None),
    ("jitter", "Emitter_SetJitter", None),
    ("life", "Emitter_SetLifeTime", None),
    ("rate", "Emitter_SetReleaseRate", None),
]
# The particle program's, after its hits: the hit parameters (optional), the initial state, then the keys and the end.
HIT_PARAMETERS_MODULE = ("hit_parameters", "Particle_SetHitParameters", "hit_parameters_on")
PARTICLE_MODULES = [
    ("drag", "Particle_SetDrag", None),
    ("gravity", "Particle_SetGravity", None),
    ("size", "Particle_SetScale", None),
    ("colour", "Particle_SetRGBA", None),
    ("wibble", "Particle_SetWibble", None),
    ("face_velocity", "Particle_SetPYRWithVelocity", None),
    ("rock", "Particle_SetRock", None),
    ("spin", "Particle_SetSpinRange", None),
]
END_MODULE = ("end", "Particle_End", None)
# Record fields a module leaves out: the Create's particle, which compiling sets.
MODULE_SKIP = {"Emitter_Create": {"particle"}}
# What an optional module holds while it's off (as a new effect has it).
OPTIONAL_DEFAULT = {"offset": {"offset_x": 0.0, "offset_y": 0.0, "offset_z": 0.0}, "hit_parameters": {"hit_radius_scale": 0.6}}

# TiP/FxHit: one struct for every on hit record, its kind the record's name after the prefix, each kind using its own
# fields of the union. Record fields keep their names but the first.
HIT_PREFIX = "Particle_OnHit_"
HIT_RENAME = {"flag_0x20": "flag"}
HIT_DEFAULT = {
    "kind": "Bounce", "flag": True, "hits_from": 0, "hits_to": 2, "chance": 1.0, "effect": "", "emitter": "", "rumble": "", "yaw_from_velocity": False, "kill": False,
    "bounce": 0.3, "friction": 1.0, "rock_damping": 1.0, "random_spin": False, "cue": "", "text": "", "word_8": 0, "word_12": 0, "word_16": 0, "value_20": 0.0, "word_24": 0, "word_28": 0,
}

# TiP/FxKey: [SetFadeScale] [SetFadeRGB] [SetFadeAlpha] SetDelay ScriptPause, flat: (the bool field saying whether the
# record is there, or None for one always there; the record; its fields as the key names them).
KEY_PARTS = [
    ("scale_on", "Particle_SetFadeScale", {"scale": "scale", "time_min_s": "scale_time_min_s", "time_max_s": "scale_time_max_s"}),
    ("rgb_on", "Particle_SetFadeRGB", {"red": "red", "green": "green", "blue": "blue", "time_min_s": "rgb_time_min_s", "time_max_s": "rgb_time_max_s"}),
    ("alpha_on", "Particle_SetFadeAlpha", {"alpha": "alpha", "channel5": "alpha_channel5", "time_min_s": "alpha_time_min_s", "time_max_s": "alpha_time_max_s"}),
    (None, "Particle_SetDelay", {"delay_min_s": "delay_min_s", "delay_max_s": "delay_max_s"}),
    (None, "Particle_ScriptPause", {"until": "until"}),
]
KEY_DEFAULT = {
    "scale_on": False, "scale": 1.0, "scale_time_min_s": 1.0, "scale_time_max_s": 1.0,
    "rgb_on": False, "red": 255, "green": 255, "blue": 255, "rgb_time_min_s": 1.0, "rgb_time_max_s": 1.0,
    "alpha_on": True, "alpha": 0, "alpha_channel5": 127, "alpha_time_min_s": 1.0, "alpha_time_max_s": 1.0,
    "delay_min_s": 1.0, "delay_max_s": 1.0, "until": 5,
}


class NotModules(Exception):
    """The records aren't laid out as the modules write them: why."""


def _record_fields(op):
    return OPCODES[OPCODE_BY_NAME[op]][2]


def _struct_value(kind, value, where):
    """A record field's value as a module struct holds it (an aid "" for none), or NotModules for one it can't hold."""
    if kind == "aid":
        if value is None:
            return ""
        if isinstance(value, str):
            return value
    elif kind == "bool":
        if isinstance(value, bool):
            return value
    elif kind == "f32":
        if isinstance(value, (int, float)) and not isinstance(value, bool):
            return value
    elif kind in ("u8", "u16", "i32", "u32"):
        if isinstance(value, int) and not isinstance(value, bool):
            return value
    elif isinstance(value, str):
        return value
    raise NotModules(f"{where} is {value!r}, which a module can't hold")


def _record_value(kind, value):
    return None if kind == "aid" and value == "" else value


def module_from_record(rec, op, rename=None, where=None):
    """A module's struct from one record, which has to be `op`."""
    where = where or op
    if rec["op"] != op:
        raise NotModules(f"{where}: {rec['op']} where {op} goes")
    if "padding" in rec:
        raise NotModules(f"{where}: {op} has padding bytes")
    rename = rename or {}
    skip = MODULE_SKIP.get(op, set())
    return {rename.get(name, name): _struct_value(kind, rec[name], f"{where}.{name}") for _, kind, name in _record_fields(op) if name not in skip}


def record_from_module(values, op, rename=None):
    rename = rename or {}
    skip = MODULE_SKIP.get(op, set())
    rec = {"op": op}
    for _, kind, name in _record_fields(op):
        if name not in skip:
            rec[name] = _record_value(kind, values[rename.get(name, name)])
    return rec


def _modules(emitter, particle):
    """The asset fields of records laid out as the modules write them, else NotModules saying where they aren't."""
    fields = {"imported_from": "", "replaces": "", "raw_records": ""}
    at = 0

    def take(records, module, where):
        nonlocal at
        name, op, on = module
        if on is not None:
            fields[on] = at < len(records) and records[at]["op"] == op
            if not fields[on]:
                fields[name] = dict(OPTIONAL_DEFAULT[name])
                return
        if at >= len(records):
            raise NotModules(f"{where}: {op} missing")
        fields[name] = module_from_record(records[at], op, where=where)
        at += 1

    for module in EMITTER_MODULES:
        take(emitter, module, "emitter")
    if at != len(emitter):
        raise NotModules(f"emitter: {emitter[at]['op']} after the last module")

    at = 0
    fields["hit_parameters_on"] = False
    fields["hits"] = []
    while at < len(particle) and particle[at]["op"].startswith(HIT_PREFIX):
        op = particle[at]["op"]
        hit = dict(HIT_DEFAULT, kind=op[len(HIT_PREFIX):])
        hit.update(module_from_record(particle[at], op, HIT_RENAME, f"hits[{len(fields['hits'])}]"))
        fields["hits"].append(hit)
        at += 1
    take(particle, HIT_PARAMETERS_MODULE, "particle")
    for module in PARTICLE_MODULES:
        take(particle, module, "particle")
    fields["keys"] = []
    while at < len(particle) and particle[at]["op"] != END_MODULE[1]:
        where = f"keys[{len(fields['keys'])}]"
        key = dict(KEY_DEFAULT)
        for on, op, names in KEY_PARTS:
            present = at < len(particle) and particle[at]["op"] == op
            if on is not None:
                key[on] = present
            elif not present:
                raise NotModules(f"{where}: {particle[at]['op'] if at < len(particle) else 'the end'} where {op} goes")
            if present:
                values = module_from_record(particle[at], op, where=where)
                key.update({names[n]: v for n, v in values.items()})
                at += 1
        fields["keys"].append(key)
    take(particle, END_MODULE, "particle")
    if at != len(particle):
        raise NotModules(f"particle: {particle[at]['op']} after Particle_End")
    return fields


def _create_particle(emitter):
    """The particle program an emitter's Create names, "" for none."""
    create = next((r for r in emitter if r["op"] == "Emitter_Create"), None)
    return (create["particle"] or "") if create else ""


def modules_or_reason(emitter, particle):
    """(fields, None) for records that make modules and compile back to themselves, else (None, why)."""
    try:
        fields = _modules(emitter, particle)
        again = to_records(fields, _create_particle(emitter))
        if again["emitter"] != emitter or again["particle"] != particle:
            raise NotModules("the modules compile to other records")
        return fields, None
    except NotModules as error:
        return None, str(error)


def raw_text(emitter, particle):
    """raw_records' text: {"emitter": [...], "particle": [...]} with a record on each line."""
    def stream(records):
        return "[]" if not records else "[\n" + ",\n".join("  " + json.dumps(r, ensure_ascii=False) for r in records) + "\n ]"
    return '{\n "emitter": ' + stream(emitter) + ',\n "particle": ' + stream(particle) + "\n}"


def raw_fields(emitter, particle):
    return {"imported_from": "", "replaces": "", "raw_records": raw_text(emitter, particle)}


def from_records(emitter, particle):
    """The asset fields for an effect's records (each stream's records without its General_End): the modules, or
    raw_records holding the records as they are when either stream isn't laid out as the modules write it."""
    fields, _ = modules_or_reason(emitter, particle)
    return fields if fields is not None else raw_fields(emitter, particle)


def to_records(fields, particle_name):
    """{"emitter": [...], "particle": [...]}: the records the fields make, the Create naming `particle_name` ("" for
    none); raw_records as they are."""
    raw = fields.get("raw_records") or ""
    if raw.strip():
        doc = json.loads(raw)
        return {"emitter": doc.get("emitter", []), "particle": doc.get("particle", [])}
    emitter = []
    for name, op, on in EMITTER_MODULES:
        if on is None or fields[on]:
            emitter.append(record_from_module(fields[name], op))
    emitter[0]["particle"] = particle_name or None
    particle = []
    for hit in fields["hits"]:
        particle.append(record_from_module(hit, HIT_PREFIX + hit["kind"], HIT_RENAME))
    for name, op, on in [HIT_PARAMETERS_MODULE] + PARTICLE_MODULES:
        if on is None or fields[on]:
            particle.append(record_from_module(fields[name], op))
    for key in fields["keys"]:
        for on, op, names in KEY_PARTS:
            if on is None or key[on]:
                rec = {"op": op}
                rec.update({n: key[k] for n, k in names.items()})
                particle.append(rec)
    particle.append(record_from_module(fields["end"], END_MODULE[1]))
    return {"emitter": emitter, "particle": particle}


def game_effects(lib):
    """Every game effect: (emitter name, emitter bytes, particle name or "", particle bytes or None)."""
    for name in lib.index.names_of_type("fxemitter"):
        _, data = lib.load(name)
        particle_name = _create_particle(lib.codec.decode_stream(data)["records"])
        particle_data = None
        if particle_name:
            _, particle_data = lib.load(particle_name)
        yield name, data, particle_name, particle_data


def effect_fields(lib, name):
    emitter = lib.codec.decode_stream(lib.load(name)[1])["records"]
    particle_name = _create_particle(emitter)
    particle = lib.codec.decode_stream(lib.load(particle_name)[1])["records"] if particle_name else []
    return from_records(emitter, particle)


# ---------------------------------------------------------------------------------------------------------------------
# Commands

def cmd_list(lib, args):
    for name in lib.names():
        print(name)


def cmd_decode(lib, args):
    name = lib.index.resolve(args.name)
    text = doc_text(lib.decode(name))
    if args.output:
        with open(args.output, "w", encoding="utf-8") as f:
            f.write(text)
    else:
        sys.stdout.write(text)


def cmd_encode(lib, args):
    with open(args.file, encoding="utf-8") as f:
        doc = json.load(f)
    data = lib.encode_caff(doc) if args.caff else lib.encode(doc)
    out = args.output or os.path.splitext(args.file)[0] + (".caff" if args.caff else ".bin")
    with open(out, "wb") as f:
        f.write(data)
    print(f"{out}: {len(data)} bytes, {doc['asset']} aid 0x{lib.index.aid(doc['asset']):016x}")


def cmd_verify(lib, args):
    names = lib.names()
    good_data = good_caff = 0
    bad = []
    pack_bytes = {}
    for name in names:
        try:
            caff, data = lib.load(name)
            doc = json.loads(doc_text(lib.decode(name, caff, data)))
            encoded = lib.encode(doc)
            pack_bytes[name] = data
            if encoded != data:
                bad.append((name, "asset bytes differ"))
                continue
            good_data += 1
            lib._pack.seek(caff.offset)
            original = lib._pack.read(caff.end - caff.offset)
            if lib.encode_caff(doc, encoded) == original:
                good_caff += 1
            else:
                bad.append((name, "rebuilt caff differs"))
        except Exception as error:  # report every failure, keep going
            bad.append((name, f"{type(error).__name__}: {error}"))
    print(f"{len(names)} fx assets in debug_pack.bin: {good_data} asset round trips byte identical, {good_caff} caff rebuilds byte identical")
    for name, why in bad:
        print(f"  {name}: {why}")
    if args.packages:
        verify_packages(lib, pack_bytes)
    return 0 if not bad else 1


def verify_packages(lib, pack_bytes):
    """Every fx asset copy in the package bundles: does it match the pack, and does it round trip itself."""
    copies = collections.Counter()
    same = differ = unknown = trips = 0
    differing = set()
    def is_fx(tag):
        return tag.startswith("aid_fxemitter_") or tag.startswith("aid_fxparticle_")

    for package, caff in iter_package_caffs(lib.index.data_dir, is_fx):
        for i, tag in enumerate(caff.tags):
            name = tag.split(",")[0]
            if not is_fx(name):
                continue
            data = caff.asset_data(i)
            copies[name] += 1
            if lib.encode(json.loads(doc_text(lib.decode(name, None, data)))) == data:
                trips += 1
            if name not in pack_bytes:
                unknown += 1
            elif pack_bytes[name] == data:
                same += 1
            else:
                differ += 1
                differing.add(name)
    total = sum(copies.values())
    print(f"packages: {total} fx asset copies of {len(copies)} assets; {trips} round trip byte identical; {same} match the pack copy, {differ} differ, {unknown} not in the pack")
    for name in sorted(differing):
        print(f"  differs from the pack: {name}")


def cmd_dump(lib, args):
    for kind in Library.KINDS:
        os.makedirs(os.path.join(args.dir, kind), exist_ok=True)
    count = 0
    for name in lib.names():
        doc = lib.decode(name)
        with open(os.path.join(args.dir, doc["kind"], name + ".json"), "w", encoding="utf-8") as f:
            f.write(doc_text(doc))
        count += 1
    print(f"{count} assets written under {args.dir}")


def _table(title, counter, labels=None):
    print(f"\n{title}")
    for key, n in sorted(counter.items(), key=lambda kv: (-kv[1], str(kv[0]))):
        label = f"{key} ({labels[key]})" if labels and key in labels else str(key)
        print(f"  {n:5}  {label}")


def cmd_survey(lib, args):
    ops = {kind: collections.Counter() for kind in Library.KINDS}
    counts = collections.Counter()
    render, blend, zmode, shape, velocity, anim, pause, priority = (collections.Counter() for _ in range(8))
    flags = collections.Counter()
    textures, particles_used = set(), collections.Counter()
    for name in lib.names():
        doc = lib.decode(name)
        kind = doc["kind"]
        counts[kind] += 1
        for rec in doc["records"]:
            ops[kind][rec["op"]] += 1
            if rec["op"] == "Particle_ScriptPause":
                pause[rec["until"]] += 1
            if rec["op"] == "Emitter_SetDraw25D":
                anim[rec["anim_mode"]] += 1
                textures.update(t for t in (rec["texture"], rec["texture2"]) if t)
                for flag in ("distortion", "billboard", "light_from_velocity", "sort", "mask", "alpha_revsubtract", "unlit", "alpha_to_mask", "anim_random_start"):
                    if rec[flag]:
                        flags[flag] += 1
            if rec["op"] == "Emitter_Create":
                priority[rec["priority"]] += 1
                particles_used[rec["particle"]] += 1
                if rec["face_camera"]:
                    flags["face_camera"] += 1
                if rec["cue"]:
                    flags["create cue"] += 1
            if rec["op"] == "Emitter_SetReleaseRate" and rec["burst"]:
                flags["burst"] += 1
            if rec["op"] == "Emitter_SetLifeTime" and rec["forever"]:
                flags["runs forever"] += 1
        if kind == "fxemitter":
            s = emitter_summary(doc, lib.index)
            if any(r["op"] == "Emitter_Create" for r in doc["records"]):
                render[s["render_type"]] += 1
                blend[s["blend"]] += 1
                zmode[s["z_mode"]] += 1
                shape[s["shape"]] += 1
                velocity[s["velocity_mode"]] += 1
            else:
                counts["fxemitter patches (no Emitter_Create)"] += 1
    print("Assets")
    for kind, n in counts.items():
        print(f"  {n:5}  {kind}")
    for kind in Library.KINDS:
        _table(f"Opcodes in {kind} assets", ops[kind])
    _table("Render type (emitter +504)", render, RENDER_TYPES)
    _table("Sprite blend (8015 blend; None for models and distortion)", blend, SPRITE_BLEND)
    _table("Z mode (8015 z_mode)", zmode, Z_MODES)
    _table("Spawn shape (emitter +364)", shape, SHAPES)
    _table("Velocity mode (emitter +416)", velocity, VELOCITY_MODES)
    _table("Frame animation mode (8015 anim_mode)", anim, ANIM_MODES)
    _table("Emitter list priority (8017 priority)", priority)
    _table("Flags set", flags)
    _table("Particle program waits (7006 until)", pause, PAUSE_UNTIL)
    shared = sum(1 for n in particles_used.values() if n > 1)
    print(f"\n{len(textures)} distinct textures; {len(particles_used)} distinct fx particles named by Emitter_Create, {shared} of them by more than one emitter")


def cmd_model(lib, args):
    name = args.name if args.name.startswith("aid_") else f"aid_fxemitter_{args.name}"
    fields = effect_fields(lib, name)
    fields["imported_from"] = name[len("aid_fxemitter_"):]
    sys.stdout.write(json.dumps(fields, indent=1, ensure_ascii=False) + "\n")


def cmd_model_verify(lib, args):
    """Every game effect through the model and back: records, asset fields (as JSON text, as a file holds them),
    records, bytes, both assets compared with the game's."""
    effects = same = modules = raw = 0
    bad, raw_why = [], []
    named = set()
    for name, data, particle_name, particle_data in game_effects(lib):
        effects += 1
        named.add(particle_name)
        try:
            emitter = lib.codec.decode_stream(data)["records"]
            particle = lib.codec.decode_stream(particle_data)["records"] if particle_data is not None else []
            fields, why = modules_or_reason(emitter, particle)
            if fields is None:
                fields = raw_fields(emitter, particle)
                raw_why.append((name, why))
            fields = json.loads(json.dumps(fields, indent=1, ensure_ascii=False))
            records = to_records(fields, particle_name)
            emitter_ok = lib.codec.encode_stream({"records": records["emitter"]}) == data
            particle_ok = particle_data is None or lib.codec.encode_stream({"records": records["particle"]}) == particle_data
            if fields["raw_records"]:
                raw += 1
            else:
                modules += 1
            if emitter_ok and particle_ok:
                same += 1
            else:
                bad.append((name, ", ".join(w for w, ok in (("emitter bytes differ", emitter_ok), ("particle bytes differ", particle_ok)) if not ok)))
        except Exception as error:  # report every failure, keep going
            bad.append((name, f"{type(error).__name__}: {error}"))
    unnamed = [n for n in lib.index.names_of_type("fxparticle") if n not in named]
    print(f"{effects} game effects: {same} byte identical through the model, {modules} as modules, {raw} as raw records; {len(unnamed)} fx particles no emitter's Create names are in none")
    for name, why in raw_why:
        print(f"  raw: {name}: {why}")
    for name, why in bad:
        print(f"  FAILED: {name}: {why}")
    return 0 if not bad else 1


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--game-root", help="the game root (default: [title] game_root of retip.toml)")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("list")
    p = sub.add_parser("decode")
    p.add_argument("name")
    p.add_argument("-o", "--output")
    p = sub.add_parser("encode")
    p.add_argument("file")
    p.add_argument("-o", "--output")
    p.add_argument("--caff", action="store_true", help="write a whole single asset caff instead of the bare asset")
    p = sub.add_parser("verify")
    p.add_argument("--packages", action="store_true", help="also check every copy in the package bundles")
    p = sub.add_parser("dump")
    p.add_argument("dir")
    sub.add_parser("survey")
    p = sub.add_parser("model")
    p.add_argument("name")
    sub.add_parser("model-verify")
    args = parser.parse_args(argv)
    lib = Library(find_data_dir(args.game_root))
    handler = {"list": cmd_list, "decode": cmd_decode, "encode": cmd_encode, "verify": cmd_verify, "dump": cmd_dump, "survey": cmd_survey, "model": cmd_model, "model-verify": cmd_model_verify}[args.command]
    return handler(lib, args) or 0


if __name__ == "__main__":
    sys.exit(main())
