"""pack.py <out.tape> <name=raw file=chunks> ...: cuts what ThrongHost wrote down with TG_TAPE to what tools/mac/timing.mm reads.
"TGTP", scenes. For each: name (16 bytes), chunks, steps in one. For each chunk: the settings (64 bytes), sizes (9 numbers), the singers (256 bytes each). Then the sum of all singers, chunk by chunk"""
import struct, sys
import numpy as np
LOAD, WHO, MOST = 256 + 44 * 256 + 256, 256, 44; out = bytearray(b'TGTP' + struct.pack('<I', len(sys.argv) - 2))
for arg in sys.argv[2:]:
    name, path, most = arg.split('='); raw = open(path, 'rb').read(); at = 0; went, back = [], []
    while at < len(raw):
        kind, n = raw[at:at + 1], LOAD if raw[at:at + 1] == b'I' else 4096; assert kind in b'IO' and at + 1 + n <= len(raw); (went if kind == b'I' else back).append(raw[at + 1:at + 1 + n]); at += 1 + n
    n = min(int(most), len(back)); steps = struct.unpack_from('<I', went[0])[0]; out += name.encode().ljust(16, b'\0') + struct.pack('<II', n, steps); crowd = []
    for w in went[:n]:
        sizes = struct.unpack_from('<9I', w, WHO + MOST * 256); out += w[:64] + w[WHO + MOST * 256:WHO + MOST * 256 + 36] + w[WHO:WHO + sizes[1] * 256]; crowd.append((sizes[3], sizes[6]))
    x = np.frombuffer(b''.join(b[:steps * 4] for b in back[:n]), np.float32); assert np.isfinite(x).all(); out += x.tobytes(); c = np.array(crowd)
    print(f'{name}: {n} chunks of {steps} steps ({len(went)} written down), {n * 256 / 48000:.1f} s; singers on vowels {c[:, 0].min()} to {c[:, 0].max()}, on words {c[:, 1].min()} to {c[:, 1].max()}; strongest {abs(x).max():.3g}')
open(sys.argv[1], 'wb').write(out); print(len(out), 'bytes')
