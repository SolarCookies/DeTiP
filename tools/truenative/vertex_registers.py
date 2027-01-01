"""retip-truenative: the vertex input registers of TiP's vertex shaders (data/materials/vertex_registers.bin).

    python tools/truenative/vertex_registers.py [--dump shader_dump] [--out data/materials/vertex_registers.bin]

The native model walker pairs each vertex element of a shader's description with the created fetch that writes its
register (native/scene/vertex_layout.cpp), which needs the register each input is read from in the original microcode.
The game's bind patches the fetch instructions in place, so the running shader no longer has them; the dumped
containers (tools/dump_shaders.py, every .bin under the dump, its runtime folder included) do. For every vertex shader this reads each element's fetch instruction (the
element's low 12 bits are its address in instructions of three words) and keeps its destination register and its
control point: the source swizzle when the fetch reads the control point index (r1, tessellated shaders), else 0.
Shaders are keyed by the hash gpu/guest_shaders.cpp computes at run time (scan_materials.runtime_hash). Needs the
xxhash package.

Format (little endian):
    char[4]  "RVRG"
    u32      version (1)
    u32      entry count
    entries, sorted by hash:
        u64  the shader's hash
        u8   element count n
        u8   control point count m (0, or n for a shader that reads other control points)
        u8   registers[n] (255 where the address holds no vertex fetch)
        u8   control points[m]
Only shaders with elements are written.
"""
import argparse
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, os.path.join(HERE, "re"))
from scan_materials import runtime_hash  # noqa: E402

VERSION = 1
FETCH_OPCODE_VERTEX = 0


def element_registers(blob):
    """(registers, control points) of a vertex shader container's elements, or None for a pixel shader."""
    flags, vsize, psize = struct.unpack_from(">3I", blob, 0)
    if not flags & 1:
        return None
    header, code = blob[:vsize], blob[vsize:vsize + psize]
    desc = struct.unpack_from(">I", header, 0x18)[0]
    phys = struct.unpack_from(">I", header, desc)[0]
    prefix, count = struct.unpack_from(">II", header, desc + 0x18)
    registers, points = [], []
    for i in range(count):
        address = struct.unpack_from(">I", header, desc + 0x24 + (prefix + i) * 4)[0] & 0xFFF
        at = phys + address * 12
        word = struct.unpack_from(">I", code, at)[0] if at + 12 <= len(code) else None
        if word is None or word & 0x1F != FETCH_OPCODE_VERTEX:
            registers.append(0xFF)
            points.append(0)
            continue
        registers.append((word >> 12) & 0x3F)
        points.append((word >> 30) & 3 if (word >> 5) & 0x3F == 1 else 0)
    return registers, points if any(points) else []


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dump", default=os.path.join(ROOT, "shader_dump"))
    ap.add_argument("--out", default=os.path.join(ROOT, "data", "materials", "vertex_registers.bin"))
    a = ap.parse_args()
    # Every container of the dump: the game's (xex, assets) and those saved from the running game (runtime).
    entries = {}
    for folder, _, names in os.walk(a.dump):
        for name in names:
            if not name.endswith(".bin"):
                continue
            with open(os.path.join(folder, name), "rb") as shader:
                blob = shader.read()
            found = element_registers(blob)
            if found and found[0]:
                entries[int(runtime_hash(blob), 16)] = found
    out = bytearray(b"RVRG" + struct.pack("<II", VERSION, len(entries)))
    for hash_, (registers, points) in sorted(entries.items()):
        out += struct.pack("<QBB", hash_, len(registers), len(points)) + bytes(registers) + bytes(points)
    with open(a.out, "wb") as f:
        f.write(out)
    print(f"vertex_registers: {len(entries)} vertex shaders, {len(out)} bytes")


if __name__ == "__main__":
    main()
