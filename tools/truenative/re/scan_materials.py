#!/usr/bin/env python3
"""Collect the material data of every model in the game files: custom shader constant tables,
technique names and which compiled shaders each technique uses.

Background (docs/re/shaders.md): a model ("scenegraph") asset carries
  * two tables of 44 byte entries { char name[32]; u32 count; u32 register; u32 semantic } in its
    .data section, the vertex shader table first and the pixel shader table right behind it. The
    game matches the names against VS_ConstantLookupTable (0x820E90C0) and PS_ConstantLookupTable
    (0x820E9588) at load time (scenegraphDrawInitModel, 0x82272F90) and fills in the semantic.
  * a list of technique names ("default", "(unused)", "shadowmappingdepthpass", ...). The
    instance constructor (0x82278FF0) maps each of the 11 draw modes to a technique index by name.
  * ndVertexShader / ndPixelShader nodes, each pointing at an array of { shader object, gpu
    address } pairs, one pair per technique (null for "(unused)").

This script walks every CAFF archive (reusing tools/dump_shaders.py for the container format),
finds those structures by pattern, hashes every shader the way the PC port does
(src/gpu/guest_shaders.cpp, XXH3 over header + microcode with vertex fetch slots zeroed) and
writes one JSON record per model asset.

Usage:
  python tools/truenative/re/scan_materials.py [--assets game_files] [--out materials.json] [--jobs N]
Needs the xxhash package (pip install xxhash).
"""
import argparse
import json
import mmap
import os
import re
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import dump_shaders as caff  # noqa: E402

import xxhash  # noqa: E402

VS_NAMES = {"viewposition", "directionallightdir", "textureprojectionmtx", "normalisedtime", "viewmtx", "projmtx", "grassparams", "modeldiffusecolour", "modelbasismatrix", "outerfrustumprojmtx", "innerfrustumprojmtx", "invmodelbasismatrix", "pointlight1positionws", "pointlight2positionws", "pointlight3positionws", "pointlight4positionws", "tessellationparams"}
SHARED_NAMES = {"modeldiffusecolour", "pointlight1positionws", "pointlight2positionws", "pointlight3positionws", "pointlight4positionws"}
TECHNIQUES = {"default", "defaultwithshadowmapping", "defaultwithdualshadowmapping", "defaultwithtwopointlights", "defaultwithcubeshadowmappingandtwopointlights", "defaultwithspotlightshadowmapping", "defaultwithdualspotlightshadowmapping", "projection", "solid", "shadowmappingdepthpass", "furphysicsprepass", "(unused)"}

CONST_NAME = re.compile(rb"[a-z][a-z0-9_]{2,30}\0")
OBJECT_BEFORE_HEADER = {0: 0x28, 1: 0x368}


def runtime_hash(blob):
    """The 64 bit key the PC port uses for a shader container (header + microcode)."""
    flags, vsize, psize = struct.unpack_from(">3I", blob, 0)
    header, code = blob[:vsize], bytearray(blob[vsize:vsize + psize])
    if flags & 1:
        desc = struct.unpack_from(">I", header, 0x18)[0]
        phys = struct.unpack_from(">I", header, desc)[0]
        prefix, count = struct.unpack_from(">II", header, desc + 0x18)
        for i in range(count):
            slot = phys + (struct.unpack_from(">I", header, desc + 0x24 + (prefix + i) * 4)[0] & 0xFFF) * 12
            if slot + 12 <= psize:
                code[slot:slot + 12] = bytes(12)
    h = xxhash.xxh3_64()
    h.update(header)
    h.update(bytes(code))
    return "%016X" % h.intdigest()


def const_entry(data, o):
    if o + 44 > len(data):
        return None
    m = CONST_NAME.match(data, o)
    if not m or any(data[m.end():o + 32]):
        return None
    count, reg, sem = struct.unpack_from(">3I", data, o + 32)
    if not (1 <= count <= 16 and reg < 256 and sem == 0):
        return None
    return data[o:m.end() - 1].decode(), count, reg


def constant_tables(data):
    """Find the run of 44 byte constant entries and split it into the VS and PS tables."""
    best = []
    for m in re.finditer(rb"(?:" + b"|".join(re.escape(n.encode()) for n in sorted(VS_NAMES | {"solidcolour", "shadowmappingparams", "unitlightdiffuse"})) + rb")\0", data):
        o = m.start()
        if o % 4 or const_entry(data, o) is None:
            continue
        while o >= 44 and const_entry(data, o - 44):
            o -= 44
        run = []
        while (e := const_entry(data, o)) is not None:
            run.append(e)
            o += 44
        if len(run) > len(best):
            best = run
    split = 0
    while split < len(best) and best[split][0] in VS_NAMES:
        split += 1
    # A shared name at the end of the VS prefix is only VS if a register pattern does not say otherwise:
    # keep it simple and leave shared names with the VS prefix (marked as inferred in the docs).
    return best[:split], best[split:]


