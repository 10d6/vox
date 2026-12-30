#!/usr/bin/env python3
"""How often, how deep and how long singers scoop into notes and fall off them (docs/techniques.md).

    python3 tools/measure_scoops.py vocadito      # the folder that holds Annotations/

vocadito (Bittner et al. 2021, CC BY 4.0, https://zenodo.org/records/5578807): 40 solo songs with pitch and notes by hand.
Notes of 0.25 s or more, after or before 0.15 s of silence. Needs only numpy.
"""
import csv, glob, sys

import numpy as np

S, E = [], []
for i in range(1, 41):
    root = sys.argv[1] + "/Annotations"
    notes = [list(map(float, r[:3])) for r in csv.reader(open(f"{root}/Notes/vocadito_{i}_notesA1.csv"))]
    t, h = np.array([list(map(float, r[:2])) for r in csv.reader(open(glob.glob(f"{root}/F0/vocadito_{i}_*")[0]))]).T
    m = np.where(h > 0, 69 + 12 * np.log2(np.maximum(h, 1) / 440), np.nan)
    for j, (a, _, d) in enumerate(notes):
        before = a - sum(notes[j - 1][::2]) if j else 9
        after = notes[j + 1][0] - a - d if j + 1 < len(notes) else 9
        k = np.where((t > a - .12) & (t < a + d) & ~np.isnan(m))[0]
        if d < .25 or len(k) < 20: continue
        mid = np.nanmedian(m[k[len(k) // 3:]])
        if before > .15:
            v = 100 * (m[k[0]:k[0] + 100] - mid)
            if not np.isnan(v[:8]).any():
                near = np.where(np.abs(v) < 25)[0]; S.append((np.median(v[1:4]), 1000 * (t[k[0] + near[0]] - t[k[0]]) if len(near) else np.nan))
        if after > .15: E.append(np.nanmedian(100 * (m[max(k[-1] - 3, 0):k[-1] + 1] - mid)))
S, E = np.array(S), np.array(E); b = S[S[:, 0] < -80]; q = (25, 50, 75)
print(f"{len(S)} entries, {len(b)} of them ({100 * len(b) / len(S):.0f} %) start more than 80 cents low")
print("  depth, cents, 25/50/75 %:", np.percentile(-b[:, 0], q).round(), " time to within 25 cents, ms:", np.nanpercentile(b[:, 1], q).round())
print(f"{len(E)} ends, {np.sum(E < -150)} of them fall more than 150 cents")
