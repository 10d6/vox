#!/usr/bin/env python3
"""Where each phoneme's vowel sits on Vox's map, for the speaker whose transitions Vox uses.

    g++ -O2 -std=c++20 tools/vowel_grid.cpp -o /tmp/grid && /tmp/grid > grid.txt
    python3 tools/measure_vowels.py aligned.pkl grid.txt

Medians of F1-F3 at the steadiest part of her stressed vowels (Praat's Burg tracker, via parselmouth),
then the map point whose tract (14.6 cm) comes closest. Prints the table for src/dsp/phonemes.h.
"""
import collections, pickle, re, sys
import numpy as np, parselmouth

DIPH = {"AW", "AY", "EY", "OW", "OY"}
data = pickle.load(open(sys.argv[1], "rb")); G = np.loadtxt(sys.argv[2])  # back close F1 F2 F3
F = collections.defaultdict(list)
for u in data:
    x = u["x"].astype(float) / 32767; fm = None
    for (k, q), ((a, z), lp) in u["seg"].items():
        p = u["phones"][k][q]
        if not p[-1].isdigit(): continue
        n = "AX" if p == "AH0" else p[:-1]
        if (p[-1] != "1" and n != "AX") or lp < -0.7 or (z - a) < (6 if n == "AX" else 9): continue
        near = [u["phones"][k][j] for j in (q - 1, q + 1) if 0 <= j < len(u["phones"][k])]
        if any(c in ("R", "L", "W", "Y", "N", "M", "NG") for c in near): continue  # they colour the vowel
        if fm is None: fm = parselmouth.Sound(x, u["sr"]).to_formant_burg(0.005, 5, 5500, 0.025, 50)
        for part, (lo, hi) in ({"": (0.2, 0.35), "2": (0.75, 0.9)} if n in DIPH else {"": (0.4, 0.6)}).items():
            v = [[fm.get_value_at_time(i, t) for i in (1, 2, 3)] for t in np.linspace((a + lo * (z - a)) / 100, (a + hi * (z - a)) / 100, 4)]
            v = np.nanmedian(v, 0)
            if np.isfinite(v).all(): F[n + part].append(v)
M = {n: np.median(v, 0) for n, v in F.items()}
# her tract against the map's 14.6 cm: the third resonance of the vowels it moves least in
at = lambda b, c: G[np.argmin((G[:, 0] - b) ** 2 + (G[:, 1] - c) ** 2), 2:5]
k = float(np.median([at(*q)[2] / M[n][2] for n, q in {"AH": (0.72, 0.25), "AA": (0.61, 0), "EH": (0.27, 0.32), "IH": (0.14, 0.72), "UH": (0.78, 0.6)}.items()]))
print(f"her tract: {14.6 * k:.1f} cm (her formants x {k:.3f} below)")
w = np.array([1.0, 1.0, 0.5])
for n in sorted(M):
    m = M[n] * k; e = (np.log(G[:, 2:5]) - np.log(m)) * w; i = int(np.argmin((e ** 2).sum(1)))
    print(f"{n:4} n={len(F[n]):4}  F {m.round()}  ->  {G[i,0]:.2f} {G[i,1]:.2f}  tract {G[i,2:5].round()}  err % {(100 * (G[i,2:5] / m - 1)).round()}")
