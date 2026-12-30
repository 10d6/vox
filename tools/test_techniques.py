#!/usr/bin/env python3
"""Do the performance techniques do what they say? Pitch, read from renders.

    python3 tools/test_techniques.py build/vox_render

Needs numpy and soundfile. docs/techniques.md.
"""
import json, os, subprocess, sys, tempfile

import numpy as np, soundfile as sf

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
TMP = tempfile.mkdtemp()
SCOOP, FALL, RUN, STRAIGHT = 24, 26, 28, 29
bad = 0


def pitch(notes, vel=90, mod=None, **par):
    """MIDI pitch every 5 ms (nan where silent) for (start, end, note[, velocity]) with vibrato and drift off."""
    p = json.load(open(os.path.join(ROOT, "presets/singer-female-1.json")))
    p["params"].update({"voiceMode": 2, "vib.depth": 0, "vowel.start": 0, "scoop.vary": 0, **par})
    if mod: p["mod"] = mod
    notes = [(*q, vel)[:4] for q in notes]
    ev = [{"t": a, "on": n, "vel": v} for a, b, n, v in notes] + [{"t": b, "off": n} for a, b, n, v in notes]
    ev.sort(key=lambda e: (e["t"], "on" in e))
    json.dump({"patch": p, "events": ev, "length": max(q[1] for q in notes) + .8}, open(TMP + "/t.json", "w"))
    r = subprocess.run([sys.argv[1], TMP + "/t.json", "--out", TMP + "/t.wav"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    x, sr = sf.read(TMP + "/t.wav"); x = x.mean(1) if x.ndim > 1 else x
    w = int(.02 * sr); lo, hi = int(sr / 900), int(sr / 160); out = []
    for t in np.arange(0, len(x) / sr - .05, .005):
        i = int(t * sr) - w // 2
        s = x[max(i, 0):max(i, 0) + w + hi]
        if len(s) < w + hi or np.sqrt(np.mean(s[:w] ** 2)) < 1e-4: out.append(np.nan); continue
        a = s[:w]; e = np.cumsum(np.r_[0, s ** 2])
        c = np.array([a @ s[k:k + w] / np.sqrt((e[k + w] - e[k]) * (a @ a) + 1e-20) for k in range(lo, hi)])
        k = next(j for j in range(1, len(c) - 1) if c[j] > .97 * c.max() and c[j] >= c[j - 1] and c[j] >= c[j + 1]) if c.max() > .5 else 0
        if not k: out.append(np.nan); continue
        k2 = k + .5 * (c[k - 1] - c[k + 1]) / (c[k - 1] - 2 * c[k] + c[k + 1] - 1e-12)
        out.append(69 + 12 * np.log2(sr / (lo + k2) / 440))
    return np.array(out)


def at(m, a, b): return m[int(a / .005):int(b / .005)]


def check(name, ok, said):
    global bad
    bad += not ok
    print(("PASS " if ok else "FAIL ") + name + ": " + said)


plain = pitch([(.1, 1., 67)])
low, end = np.nanmin(at(plain, .13, .2)), np.nanmedian(at(plain, .5, .9))
check("plain note", abs(low - 67) < .5 and abs(end - 67) < .2, f"starts {low:.2f}, holds {end:.2f}")
for name, notes, par in (("scoop, C1 held", [(.05, .5, SCOOP), (.1, 1., 67)], {}), ("scoop, every start", [(.1, 1., 67)], {"scoop.when": 1})):
    m = pitch(notes, **par); low, end = np.nanmin(at(m, .1, .2)), np.nanmedian(at(m, .5, .9))
    check(name, 1. < 67 - low < 2.4 and abs(end - 67) < .2, f"starts {low:.2f}, reaches {end:.2f}")
def low_at(m, t):
    q = at(m, t, t + .1); q = q[q > 60]  # (an octave down is the reader's mistake)
    return round(67 - float(np.nanmin(q)), 1)


three = [(.1, .7, 67), (.8, 1.4, 67), (2., 2.6, 67)]  # 0.1 s of rest before the second, 0.6 s before the third
m = pitch(three, **{"scoop.when": 2}); d = [low_at(m, a) for a, _, _ in three]
check("scoop, phrase starts", d[0] > 1 and d[1] < .5 and d[2] > 1, f"{d} semitones below")
m = pitch([(a, b, n, v) for (a, b, n), v in zip(three, (80, 120, 99))], **{"scoop.when": 3}); d = [low_at(m, a) for a, _, _ in three]
check("scoop, hard notes", d[0] < .5 and d[1] > 1 and d[2] < .5, f"{d} semitones below at velocity 80, 120, 99")
m = pitch([(.1, .76, 69), (.8, 1.6, 72, 120)], **{"scoop.when": 3}); q = at(m, .8, .95); q = q[q > 60]
check("scoop, a leap up after a tiny gap", np.nanmin(q) < 68.5, f"dips to {np.nanmin(q):.1f} between 69 and 72")
for scale, want in ((0, 2), (2, 3), (5, 1)):  # below G in C: F (major), E (pentatonic), F# (chromatic)
    m = pitch(three[:1], **{"scoop.when": 1, "scoop.from": 1, "scoop.shape": 1, "scoop.time": 300, "run.key": 0, "run.scale": scale}); d = 67 - float(np.nanmedian(at(m, .14, .2)))
    check(f"scoop from a scale note, scale {scale}", abs(d - want) < .3, f"{d:.2f} semitones below, {want} expected")
half = []
for shape in (-1, 0, 1):
    m = pitch(three[:1], **{"scoop.when": 1, "scoop.time": 300, "scoop.shape": shape}); half.append(float(np.nanargmax(at(m, .12, .6) > 66) * 5))
check("scoop shape", half[0] < half[1] < half[2], f"half-way after {half} ms for early, middle, late")
d = [low_at(pitch([(.1, .7, 67, v)], **{"scoop.when": 1}, mod=[{"src": "velocity", "dst": "scoop.depth", "amt": 0.5}]), .1) for v in (45, 120)]
check("velocity to scoop depth in the mod matrix", d[1] > d[0] + .8, f"{d} semitones below at velocity 45 and 120")
m = pitch([(.1 + k, .7 + k, 67) for k in range(8)], **{"scoop.when": 1, "scoop.vary": 1}); d = [low_at(m, .1 + k) for k in range(8)]
check("scoop variation", max(d) - min(d) > .5, f"{d}")
for name, notes, par in (("fall, D1 held", [(.05, 1.5, FALL), (.1, 1., 67)], {}), ("fall, every end", [(.1, 1., 67)], {"fall.when": 1})):
    m = pitch(notes, **par); d = 67 - np.nanmin(at(m, 1., 1.35))
    check(name, d > 2, f"drops {d:.1f} semitones before it's gone")
m = pitch([(.1, 1., 76), (.9, 2.6, 64), (.8, 1.2, RUN)], **{"run.key": 0, "run.scale": 2, "run.speed": 6})
seen = [n for n in (74, 72, 69, 67) if np.nanmin(np.abs(at(m, .9, 2.) - n)) < .5]; end = np.nanmedian(at(m, 2.1, 2.5))
mid = at(m, .95, 1.6); slow = np.abs(np.gradient(mid)) < .06
near = [n for n in (74, 72, 69, 67) if np.any(np.abs(mid[slow] - n) < .5)]
check("run, E5 to E4 in C pentatonic", len(near) == 4 and abs(end - 64) < .2, f"rests on {near}, ends at {end:.2f}")
m = pitch([(.1, 1., 76), (.9, 2.6, 64)]); t = np.nanmedian(at(m, 1.2, 1.5))
check("no run without the key", abs(t - 64) < .2, f"at {t:.2f} 0.3 s after the slur")
v = {}
for name, notes in (("straight", [(.05, 1.4, STRAIGHT), (.1, 1.3, 67)]), ("not", [(.1, 1.3, 67)])):
    v[name] = np.nanstd(at(pitch(notes, **{"vib.depth": 60}), .6, 1.2)) * 100
check("straight tone, F1 held", v["straight"] < .4 * v["not"], f"pitch moves {v['straight']:.0f} cents rms, {v['not']:.0f} without it")
m = pitch([(.1, .5, SCOOP), (.6, 1., FALL), (1.1, 1.5, RUN), (1.6, 2., STRAIGHT)])
check("the technique keys are silent", bool(np.all(np.isnan(m))), "nothing sounded" if np.all(np.isnan(m)) else "something sounded")
sys.exit(1 if bad else 0)
