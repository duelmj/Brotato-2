"""Measures recordings of the game's sound: how loud, how often it hits the limit, and any silent gaps."""
import sys, os, wave
import numpy as np
bad = 0
for path in sys.argv[1:]:
    name = os.path.basename(path)
    if not os.path.exists(path):
        print(f'{name}: MISSING'); bad += 1; continue
    w = wave.open(path)
    rate = w.getframerate()
    assert w.getsampwidth() == 2, "expected 16-bit sound"
    x = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, w.getnchannels()) / 32767.0
    m = np.abs(x).max(1)
    n = len(m) // rate
    rms = np.sqrt((x[:n * rate] ** 2).mean(1).reshape(n, rate).mean(1))
    db = 20 * np.log10(rms + 1e-9)
    clip = (m > 0.99).mean() * 100
    silent = int((db < -55).sum())
    print(f'{name}: {len(m)/rate:.0f} s, peak {m.max():.2f}, loudness median {np.median(db):.0f} dB, quietest {db.min():.0f}, loudest {db.max():.0f}, at the limit {clip:.3f}% of the time, silent seconds {silent}')
    print('   per second:', ' '.join(f'{v:.0f}' for v in db))
    if clip > 0.05 or silent > 3: bad += 1
print('SOUND PROBLEM' if bad else 'SOUND OK')
sys.exit(1 if bad else 0)
