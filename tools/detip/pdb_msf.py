"""A small reader for MSF 7 PDB files: just enough to list the modules (object files) of the beta build and which code
each one contributed.

llvm-pdbutil rejects the beta's PinataParadiseR.pdb ("Too many directory blocks"): its block map (the list of the
stream directory's blocks) spans two blocks, which the format allows but llvm does not read. This reader does.

  streams = read_streams(path)
  modules, contributions = code_contributions(streams, image_base=0x82000000)
    modules         [(object file, library or source path), ...] in DBI order
    contributions   [(virtual address, size, module index), ...] for every code contribution (one per function
                    under /Gy), sorted by address
"""
import struct

MAGIC = b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\0\0\0"
IMAGE_SCN_CNT_CODE = 0x20
SECTION_HEADERS_DEBUG_STREAM = 5


def read_streams(path):
    data = open(path, "rb").read()
    if data[:len(MAGIC)] != MAGIC:
        raise ValueError("%s is not an MSF 7 PDB" % path)
    block_size, _free_map, _num_blocks, dir_bytes, _unknown, block_map_addr = struct.unpack_from("<6I", data, 32)

    def block(i):
        return data[i * block_size:(i + 1) * block_size]

    dir_blocks = (dir_bytes + block_size - 1) // block_size
    map_blocks = (dir_blocks * 4 + block_size - 1) // block_size
    block_map = b"".join(block(block_map_addr + i) for i in range(map_blocks))
    directory = b"".join(block(b) for b in struct.unpack_from("<%dI" % dir_blocks, block_map, 0))[:dir_bytes]

    count = struct.unpack_from("<I", directory, 0)[0]
    sizes = struct.unpack_from("<%dI" % count, directory, 4)
    pos = 4 + 4 * count
    streams = []
    for size in sizes:
        if size == 0xFFFFFFFF:
            streams.append(b"")
            continue
        n = (size + block_size - 1) // block_size
        blocks = struct.unpack_from("<%dI" % n, directory, pos)
        pos += 4 * n
        streams.append(b"".join(block(b) for b in blocks)[:size])
    return streams


def _cstring(buf, pos):
    end = buf.index(b"\0", pos)
    return buf[pos:end].decode("latin-1"), end + 1


def code_contributions(streams, image_base):
    dbi = streams[3]
    header = struct.unpack_from("<iIIHHHHHHiiiiiIiiHHI", dbi, 0)
    modi_size, secc_size, secmap_size, file_size, tsmap_size, _mfc, dbg_size, ec_size = header[9:17]
    pos = 64
    modi = dbi[pos:pos + modi_size]
    pos += modi_size
    secc = dbi[pos:pos + secc_size]
    pos += secc_size + secmap_size + file_size + tsmap_size + ec_size
    dbg = dbi[pos:pos + dbg_size]

    modules = []
    p = 0
    while p < len(modi):
        p += 64  # the fixed part of the module record
        name, p = _cstring(modi, p)
        obj, p = _cstring(modi, p)
        modules.append((name, obj))
        p = (p + 3) & ~3

    debug_streams = struct.unpack_from("<%dH" % (len(dbg) // 2), dbg, 0)
    headers = streams[debug_streams[SECTION_HEADERS_DEBUG_STREAM]]
    section_va = [struct.unpack_from("<I", headers, q + 12)[0] for q in range(0, len(headers) - 39, 40)]

    version = struct.unpack_from("<I", secc, 0)[0]
    entry = 28 if version == 0xF12EBA2D else 32  # V60 entries, or V2 entries with an extra COFF section index
    contributions = []
    for q in range(4, len(secc) - entry + 1, entry):
        section, _pad, offset, size, characteristics, module = struct.unpack_from("<HHiiIH", secc, q)
        if characteristics & IMAGE_SCN_CNT_CODE and 0 < section <= len(section_va):
            contributions.append((image_base + section_va[section - 1] + offset, size, module))
    contributions.sort()
    return modules, contributions
