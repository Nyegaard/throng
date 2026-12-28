"""Ticks: moments a millisecond long that are much sharper than everything around them. For low voices alone, a glottal closing every 5-12 ms is normal: compare with the held parts."""
import sys, numpy as np, soundfile as sf
for f in sys.argv[1:]:
    x, sr = sf.read(f); d = np.diff(x.mean(1), 3); k = sr // 1000; e = np.abs(d[:len(d) // k * k].reshape(-1, k)).max(1); p = np.array([np.percentile(e[max(0, i - 150):i + 150], 50) for i in range(len(e))]); r = e / (p + 1e-5); o = np.argsort(r)[::-1][:5]; print(f.split('/')[-1].ljust(28), ' '.join('x%.1f at %.3f s' % (r[i], i / 1000) for i in o))
