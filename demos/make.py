"""make.py: plays the scores in this folder with ThrongHost and puts them on the page in docs, as MP3 and equally loud. Needs numpy, soundfile and scipy"""
import os, subprocess, sys
import numpy as np, soundfile as sf
from scipy.signal import lfilter, resample_poly
here = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/'); root = here + '/..'; host = root + '/build/ThrongHost_artefacts/Release/ThrongHost.exe'
LIST = [('sanctus', 'Sanctus', 'Sixteen singers, a new syllable for every chord.'),
        ('dona-nobis-pacem', 'Dona nobis pacem', 'With the ch of Rome. An s or a ts would do as well.'),
        ('miserere', 'Miserere nobis', 'Two singers for every key, and they roll their r.'),
        ('choir', 'The choir', 'Vowels only: ah, oh, oo, eh.'),
        ('one-man', 'One man', 'Him alone, in a small room.'),
        ('one-woman', 'One woman', 'Her alone, sliding from note to note.'),
        ('monks', 'Monks', 'Men only, low and unhurried, in a stone church.'),
        ('forty-four', 'Forty-four', 'Everybody at once: eleven singers on each of four keys.'),
        ('overtones', 'Overtones', 'One low note, and a tongue that goes round and picks out its harmonics.'),
        ('giants', 'Giants', 'Heads two and a half times too big.')]

def loud(x, sr):
    """LUFS after ITU-R BS.1770, with both gates"""
    b1, a1 = [1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585]; b2, a2 = [1, -2, 1], [1, -1.99004745483398, 0.99007225036621]
    y = lfilter(b2, a2, lfilter(b1, a1, x, axis=0), axis=0); n = int(.4 * sr); e = np.array([(y[i:i + n] ** 2).mean(0).sum() for i in range(0, len(y) - n, n // 4)]); of = lambda v: -.691 + 10 * np.log10(v.mean() + 1e-15); e = e[-.691 + 10 * np.log10(e + 1e-15) > -70]; return of(e[-.691 + 10 * np.log10(e + 1e-15) > of(e) - 10])

os.makedirs(root + '/out/demos', exist_ok=True); os.makedirs(root + '/docs/samples', exist_ok=True); items = []
for name, title, words in LIST:
    wav = f'{root}/out/demos/{name}.wav'
    if 'page' not in sys.argv: subprocess.run([host, 'score', f'out/demos/{name}.wav', f'demos/{name}.txt'], cwd=root, check=True)
    x, sr = sf.read(wav); assert sr == 48000; end = np.flatnonzero(np.abs(x).max(1) > 1e-3)[-1]; x = x[:min(len(x), end + sr // 2)]; fade = min(len(x), sr); x[-fade:] *= np.linspace(1, 0, fade)[:, None] ** 2
    was = loud(x, sr); peak = np.abs(resample_poly(x, 4, 1, axis=0)).max(); gain = min(10 ** ((-17 - was) / 20), .84 / peak); x *= gain
    sf.write(f'{root}/docs/samples/{name}.mp3', x, sr, format='MP3', subtype='MPEG_LAYER_III', bitrate_mode='CONSTANT', compression_level=.4)
    print(f'{name:18} {len(x) / sr:5.1f} s  {was:6.1f} LUFS, {20 * np.log10(gain):+.1f} dB  peak {peak * gain:.2f}  {os.path.getsize(f"{root}/docs/samples/{name}.mp3") // 1024} KB')
    items.append(f'<li><div><h3>{title}</h3><p>{words}</p></div><audio controls preload="none" src="samples/{name}.mp3" aria-label="{title}"></audio></li>')
p = root + '/docs/index.html'; s = open(p, encoding='utf-8').read(); a, rest = s.split('<ul>\n', 1); b = rest.split('</ul>', 1)[1]; open(p, 'w', encoding='utf-8', newline='\n').write(a + '<ul>\n' + '\n'.join(items) + '\n</ul>' + b)
