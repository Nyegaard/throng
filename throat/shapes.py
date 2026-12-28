"""Scanned mouths and throats (Dresden Vocal Tract Dataset, Birkholz and others 2020, CC0) -> shapes that can be blended.

    python shapes.py <folder with the .npz meshes from mesh.py> <out folder> [man|woman] [check] [consonants | all]

Each vowel was scanned separately, so the head lies a little differently each time. The roof of the mouth and the back wall of the
throat don't move when someone speaks: they are laid on top of each other first. Then every shape becomes a distance field: how far
is this spot inside the air (+) or outside it (-)? Mixing two of those gives a mouth halfway between."""
import sys, struct, numpy as np
from scipy.spatial import cKDTree
from scipy.spatial.transform import Rotation as R
from scipy.ndimage import gaussian_filter, label
src, out = sys.argv[1], sys.argv[2]
# nine vowels each, as on a vowel chart: i y u / e 2 o / E a O (y: ü, 2: ö, E: ä, O: the open o in "offen")
VOWELS = {'a': '01-bahn-tense-a', 'e': '02-beet-tense-e', 'i': '03-tiere-tense-i', 'o': '04-boote-tense-o', 'u': '05-bude-tense-u', 'E': '06-laehmung-tense-ae', '2': '07-hoehle-tense-oe', 'y': '08-guete-tense-y', 'O': '18-offen-lax-o'}
# held consonants of the same two people, with the argument `consonants`: l, s, f and S (sh)
if 'consonants' in sys.argv or 'all' in sys.argv: VOWELS |= {'l': '09-los-l', 's': '11-bass-s', 'S': '12-schoen-sh', 'f': '10-fahrt-f'}
# and the rest of what they held, with `all`: the short vowels, ch as in ich and as in ach
if 'all' in sys.argv: VOWELS |= {'A': '15-bass-lax-a', '3': '16-bett-lax-ae', 'I': '17-mit-lax-i', 'U': '19-butter-lax-u', 'Y': '20-muetter-lax-y', '9': '21-goetter-lax-oe', '@': '22-ehe-schwa', 'C': '13-ich-c', 'x': '14-ach-x'}
people = {who: [(v, f'{s}-{n}') for v, n in VOWELS.items()] for who, s in (('man', 's1'), ('woman', 's2'))}
STEP = 1.0

def load(name):
    d = np.load(f'{src}/{name}.npz'); t, g = d['tri'], d['label']; n = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]) / 2; a = np.linalg.norm(n, axis=1); ok = a > 1e-9; t, g, n, a = t[ok], g[ok], n[ok], a[ok]; n = n / a[:, None]; c = t.mean(1)
    if (np.einsum('ij,ij->i', c - c.mean(0), n) * a).sum() > 0: n = -n                      # normals point into the air
    G = (c * a[:, None])[g == 1].sum(0) / a[g == 1].sum(); L = (c * a[:, None])[g == 3].sum(0) / a[g == 3].sum(); d1 = L - G; turn = R.from_euler('x', np.degrees(np.arctan2(d1[1], d1[2])) - 45, degrees=True)
    return turn.apply(t.reshape(-1, 3) - G).reshape(-1, 3, 3), g, turn.apply(n), a

def fixed(t, g, n, a):                                                                     # the roof of the mouth, and the back wall
    c = t.mean(1); roof = (n[:, 2] < -0.75) & (c[:, 1] > 25) & (c[:, 1] < c[:, 1].max() - 12) & (g == 2); back = (n[:, 1] > 0.85) & (c[:, 2] > 15) & (c[:, 1] < 15) & (g == 2)
    return c[roof], c[back]

