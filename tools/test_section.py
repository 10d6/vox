#!/usr/bin/env python3
"""The choir: does a section do what its settings say, and do the SATB multi's parts get the right notes?

    python3 tools/test_section.py build/vox_render      # needs numpy and soundfile
"""
import json, os, subprocess, sys, tempfile

import numpy as np, soundfile as sf

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."); TMP = tempfile.mkdtemp(); bad = 0
load = lambda f: json.load(open(os.path.join(ROOT, f)))
db = lambda x: 10 * np.log10(np.mean(np.square(x)) + 1e-20)


def render(what, events, length):
    json.dump({**what, "events": events, "length": length}, open(TMP + "/s.json", "w"))
    r = subprocess.run([os.path.abspath(sys.argv[1]), TMP + "/s.json", "--out", TMP + "/s.wav"], capture_output=True, text=True, cwd=ROOT)
    assert r.returncode == 0, r.stdout + r.stderr
    return sf.read(TMP + "/s.wav")


def note(preset, key, **par):
    p = load(f"presets/{preset}.json"); p["params"].update(par)
    return render({"patch": p}, [{"t": .1, "on": key, "vel": 90}, {"t": 4, "off": key}], 5.2)[0]


def check(ok, said):
    global bad
    bad += not ok; print(("PASS " if ok else "FAIL ") + said)


held = slice(48000, 180000)
for preset, key in (("section-sopranos", 72), ("section-basses", 48)):
    solo = note(preset, key, **{"choir.size": 1}); eight = note(preset, key)
    other = {"choir.tuning": 40, "choir.timing": 80, "choir.voices": 1, "choir.width": 1}
    check(np.array_equal(solo, note(preset, key, **{"choir.size": 1}, **other)), f"{preset}: with one singer the other settings change nothing")
    levels = {n: db(note(preset, key, **{"choir.size": n})[held]) - db(solo[held]) for n in (2, 4, 8, 12)}
    check(max(map(abs, levels.values())) < 2.5, f"{preset}: as loud at every size ({', '.join(f'{n}: {v:+.1f} dB' for n, v in levels.items())})")
    lean = {n: db(x[held][:, 0]) - db(x[held][:, 1]) for n in (2, 3, 4, 6, 8, 12) for x in [note(preset, key, **{"choir.size": n})]}
    check(max(map(abs, lean.values())) < 2.5, f"{preset}: doesn't lean to a side ({', '.join(f'{n}: {v:+.1f}' for n, v in lean.items())})")
    flat = note(preset, key, **{"choir.width": 0})
    check(np.abs(flat[:, 0] - flat[:, 1]).max() < 1e-4 and db(eight[:, 0] - eight[:, 1]) > db(eight) - 12, f"{preset}: Width 0 is mono, 0.7 isn't")
    def spread(x):  # cents, of the harmonic nearest 600 Hz (higher up, a soprano's breath counts as spread)
        y = x[held].mean(1) * np.hanning(held.stop - held.start); X = np.abs(np.fft.rfft(y)) ** 2; f = np.fft.rfftfreq(len(y), 1 / 48000); f0 = 440 * 2 ** ((key - 69) / 12); h = f0 * max(1, round(600 / f0))
        c = 1200 * np.log2(np.maximum(f, 1) / h); w = np.abs(c) < 130; m = np.average(c[w], weights=X[w]); return np.sqrt(np.average((c[w] - m) ** 2, weights=X[w]))
    a, b = (spread(note(preset, key, **{"choir.tuning": t, "vib.depth": 0, "voice.variation": 0})) for t in (0, 30))
    check(a < 15 < b, f"{preset}: Pitch spread 0 to 30 goes from {a:.0f} to {b:.0f} cents as heard")
    def after(x):  # s from the key's release until 30 dB down
        e = np.sqrt(np.convolve((x ** 2).mean(1), np.ones(480) / 480, "same")); return np.flatnonzero(e > e[held].mean() * .0316)[-1] / 48000 - 4
    a, b = after(note(preset, key, **{"choir.timing": 0})), after(note(preset, key, **{"choir.timing": 80}))
    check(b > a + .05, f"{preset}: Timing spread 80 ends {1000 * (b - a):.0f} ms later than 0")
    d = db(note(preset, key, **{"choir.voices": 0})[held] - note(preset, key, **{"choir.voices": 1})[held]) - db(eight[held])
    check(d > -12, f"{preset}: Different voices changes the sound ({d:.0f} dB)")
    check(np.array_equal(note(preset, key, **{"voice.singer": 0}), note(preset, key, **{"voice.singer": 0, "choir.size": 1})), f"{preset}: nothing on Modelled, where it's greyed out")

# The SATB multis: each part alone, one plain singer, on four-note chords
CHORDS = [(48, 55, 64, 72), (53, 57, 65, 74), (43, 55, 59, 71), (45, 57, 64, 69)]  # B T A S
for name in ("choir-satb", "choir-cathedral", "choir-quartet", "choir-conductor"):
    for part, want in enumerate((3, 2, 1, 0)):
        m = load(f"multis/{name}.json"); m["bus"]["on"] = False; m["links"]["params"].pop("mic.on", None); m["parts"][part]["solo"] = True
        for q in m["parts"]: q.setdefault("params", {}).update({"choir.size": 1, "vib.depth": 0})
        ev = [{"t": round(.2 + i + .01 * k, 3), "on": n, "vel": 90} for i, c in enumerate(CHORDS) for k, n in enumerate(c)] + [{"t": round(1.1 + i, 3), "off": n} for i, c in enumerate(CHORDS) for n in c]
        x, sr = render({"multi": m}, sorted(ev, key=lambda e: e["t"]), 5); got = []
        for i, c in enumerate(CHORDS):
            y = x[int((.5 + i) * sr):int((1.05 + i) * sr)].mean(1); X = np.abs(np.fft.rfft(y * np.hanning(len(y)), 1 << 17)); f = lambda n, h: int(h * 440 * 2 ** ((n - 69) / 12) * (1 << 17) / sr)
            got.append(int(np.argmax([sum(X[f(n, h) - 8:f(n, h) + 9].max() for h in (1, 2, 3)) for n in c])) if db(y) > -70 else -1)
        check(got == [want] * 4, f"{name}: part {part + 1} sings {'BTAS'[want]} ({got})")
sys.exit(1 if bad else 0)
