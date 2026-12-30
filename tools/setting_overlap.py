#!/usr/bin/env python3
"""Do two settings do the same job? (docs/parameters.md, "One control for each job")

    python3 tools/setting_overlap.py build/vox_render

Each tone setting is turned from one end to the other on held notes; the changes in spectrum (level taken out) are compared:
1 is the same change, 0 unrelated, -1 opposite. Then how much each "alive" setting makes level, highs and pitch wander.
Look here before adding a setting. Whether a setting does anything at all: test_settings.py. Needs pyworld.
"""
import sys
from multiprocessing import Pool

import numpy as np
from scipy.ndimage import gaussian_filter1d as gf
from singing_lib import mel_db, render, track

TONE = {"voice.dynamics": (-16, -2), "voice.bright": (-.6, .6), "voice.ring": (0, .8), "voice.twang": (0, .8), "src.rd": (2., .5),
        "src.breath": (.3, .01), "tract.length": (17.5, 14), "voice.register": (2, 1), "src.rough": (0, .8)}
ALIVE = [{}, {"voice.variation": 1}, {"voice.variation": 2}, {"vowel.move": .2}, {"vowel.move": 1}, {"src.rough": .5}]
STILL = {"voice.variation": 0, "vib.depth": 0, "vowel.move": 0, "src.rough": 0, "onset.velocity": 0}
VOICES = [("init", 0), ("singer-female-1", 0), ("singer-male-2", -12)]


def change(job):
    preset, down, k = job; ends = []
    for v in TONE[k]:
        held = [mel_db(render(sys.argv[1], [(.1, 1.6, n + down, 85)], preset, **{**STILL, k: v}))[0][120:300] for n in (57, 64, 71)]
        ends.append([10 * np.log10((10 ** (h / 10)).mean(0)) for h in held])
    return np.array(ends[1]) - np.array(ends[0])


def wander(job):
    preset, down, par = job; x = render(sys.argv[1], [(.1, 8., 64 + down, 85)], preset, **{**STILL, **par})
    M, hz = mel_db(x); P = 10 ** (M[160:1500] / 10); f = track(x)[0][160:1500]; f = f[f > 0]
    return [gf(v, 8).std() for v in (10 * np.log10(P.sum(1)), 10 * np.log10(P[:, hz > 1500].sum(1) / P.sum(1)), 1200 * np.log2(f / np.median(f)))]


if __name__ == "__main__":
    with Pool() as pool:
        for preset, down in VOICES:
            D = np.array(pool.map(change, [(preset, down, k) for k in TONE])); D = (D - D.mean(2, keepdims=True)).reshape(len(TONE), -1)
            size = np.linalg.norm(D, axis=1); C = D @ D.T / (np.outer(size, size) + 1e-9)
            print(f"\n{preset}\n{'':15}", " ".join(k.split(".")[1][:6].rjust(6) for k in TONE), "  size, dB")
            for k, row, d in zip(TONE, C, D): print(f"{k:15}", " ".join("     -" if not d.any() else f"{c:6.2f}" for c in row), f"  {np.sqrt((d ** 2).mean()):.1f}" + ("" if d.any() else "  (nothing here)"))
            for par, w in zip(ALIVE, pool.map(wander, [(preset, down, par) for par in ALIVE])):
                print("  wander, %-22s level %.2f dB, highs %.2f dB, pitch %.1f cents" % (" ".join(f"{k} {v}" for k, v in par.items()) or "all off", *w))
