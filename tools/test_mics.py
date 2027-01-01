#!/usr/bin/env python3
"""The microphones, the stage and a voice's own reverb: do they do what docs/mics.md says?

    python3 tools/test_mics.py build/vox_render           # needs numpy and soundfile
    python3 tools/test_mics.py build/vox_render --room    # each space's power against the voice (stage.h, kRoomPower)
"""
import json, os, subprocess, sys, tempfile

import numpy as np, soundfile as sf

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."); TMP = tempfile.mkdtemp(); bad = 0
SPACES = ["Room", "Chamber", "Hall", "Cathedral", "Plate"]
db = lambda x: 10 * np.log10(np.mean(np.square(x)) + 1e-20)


def play(notes=(72,), space=None, send=0, preset="section-sopranos", moves=(), length=4.0, parts=None, level=-6, **par):
    """Vox as the page plays it: a multi, with the shared room on (space) or off."""
    parts = parts or [{"preset": preset, "params": {k.replace("_", "."): v for k, v in par.items()}}]
    for p in parts: p["send"] = send
    m = {"format": "sk.multi", "version": 1, "synth": "vox", "name": "t", "parts": parts}
    if space is not None: m["bus"] = {"on": True, "space": SPACES[space], "level": level}
    ev = [{"t": .1, "on": n, "vel": 90} for n in notes] + [{"t": length - 1, "off": n} for n in notes] + list(moves)
    json.dump({"multi": m, "events": sorted(ev, key=lambda e: e["t"]), "length": length + 1}, open(TMP + "/s.json", "w"))
    r = subprocess.run([os.path.abspath(sys.argv[1]), TMP + "/s.json", "--out", TMP + "/s.wav"], capture_output=True, text=True, cwd=ROOT)
    assert r.returncode == 0, r.stdout + r.stderr
    return sf.read(TMP + "/s.wav")[0]


def wetness(space, **par):  # the room's power against the direct sound's, dB (a send of -120 dB leaves the direct sound as it is)
    dry = play(space=space, send=-120, **par); return db(play(space=space, **par) - dry) - db(dry)


def check(ok, said):
    global bad
    bad += not ok; print(("PASS " if ok else "FAIL ") + said)


def high(x):  # dB over 3 kHz against the rest
    X = np.abs(np.fft.rfft(x[48000:130000].mean(1) * np.hanning(82000))) ** 2; f = np.fft.rfftfreq(82000, 1 / 48000)
    return 10 * np.log10(X[(f > 3000) & (f < 14000)].sum() / X[f < 3000].sum())


if "--room" in sys.argv:
    for i, s in enumerate(SPACES):
        w = [wetness(i, preset=p, notes=n) for p, n in (("section-sopranos", (72,)), ("section-altos", (64,)), ("section-tenors", (57,)), ("section-basses", (48,)))]
        print(f"{s:10} {10 ** (np.mean(w) / 10):.3f}   ({', '.join(f'{v:.1f}' for v in w)} dB)")
    sys.exit(0)

