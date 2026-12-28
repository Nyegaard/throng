"""How wide is the narrowest place on the way out, for every mouth between two vowels? In mm from the walls: below about 1 the voice chokes.
    python between.py <file.throat> [lean ...]      lean: how much a mouth in between leans towards the wider of the two"""
import sys, struct, itertools, numpy as np
from scipy.ndimage import label
b = open(sys.argv[1], 'rb').read(); nx, ny, nz, k = struct.unpack_from('<4i', b); lo = np.array(struct.unpack_from('<3f', b, 16)); n = nx * ny * nz; at = 32; F = {}
for _ in range(k): v = chr(b[at]); G = np.array(struct.unpack_from('<3f', b, at + 1)); L = np.array(struct.unpack_from('<3f', b, at + 13)); F[v] = (np.frombuffer(b, 'f4', n, at + 25).reshape(nz, ny, nx), G, L); at += 25 + 8 * n
def widest(s, G, L):                                                       # the largest ball that fits all the way through, by halving
    near = lambda p: tuple(slice(max(0, int(c) - 5), int(c) + 6) for c in (p - lo)[::-1]); a, c = 0.0, 6.0
    for _ in range(7):
        m = (a + c) / 2; q, _n = label(s > m); x, y = set(np.unique(q[near(G)])) - {0}, set(np.unique(q[near(L)])) - {0}
        if x & y: a = m
        else: c = m
    return a
for lean in [float(x) for x in sys.argv[2:]] or [0.0]:
    row = []
    for p, q in itertools.combinations(F, 2):
        w = []
        for m in (0, .25, .5, .75, 1): A, B = F[p], F[q]; w.append(widest((1 - m) * A[0] + m * B[0] + 4 * m * (1 - m) * lean * abs(A[0] - B[0]), *[(1 - m) * A[i] + m * B[i] for i in (1, 2)]))
        row.append(f'{p}{q} ' + '/'.join('%.1f' % x for x in w))
    print(sys.argv[1].split('/')[-1], 'lean', lean, '|', '  '.join(row))
