#!/usr/bin/env python3
"""How singers move between slurred notes, and Vox on the same notes (docs/techniques.md).

    python3 tools/measure_slurs.py VocalSet/FULL build/vox_render [older vox_render]

VocalSet (Wilkins et al. 2018, CC BY 4.0, https://zenodo.org/records/1442513): slow and fast scales and arpeggios of the five
singers behind the singer tones. Their notes are read off the pitch and played on Vox as overlapping keys. About 25 minutes with two builds on two cores.
"""
import glob, os, re, sys
from multiprocessing import Pool

import numpy as np
from scipy.ndimage import gaussian_filter1d as gf, median_filter
from singing_lib import load, render, track

PRESET = {"female6": "singer-female-1", "female1": "singer-female-2", "male1": "singer-male-1", "male4": "singer-male-2", "male11": "singer-male-3"}
KINDS = {"slow": "slow_forte|slow_piano|vibrato|straight", "fast": "fast_forte|fast_piano"}
A, Z = 60, 80  # frames kept before and after each change


def plateaux(f, l, fast):
    """The slow pitch, the notes in it (start, end, semitone; frames), the tuning offset, and where it sounds."""
    on = (f > 0) & (l > np.percentile(l, 85) - 25); i = np.arange(len(f))
    if on.sum() < 100: return None
    m = np.interp(i, i[on], 69 + 12 * np.log2(f[on] / 440))
    s = gf(median_filter(m, 5 if fast else 41), 1.5 if fast else 5); off = np.median((s - np.round(s))[on]); q = np.round(s - off).astype(int)
    out = []; a = 0
    for k in range(1, len(q) + 1):
        if k == len(q) or q[k] != q[a] or not on[k]:
            if k - a >= (8 if fast else 40) and on[a]: out.append((a, k, int(q[a])))
            a = k
    return m, out, off, on


def slurs(f, l, h, fast):
    """Per change of note: its size, then level and highs around the moment the pitch is half way."""
    r = plateaux(f, l, fast); out = []
    if r is None: return out
    m, notes, off, on = r
    for (a, b, n), (c, d, k) in zip(notes, notes[1:]):
        if c - b > (12 if fast else 40) or k == n or abs(k - n) > 7 or not on[b - 3:c + 3].all(): continue
        half = (n + k) / 2 + off
        z = [q for q in range(max(b - 15, 1), min(c + 15, len(m) - 1)) if (m[q] - half) * (m[q + 1] - half) <= 0]
        if z and z[len(z) // 2] >= A and z[len(z) // 2] + Z < len(m):
            t = z[len(z) // 2]; out.append((k - n, l[t - A:t + Z], h[t - A:t + Z]))
    return out


def keys(notes):
    """Her notes as overlapping keys, in seconds."""
    runs, c = [], []
    for a, b, n in notes:
        if c and a - c[-1][1] <= 15 and n == c[-1][2]: c[-1][1] = b; continue
        if c and a - c[-1][1] > 15: runs.append(c); c = []
        c.append([a, b, n])
    if c: runs.append(c)
    return [(a / 200, c[i + 1][0] / 200 + .02 if i + 1 < len(c) else b / 200, n) for c in runs for i, (a, b, n) in enumerate(c)]


def slide_speed(f, l):
    on = (f > 0) & (l > np.percentile(l, 85) - 25); i = np.arange(len(f)); m = np.interp(i, i[on], 69 + 12 * np.log2(f[on] / 440))
    return np.percentile(np.abs(np.gradient(m))[on & (np.abs(gf(m, 20, order=1)) > .02)] * 200, 85)


def one(job):
    path, builds, fast = job
    f, l, h = track(load(path)); r = plateaux(f, l, fast); ev = keys(r[1]) if r else []
    if len(ev) < 4: return None
    res = [(slurs(f, l, h, fast), [], [], slide_speed(f, l) if fast else 0)]
    who = re.search(r"/(female1|female6|male1|male4|male11)/", path)[1]
    for b in builds:
        f, l, h = track(render(b, ev, PRESET[who])); m = np.where(f > 0, 69 + 12 * np.log2(np.maximum(f, 1) / 440), np.nan); lag, reach = [], []
        for q, (e, g) in enumerate(zip(ev, ev[1:])):
            if g[0] - e[0] > 1.5 or g[2] == e[2]: continue
            t = int(g[0] * 200); z = np.where((m[t:t + 60] - (e[2] + g[2]) / 2) * np.sign(g[2] - e[2]) > 0)[0]
            if len(z): lag.append(5 * z[0])
            end = int((ev[q + 2][0] if q + 2 < len(ev) and ev[q + 2][0] - g[0] < 1.5 else g[1]) * 200); v = m[t:end + 8]
            if np.isfinite(v).any(): reach.append(np.nanmax((v - e[2]) / (g[2] - e[2])))
        res.append((slurs(f, l, h, fast), lag, reach, slide_speed(f, l) if fast else 0))
    return res


if __name__ == "__main__":
    root, builds = sys.argv[1], sys.argv[2:]
    with Pool() as pool:
        for kind, rx in KINDS.items():
            files = [p for w in PRESET for sort in ("scales", "arpeggios") for p in glob.glob(f"{root}/**/{w}/{sort}/*/*_[aeo].wav", recursive=True) if re.search(rf"_({rx})_", p)]
            R = [r for r in pool.map(one, [(p, builds, kind == "fast") for p in files]) if r]
            print(f"\n{kind}: {len(R)} takes")
            for k, name in enumerate(["singers", *builds]):
                S = [s for r in R for s in r[k][0]]; line = []
                for lab, sign in (("up", 1), ("down", -1)):
                    # against a line from the first note's level to the second's; 0-75 ms after half way
                    q = [[v - np.interp(np.arange(A + Z), [25, 115], [np.median(v[5:35]), np.median(v[105:135])]) for v in s[1:]] for s in S if s[0] * sign > 0]
                    if q: c = np.median(np.array(q), 0)[:, A:A + 16]; line.append(f"{lab} ({len(q)}): level {c[0][np.abs(c[0]).argmax()]:+.1f}, highs {c[1][np.abs(c[1]).argmax()]:+.1f} dB")
                print(f"  {os.path.basename(name)}: just after a slur, " + "; ".join(line))
                lag, reach = (np.concatenate([r[k][j] for r in R]) for j in (1, 2))
                if len(lag): print(f"      key to half way {np.median(lag):.0f} ms; share of each step reached: median {np.median(reach):.2f}, worst tenth {np.percentile(reach, 10):.2f}")
                if kind == "fast": print(f"      slides at {np.median([r[k][3] for r in R]):.0f} semitones/s")
