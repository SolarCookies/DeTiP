import sys, io, contextlib, fit, score
exec(open('inserts.py').read(), fit.__dict__)
def segment(kind, start_name, at, end_name=None):
    f, size = fit.fitted(kind)
    i = next(i for i, x in enumerate(f) if x[2].startswith(start_name))
    j = next((k for k, x in enumerate(f) if end_name and x[2].startswith(end_name)), len(f))
    shift = at - f[i][0]
    return [(o + shift, t, n) for o, t, n in f[i:j]], size + shift
if __name__ == '__main__':
    kind, start, at = sys.argv[1], sys.argv[2], int(sys.argv[3])
    seg, size = segment(kind, start, at)
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf): score.score(kind, seg)
    lines = buf.getvalue().split('\n')
    bad = [i for i, l in enumerate(lines) if 'BAD' in l]
    print('size', size, 'bad', len(bad))
    if bad:
        for l in lines[max(0, bad[0] - 8):bad[0] + 4]: print(l[:130])
