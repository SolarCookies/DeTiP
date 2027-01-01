import pickle, re, struct, sys, kinds
out, by_aid = pickle.load(open('stats.pkl', 'rb'))
def assets(kind):
    return [d for n, (i, d, t) in out.items() if re.sub(r'_[0-9]+$', '', n.replace('aid_statspinata_pinata_', '')) == kind]
def ok(ty, b):
    if ty == 'aid':
        q = struct.unpack('>Q', b[:8])[0]
        if q and q not in by_aid and all(32 <= c < 127 for c in b[:4]): return False
        return q == 0 or q in by_aid or (q >> 57) in range(1, 128)
    if ty.startswith('char'):
        z = b.find(b'\0'); z = len(b) if z < 0 else z
        return all(32 <= c < 127 for c in b[:z]) and not any(b[z:])
    w = struct.unpack('>I', b[:4])[0] if len(b) >= 4 else None
    if ty == 'f32':
        e = (w >> 23) & 0xFF; return w == 0 or w == 0x80000000 or 100 <= e <= 160
    if ty in ('u32', 'cue', 'xui', 'ptr'):
        return True
    if ty == 'i32':
        return w < 0x100000 or w >= 0xFFF00000
    return True
def width(ty):
    if ty.startswith('char['): return int(ty[5:-1])
    return {'aid': 8, 'u8': 1, 'i8': 1, 'u16': 2, 'i16': 2}.get(ty, 4)
def score(kind, fields, show=True):
    data = assets(kind); bad = 0
    for o, ty, nm in fields:
        w = width(ty)
        fails = sum(1 for d in data if o + w <= len(d) and not ok(ty, d[o:o + w]))
        nz = sum(1 for d in data if o + w <= len(d) and any(d[o:o + w]))
        if show: print('%5d %-10s %-60s nonzero=%d%s' % (o, ty, nm, nz, '  BAD %d' % fails if fails else ''))
        bad += fails > 0
    return bad
if __name__ == '__main__':
    kind = sys.argv[1]
    f, size = kinds.tail(kinds.KINDS[kind])
    score(kind, f)
    print('predicted', size, 'actual', len(assets(kind)[0]))
