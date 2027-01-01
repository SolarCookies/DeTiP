import sys, kinds, score
INSERTS = {}   # kind -> [(at, bytes)] shift every field at or after `at` by bytes (applied in order)
def fitted(kind):
    f, size = kinds.tail(kinds.KINDS[kind]) if kinds.KINDS[kind] != 'statsCommon_s' else ([], 744)
    ins = list(INSERTS.get(kind, []))
    if any('avatarCommon' in n.split('.') for _, _, n in f) or kinds.KINDS[kind] == 'statsAvatarCommon_s':
        ins = [(824, 16)] + ins
    for at, by in ins:
        f = [(o + by if o >= at else o, t, n) for o, t, n in f]
        size += by
    return f, size
if __name__ == '__main__':
    exec(open('inserts.py').read()) if len(sys.argv) > 2 else None
    for kind in ([sys.argv[1]] if len(sys.argv) > 1 and sys.argv[1] != 'all' else kinds.KINDS):
        f, size = fitted(kind)
        bad = score.score(kind, f, show=len(sys.argv) > 1 and sys.argv[1] != 'all')
        print('%-24s size %5d actual %5d diff %4d bad fields %d' % (kind, size, kinds.SIZES[kind], kinds.SIZES[kind] - size, bad))
