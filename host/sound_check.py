# SPDX-License-Identifier: MPL-2.0
"""Pitch (cents from the note), peak and start time of every preset (sound.c's recording). Needs numpy."""
import sys, numpy as np
FS = 44100; N = 173 * 256; NP = [12] + [8] * 7; x = np.fromfile(sys.argv[1], np.float32).reshape(sum(NP), 3, N)
NAMES = "DRUM ANALOG FM6 PHYS VOICE LOFI GRAIN PHASE".split(); bad = 0
for e in range(8):
    for p in range(NP[e]):
        row = []
        for n in range(3):
            y = x[sum(NP[:e]) + p, n]; pk = np.abs(y).max(); on = int(np.argmax(np.abs(y) > 0.002)); f0 = 440 * 2 ** ((48 + n * 12 - 69) / 12)
            seg = y[6000:6000 + 16384] * np.hanning(16384); S = np.abs(np.fft.rfft(seg, 1 << 18)); fr = np.fft.rfftfreq(1 << 18, 1 / FS)
            w = (fr > f0 * 0.94) & (fr < f0 * 1.06); c = 1200 * np.log2(fr[w][np.argmax(S[w])] / f0) if S.max() > 0 else 0
            tuned = e != 0 and (e, p) not in ((5, 2), (5, 3), (5, 6), (6, 1), (6, 3), (6, 4), (6, 6), (6, 7), (2, 2), (2, 7))   # (sweeps, chords and noise; brass and gong: the modulator hides the fundamental)
            row.append(f"{c:+5.1f}c" if tuned else "   -  "); row.append(f"{20 * np.log10(pk + 1e-9):5.1f}dB")
            if not np.isfinite(y).all() or pk > 0.99 or pk < 0.04 or on < 900 or on > 2600 or (tuned and abs(c) > 25): bad += 1; row.append(f"<-- on {on}")
        print(f"{NAMES[e]:7}{p:<2}", *row)
print("sound_check:", "ok" if not bad else f"{bad} to look at"); sys.exit(bad > 0)