def inside(t, lo, shape):                                                                  # count the walls below every spot
    cuts = [[] for _ in range(shape[0] * shape[1])]; xy = (t[:, :, :2] - lo[:2]) / STEP - 0.5; z = (t[:, :, 2] - lo[2]) / STEP - 0.5
    for q, w in zip(xy + 1.234e-5, z):
        x0, y0 = np.ceil(q.min(0)).astype(int); x1, y1 = np.floor(q.max(0)).astype(int); 
        if x1 < x0 or y1 < y0: continue
        (ax, ay), (bx, by), (cx, cy) = q; d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(d) < 1e-14: continue
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1):
                u = ((by - cy) * (x - cx) + (cx - bx) * (y - cy)) / d; v = ((cy - ay) * (x - cx) + (ax - cx) * (y - cy)) / d
                if u >= 0 and v >= 0 and u + v <= 1: cuts[x * shape[1] + y].append(u * w[0] + v * w[1] + (1 - u - v) * w[2])
    r = np.zeros(shape, bool); k = np.arange(shape[2])
    for i, q in enumerate(cuts):
        if q: r[i // shape[1], i % shape[1]] = (np.searchsorted(np.sort(q), k) & 1).astype(bool)
    return r

def reach(sd, G, L):                                                                       # how wide the way out is, at its narrowest: area over distance from the folds
    import heapq
    air = sd > 0; x = np.argwhere(air); d = np.full(sd.shape, 1e9); s = tuple(x[np.argmin(((x - G) ** 2).sum(1))]); d[s] = 0; q = [(0.0, s)]; steps = [(i, j, k, (i * i + j * j + k * k) ** .5) for i in (-1, 0, 1) for j in (-1, 0, 1) for k in (-1, 0, 1) if i or j or k]
    while q:
        e, p = heapq.heappop(q)
        if e > d[p]: continue
        for i, j, k, w in steps:
            o = (p[0] + i, p[1] + j, p[2] + k)
            if min(o) >= 0 and o[0] < sd.shape[0] and o[1] < sd.shape[1] and o[2] < sd.shape[2] and air[o] and e + w < d[o]: d[o] = e + w; heapq.heappush(q, (e + w, o))
    end = d[tuple(x[np.argmin(((x - L) ** 2).sum(1))])]; far = d[d < 1e8]; h = np.histogram(far, bins=np.arange(0, max(end, 10) + 4, 4))[0] * STEP ** 3 / 4 / 1.05
    return h, end

if __name__ == '__main__':
    for who, vowels in people.items():
        if len(sys.argv) > 3 and sys.argv[3] != who: continue
        meshes = {v: load(n) for v, n in vowels}; home = meshes['i']; hr, hb = fixed(*home); tr, tb = cKDTree(hr), cKDTree(hb); moved = {}
        for v, (t, g, n, a) in meshes.items():
            r, b = fixed(t, g, n, a); turn, shift = R.identity(), np.zeros(3)
            if v != 'i':
                for it in range(60):
                    P = []; Q = []
                    for pts, tree, at in ((r, tr, hr), (b, tb, hb)):
                        p = turn.apply(pts) + shift; d, i = tree.query(p); keep = d <= np.quantile(d, 0.6); P.append(pts[keep]); Q.append(at[i[keep]])
                    P, Q = np.concatenate(P), np.concatenate(Q); pm, qm = P.mean(0), Q.mean(0); turn, _ = R.align_vectors(Q - qm, P - pm); shift = qm - turn.apply(pm)
                p = np.concatenate([turn.apply(r) + shift, turn.apply(b) + shift]); err = np.concatenate([tr.query(p[:len(r)])[0], tb.query(p[len(r):])[0]]); print(who, v, 'turned', turn.as_euler('xyz', True).round(1), 'moved', shift.round(1), 'off by %.1f mm (half of it), %.1f (nine tenths)' % (np.median(err), np.quantile(err, .9)))
            moved[v] = (turn.apply(t.reshape(-1, 3)).reshape(-1, 3, 3) + shift, g, turn.apply(n), a)
        lo = np.floor(np.min([m[0].reshape(-1, 3).min(0) for m in moved.values()], axis=0)) - 6; hi = np.ceil(np.max([m[0].reshape(-1, 3).max(0) for m in moved.values()], axis=0)) + 6; shape = tuple(((hi - lo) / STEP).astype(int))
        X = np.stack(np.meshgrid(*[lo[k] + (np.arange(shape[k]) + 0.5) * STEP for k in range(3)], indexing='ij'), -1).reshape(-1, 3); fields = {}
        for v, (t, g, n, a) in moved.items():
            c = t.mean(1); tree = cKDTree(c); d, i = tree.query(X, workers=4); ins = inside(t, lo, shape); flat = np.einsum('ij,ij->i', X - c[i], n[i]); sd = np.where(d < 1.5, np.sign(flat) * np.minimum(abs(flat), d), np.where(ins.reshape(-1), d, -d)); sd = np.where((d < 1.5) & ((sd > 0) != ins.reshape(-1)) & (abs(sd) > 0.3), -sd, sd).reshape(shape)
            lipd = cKDTree(c[g == 3]).query(X, workers=4)[0]; walld = cKDTree(c[g == 2]).query(X, workers=4)[0]; lips = np.clip(0.5 + (walld - lipd) / 2, 0, 1).reshape(shape)          # 1 where the nearest skin is the opening between the lips
            A = a * 1.0; G = (c * A[:, None])[g == 1].sum(0) / A[g == 1].sum(); L = (c * A[:, None])[g == 3].sum(0) / A[g == 3].sum(); fields[v] = (sd.astype('f4'), lips.astype('f4'), G, L)
            print(who, v, 'air %.1f cm3 (mesh %.1f)' % ((np.clip(0.5 + sd / STEP, 0, 1)).sum() * STEP ** 3 / 1000, abs(np.einsum('ij,ij->i', t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() / 6000)), 'folds', G.round(1), 'lips', L.round(1))
        with open(f'{out}/{who}.throat', 'wb') as f:
            f.write(struct.pack('<4i4f', *shape, len(vowels), *lo, STEP))
            for v, _ in vowels: sd, lips, G, L = fields[v]; f.write(v.encode()); f.write(struct.pack('<6f', *G, *L)); f.write(sd.transpose(2, 1, 0).tobytes()); f.write(lips.transpose(2, 1, 0).tobytes())
        for p, q in () if 'check' not in sys.argv else (('a', 'e'), ('e', 'i'), ('a', 'i'), ('i', 'u'), ('i', 'o'), ('o', 'u'), ('u', 'a')):
            row = []
            for m in (0, .25, .5, .75, 1):
                s = (1 - m) * fields[p][0] + m * fields[q][0]; G, L = [((1 - m) * fields[p][k] + m * fields[q][k] - lo) / STEP - 0.5 for k in (2, 3)]; h, end = reach(s, G, L); row.append('%3.0f mm2 at %3.0f' % (h[2:int(end / 4) - 1].min() if end < 1e8 else 0, 4 * (2 + h[2:int(end / 4) - 1].argmin()) if end < 1e8 else 0) + ' (%3.0f long)' % min(end, 999))
            print(who, p + '->' + q, 'narrowest:', ' | '.join(row))
