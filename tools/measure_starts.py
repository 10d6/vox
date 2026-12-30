#!/usr/bin/env python3
"""How singers' notes start: level and highs over the first 0.2 s (docs/singer-tones.md, "How a note starts").

    python3 tools/measure_starts.py VocalSet/FULL

VocalSet (Wilkins et al. 2018, CC BY 4.0): first notes of long tones and slow arpeggios on "ah" that hold 0.45 s or more.
"""
import glob, re, sys
from multiprocessing import Pool

import numpy as np
from singing_lib import load, track

AT = [0, 4, 8, 12, 20, 30, 45]  # frames of 5 ms


def one(path):
    f, l, h = track(load(path)); on = (l > np.percentile(l, 85) - 30) & (f > 0); i = int(np.argmax(on))
    if not on.any() or i < 10 or i + 90 > len(l) or not on[i:i + 90].all(): return None
    return [[v[i + k] - v[i + 60:i + 90].mean() for k in AT] for v in (l, h)]


if __name__ == "__main__":
    files = [p for p in sorted(glob.glob(sys.argv[1] + "/**/*_a.wav", recursive=True)) if re.search(r"long_(straight|forte)|arpeggios_(c_slow|straight|vibrato)", p)]
    with Pool() as pool: R = np.array([r for r in pool.map(one, files) if r])
    print(len(R), "starts; ms after the start:", [5 * k for k in AT])
    for name, m in zip(("level, dB", "2-5 kHz against the lows, dB"), np.median(R, 0)): print(f"  {name}:", m.round(1))