def techniques(data):
    """Technique names in order, from the offset table that points at them. The model's variant
    list ("default", "sick", ...) also starts with "default", so keep the longest list found."""
    best = []
    for m in re.finditer(rb"default\0", data):
        needle = struct.pack(">I", m.start())
        p = data.find(needle)
        while p != -1:
            if p % 4 == 0:
                names = []
                q = p
                while q + 4 <= len(data):
                    off = struct.unpack_from(">I", data, q)[0]
                    if off >= len(data):
                        break
                    s = data[off:data.find(b"\0", off)].decode("latin-1")
                    if s not in TECHNIQUES:
                        break
                    names.append(s)
                    q += 4
                if len(names) > len(best):
                    best = names
            p = data.find(needle, p + 1)
    return best


def shader_slots(data, gpu, technique_count):
    """Yield (kind, container offset, technique index or None, runtime hash) for each shader."""
    for m in caff.MAGIC_RE.finditer(data):
        c = m.start()
        if c & 3 or c + caff.HEADER.size > len(data):
            continue
        flags, vsize, psize, _, ctab, dtab, soff, f1c, f20 = caff.HEADER.unpack_from(data, c)
        if f1c or f20 or soff + 8 > vsize or c + vsize > len(data) or ctab > vsize or dtab > vsize:
            continue
        p_off, p_size = struct.unpack_from(">II", data, c + soff)
        if p_off + p_size > psize:
            continue
        kind = "vs" if flags & 1 else "ps"
        needle = struct.pack(">I", c - OBJECT_BEFORE_HEADER[flags & 1])
        p = data.find(needle)
        while p != -1:
            if p % 4 == 0 and p + 8 <= len(data):
                g = struct.unpack_from(">I", data, p + 4)[0]
                if g + psize <= len(gpu) and caff.cf_valid(gpu, g + p_off, p_size):
                    blob = bytes(data[c:c + vsize]) + bytes(gpu[g:g + psize])
                    yield kind, c, technique_index(data, p, technique_count, flags & 1), runtime_hash(blob)
                    break
            p = data.find(needle, p + 1)


def technique_index(data, pair_at, technique_count, vertex):
    """The pair sits in a node's array of one pair per technique. An ndVertexShader node holds
    { u32 count at +24, u32 array at +28 }, an ndPixelShader node { u16 count at +18, u32 array
    at +20 }, so look for that count followed by the array start, nearest start first."""
    for k in range(max(technique_count, 1)):
        start = pair_at - 8 * k
        if start < 0:
            break
        ref = struct.pack(">I", start)
        q = data.find(ref)
        while q != -1:
            if vertex and q % 4 == 0 and q >= 4 and k < struct.unpack_from(">I", data, q - 4)[0] <= 16:
                return k
            if not vertex and q % 4 == 0 and q >= 2 and k < struct.unpack_from(">H", data, q - 2)[0] <= 16:
                return k
            q = data.find(ref, q + 1)
    return None


def scan_job(job):
    path, offsets = job
    out = []
    with open(path, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as mm:
        for o in offsets:
            try:
                parsed = caff.read_caff(mm, o)
            except (zlib.error, struct.error, IndexError, ValueError):
                continue
            if not parsed:
                continue
            assets, gpu_block = parsed
            for tag, data, (g_start, g_size) in assets:
                if "model" not in tag:
                    continue
                vs, ps = constant_tables(data)
                techs = techniques(data)
                gpu = gpu_block()[g_start:g_start + g_size]
                shaders = list(shader_slots(data, gpu, len(techs)))
                if not shaders and not vs and not ps:
                    continue
                out.append({"file": os.path.relpath(path, ROOT).replace("\\", "/"), "caff": o, "tag": tag, "vs_constants": vs, "ps_constants": ps, "techniques": techs, "shaders": shaders})
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--assets", default=os.path.join(ROOT, "game_files"))
    ap.add_argument("--out", default="materials.json")
    ap.add_argument("--jobs", type=int, default=os.cpu_count())
    ap.add_argument("--limit", type=int, default=0, help="only scan the first N batches (testing)")
    args = ap.parse_args()

    import multiprocessing
    work = []
    for root, _, files in os.walk(args.assets):
        for name in sorted(files):
            path = os.path.join(root, name)
            if not (name.endswith(".pkg") or name == "debug_pack.bin"):
                continue
            with open(path, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as mm:
                offs = caff.caff_offsets(mm)
            for i in range(0, len(offs), 128):
                work.append((path, offs[i:i + 128]))
    if args.limit:
        work = work[:args.limit]
    print(f"{len(work)} batches", flush=True)
    records = []
    with multiprocessing.Pool(args.jobs) as pool:
        for n, recs in enumerate(pool.imap_unordered(scan_job, work), 1):
            records.extend(recs)
            if n % 200 == 0:
                print(f"{n}/{len(work)} batches, {len(records)} model records", flush=True)
    with open(args.out, "w") as f:
        json.dump(records, f)
    print(f"done: {len(records)} model records -> {args.out}")


if __name__ == "__main__":
    main()
