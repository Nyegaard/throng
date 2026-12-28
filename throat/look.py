"""What a WAV holds: pitch, resonances, how much noise, and jumps that would click. Pictures with `pic`."""
import sys, numpy as np, soundfile as sf, parselmouth as pm
from parselmouth.praat import call
for f in [a for a in sys.argv[1:] if a.endswith('.wav')]:
    x, sr = sf.read(f); x = x.mean(1); s = pm.Sound(x, sr); w = 'woman' in f; p = s.to_pitch_ac(0.01, 60, very_accurate=True, pitch_ceiling=600); hz = p.selected_array['frequency']; hz = hz[hz > 0]
    fm = s.to_formant_burg(0.01, 5, 5500 if w else 5000, 0.04); T = np.arange(0.4, s.duration - 0.3, 0.4 if s.duration > 3 else 0.5); H = call(s, 'To Harmonicity (cc)', 0.01, 60, 0.1, 1.0); hn = H.values[H.values > -100]
    sp = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2; q = np.fft.rfftfreq(len(x), 1 / sr); band = lambda a, b: 10 * np.log10(sp[(q >= a) & (q < b)].sum() / sp.sum() + 1e-12)
    hp = np.diff(x, 3); k = 480; e = np.array([np.abs(hp[i:i + k]).max() for i in range(0, len(hp) - k, k)]); m = np.array([np.median(e[max(0, i - 15):i + 16]) for i in range(len(e))]); jump = (e / (m + 1e-5)).max(); at = (e / (m + 1e-5)).argmax() / 100
    print(f.split('/')[-1][:-4].ljust(26), 'pitch %.1f' % np.median(hz) if len(hz) else 'no pitch', '| clean %.0f dB' % np.median(hn) if len(hn) else '', '| bands to 1k 2k 4k 6k 10k 20k:', ' '.join('%.0f' % band(a, b) for a, b in ((0, 1000), (1000, 2000), (2000, 4000), (4000, 6000), (6000, 10000), (10000, 20000))), '| sharpest moment x%.1f at %.2f s' % (jump, at))
    print('   ', ' '.join('/'.join('%.0f' % fm.get_value_at_time(n, t) if np.isfinite(fm.get_value_at_time(n, t)) else '-' for n in (1, 2, 3)) for t in T))
    if 'pic' in sys.argv:
        import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
        fig, ax = plt.subplots(2, 1, figsize=(14, 8), height_ratios=[1, 4]); ax[0].plot(np.arange(len(x)) / sr, x, lw=.3); ax[0].set_xlim(0, s.duration); ax[1].specgram(x, 2048, sr, noverlap=1792, vmin=-130, vmax=-35, cmap='magma'); ax[1].set_ylim(0, 9000); fig.tight_layout(); fig.savefig(f[:-4] + '.png', dpi=70); plt.close(fig)
