"""Beta PDB struct layouts made retail: assetId_s 8 bytes (aligned 8), tag names 4 byte tags, cue ids 4, xui scenes 4."""
import os, sys, struct, pdbtypes
# The beta build's PDB (docs/detip.md, Where the source files come from), by DETIP_BETA_PDB.
T = pdbtypes.Types(os.environ['DETIP_BETA_PDB'])
PATHTYPE = {}
ROOT = ''
SUB = {'assetId_s': ('aid', 8, 8), 'supportPinataTagDb_s': ('i32', 4, 4), 'audioCueId_s': ('cue', 4, 4), 'XuiSceneDb_s': ('xui', 4, 4)}
BASES = {'float': 'f32', 'int32': 'i32', 'uint32': 'u32', 'long': 'i32', 'ulong': 'u32', 'char': 'char', 'uchar': 'u8', 'int16': 'i16', 'uint16': 'u16', 'short': 'i16', 'ushort': 'u16', 'bool': 'u8', 'int8': 'i8', 'uint8': 'u8'}

def layout(ti, base, prefix, out):
    """Flatten the struct at type index ti (resolved) into (offset, type, name) at retail offsets; returns (size, align)."""
    ti = T.resolve(ti)
    info = T.udt(ti)
    if info['kind'] == 'enum':
        out.append((base, 'i32', prefix)); return 4, 4
    if info['name'] in SUB:
        k, s, a = SUB[info['name']]
        base = (base + a - 1) // a * a
        out.append((base, k, prefix)); return s, a
    at = 0; align = 1
    mems = [m for m in T.members(ti) if m[0] in ('member', 'base')]
    if info['kind'] == 'union':
        size = 0
        for k, nm, t, off in mems:
            s, a = field(t, base, prefix + nm, out); size = max(size, s); align = max(align, a)
        size = (size + align - 1) // align * align
        return size, align
    for k, nm, t, off in mems:
        # alignment of the member
        sub = []
        s, a = field(t, 0, '', [])
        at = (at + a - 1) // a * a
        field(t, base + at, prefix + nm, out)
        at += s; align = max(align, a)
    at = (at + align - 1) // align * align
    return at, align

def field(t, base, name, out):
    r = T.resolve(t)
    if r < 0x1000:
        n = T.name(r)
        if n.endswith('*'):
            out.append((base, 'ptr', name)); return 4, 4
        s = T.size(r)
        out.append((base, BASES.get(n, n), name)); return s, s
    kind, d = T.recs[r]
    if kind == 0x1002:
        out.append((base, 'ptr', name)); return 4, 4
    if kind == 0x1205:
        return field(struct.unpack_from('<I', d, 0)[0], base, name, out)
    if kind == 0x1503:
        elem = struct.unpack_from('<I', d, 0)[0]
        es = T.size(elem); total = pdbtypes.numeric(d, 8)[0]; n = total // es if es else 0
        er = T.resolve(elem)
        if er < 0x1000 and T.name(er) in ('char',):
            out.append((base, 'char[%d]' % n, name)); return n, 1
        s, a = field(elem, 0, '', [])
        for i in range(n):
            field(elem, base + i * s, '%s[%d]' % (name, i), out)
        return s * n, a
    info = T.udt(r)
    if info is None:
        return 0, 1
    if info['fwd']:
        out.append((base, 'UNDEFINED(%s)' % info['name'], name)); return 0, 1
    PATHTYPE[ROOT + ':' + name] = info['name']
    return layout(r, base, name + '.', out) if info['name'] not in SUB and info['kind'] != 'enum' else layout(r, base, name, out)

if __name__ == '__main__':
    out = []
    size, align = layout(T.by_name[sys.argv[1]], 0, '', out)
    flt = sys.argv[2] if len(sys.argv) > 2 else None
    for o, ty, nm in out:
        if flt is None or flt in nm:
            print('%5d %-10s %s' % (o, ty, nm))
    print('size', size)