off = play(mic_on=0)
check(np.array_equal(off, play(mic_on=0, mic_distance=12, mic_angle=120, stage_side=4, stage_back=8)), "off, the mic and stage settings change nothing")
D = (.5, 1, 2, 4, 8, 16)
on = {d: play(space=2, mic_on=1, mic_distance=d, mic_elevation=10) for d in D}
ref = db(play(space=2, mic_on=0)[48000:130000]); lev = [db(on[d][48000:130000]) - ref for d in D]
check(max(map(abs, lev)) < 3, "as loud at every distance, in the Hall (" + ", ".join(f"{d} m {v:+.1f}" for d, v in zip(D, lev)) + ")")
wet = [wetness(2, mic_on=1, mic_distance=d, mic_elevation=10) for d in D]
check(all(4 < b - a < 8 for a, b in zip(wet[1:], wet[2:])) and wet[1] > wet[0], "the room's share grows about 6 dB a doubling (" + ", ".join(f"{d} m {v:.0f}" for d, v in zip(D, wet)) + " dB)")
side = lambda x: db(x[48000:130000, 0] - x[48000:130000, 1]) - db(x[48000:130000].sum(1))
w = [side(play(mic_on=1, mic_distance=d, choir_width=1)) for d in (1, 3, 12)]
check(w[0] > w[1] > w[2] + 2, "further is narrower (sides against middle: " + ", ".join(f"{v:.0f}" for v in w) + " dB at 1, 3, 12 m)")
h = [high(play(mic_on=1, mic_angle=a, choir_size=1, mic_elevation=0)) for a in (0, 90, 180)]
check(h[0] > h[1] + 2 and h[1] > h[2] + 3, "duller beside and dullest behind (" + ", ".join(f"{v:.0f}" for v in h) + " dB over 3 kHz)")
lean = lambda x: db(x[48000:130000, 0]) - db(x[48000:130000, 1])
a, b, c = (lean(play(mic_on=1, mic_distance=d, stage_side=-3)) for d in (1.5, 4, 15))
check(a > b > c > 0 and a > 6, f"a section on the left is on the left, less from afar ({a:.1f}, {b:.1f}, {c:.1f} dB at 1.5, 4, 15 m)")
a, b = (lean(play(mic_on=1, mic_angle=v, stage_side=-3)) for v in (0, 180))
check(a > 2 and b < -2, f"from behind, left is right ({a:.1f}, {b:.1f} dB)")
a, b = (db(play(mic_on=1, mic_distance=d, stage_back=4)[48000:130000]) - db(play(mic_on=1, mic_distance=d)[48000:130000]) for d in (1.5, 12))
check(a < -6 and -4 < b < 0, f"4 m back is quieter, most from near ({a:.1f} dB at 1.5 m, {b:.1f} at 12)")
at = lambda x: np.argmax(np.abs(x).max(1) > .05 * np.abs(x).max()) / 48
q = dict(mic_on=1, mic_distance=2, choir_size=1); late = at(play(stage_back=6, **q)) - at(play(**q))
check(10 < late < 25, f"and later: {late:.0f} ms for 6 m (sound takes 17)")
a, b = (db(play(mic_on=1, mic_distance=d, choir_size=1, space=2)[48000:130000]) for d in (.5, 3))
check(abs(a - b) < 2.5, f"one singer is as loud at 0.5 m as at 3 ({a - b:+.1f} dB)")
# A voice's own reverb
plain = play()
check(np.array_equal(plain, play(reverb_mix=90, reverb_space=3, reverb_decay=3, reverb_predelay=90, reverb_damping=10)), "reverb off, its settings change nothing")
n = lambda *x: min(map(len, x))
for i, sp in enumerate(SPACES):
    own = db(play(reverb_on=1, reverb_space=i, reverb_mix=25, reverb_predelay=0) - plain) - db(plain); room = wetness(i)
    check(abs(own - room) < 2, f"{sp}: 25 % is as loud as the shared Room at its usual level ({own:.1f} and {room:.1f} dB)")
q = dict(reverb_on=1, reverb_space=4, reverb_mix=40)
both, mine, room = play(space=2, **q), play(**q), play(space=2); k = n(both, mine, room, plain)
check(db(both[:k] - (mine[:k] + room[:k] - plain[:k])) < db(room[:k] - plain[:k]) - 40, "with the Room on too, both are heard and the Room doesn't hear the reverb")
q = dict(reverb_on=1, reverb_mix=50, mic_on=1, mic_elevation=10)
lev = [db(play(mic_distance=d, **q)[48000:130000]) for d in (.5, 2, 8, 16)]; far = [db(play(mic_distance=d, **q) - play(mic_distance=d, **{**q, "reverb_mix": 0})) for d in (2, 16)]
check(max(lev) - min(lev) < 3, "mics in the voice's own reverb: as loud at every distance (" + ", ".join(f"{v - lev[1]:+.1f}" for v in lev) + " dB at 0.5, 2, 8, 16 m)")
x = play(reverb_on=1, reverb_mix=50, reverb_decay=.25, length=6)
check(db(x[-4800:]) < -90, f"it dies away ({db(x[-4800:]):.0f} dB)")
# Voice Mode on the choirs' Linked bar: every part keeps its own until it's moved, and Poly reaches them all
import glob
for f in sorted(glob.glob(os.path.join(ROOT, "multis/*.json"))):
    check("voiceMode" in json.load(open(f))["links"]["params"], f"{os.path.basename(f)[:-5]}: Voice Mode is linked")
print("bad" if bad else "OK"); sys.exit(1 if bad else 0)
