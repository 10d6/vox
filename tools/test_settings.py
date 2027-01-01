#!/usr/bin/env python3
"""Does every voice setting do something on the singers' tones? One that does nothing must be greyed out.

    python3 tools/test_settings.py build/vox_render

Each setting is rendered at its two ends on a short phrase. It must change the colour, the level or the pitch
somewhere, more than its limit; one that ui/layout.json greys out for the singers must change nothing at all.
Needs numpy and soundfile.
"""
import json, os, subprocess, sys, tempfile

import numpy as np, soundfile as sf

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
TMP = tempfile.mkdtemp()
# setting: (low, high, what must change: colour dB, level dB, or both-in-one "wave" for pitch and timing)
S = {"voice.dynamics": (-24, 0, 2), "voice.variation": (0, 2, .3), "voice.velDyn": (0, 24, 1), "voice.pitchLevel": (0, 12, 1),
     "voice.register": (1, 2, 0), "voice.support": (0, 1, .5), "voice.bright": (-1, 1, 4), "voice.ring": (0, 1, 1.5), "voice.twang": (0, 1, 0),
     "voice.tuning": (0, 2, 0), "voice.tuneAmt": (0, 1, 0), "tract.nasal": (0, 2, 0), "tract.length": (12.5, 19.5, 4),
     "onset.type": (-1, 1, 5), "onset.velocity": (0, 1, .5), "legato.time": (30, 300, 1), "legato.overshoot": (0, 150, .5), "legato.prep": (0, 100, .5),
     "vowel.back": (0, 1, 3), "vowel.close": (0, 1, 3), "vowel.glide": (5, 300, 1), "vowel.move": (0, 1, 1), "vowel.start": (0, 1, 1),
     "src.rd": (.3, 2.7, 2), "src.breath": (0, .5, 2), "src.rough": (0, 1, .5),
     "vib.depth": (0, 100, .5), "vib.rate": (4, 8, .5), "vib.onset": (0, 1.5, .5), "vib.irregular": (0, 1, .5)}
MOVING = {"vowel.glide"}  # needs the vowel to change
GREY = json.load(open(os.path.join(ROOT, "ui/layout.json")))["enabledWhen"]
grey = {k for k, v in GREY.items() if any(c.get("param") == "voice.singer" and "is" in c for c in v["when"].get("all", [v["when"]]))}


def mel(x, sr, n=1024, bands=36):
    hop = sr // 200; w = np.hanning(n); f = np.fft.rfftfreq(n, 1 / sr)
    X = np.stack([np.abs(np.fft.rfft(w * x[i:i + n])) ** 2 for i in range(0, len(x) - n, hop)])
    m = lambda h: 1127 * np.log(1 + h / 700); e = np.linspace(m(80), m(11000), bands + 2); c = m(f)
    B = np.maximum(0, np.minimum((c[:, None] - e[:-2]) / (e[1:-1] - e[:-2]), (e[2:] - c[:, None]) / (e[2:] - e[1:-1])))
    return 10 * np.log10(X @ B + 1e-9)


def phrase(preset, down, **par):
    p = json.load(open(os.path.join(ROOT, f"presets/{preset}.json")))
    p["params"].update({"voiceMode": 2, "voice.variation": 0, "vowel.start": 0, **{k: v for k, v in par.items() if k != "wobble"}})
    if par.get("wobble"):
        p["params"].update({"lfo1.shape": 3, "lfo1.rate": 2}); p["mod"] = [{"src": "lfo1", "dst": "vowel.back", "amt": 0.5}]
    N = [(.1, .9, 64, 45), (1.4, 2.2, 67, 120), (2.3, 3., 64, 60), (2.95, 3.7, 67, 90), (3.65, 4.3, 60, 90)]  # apart, just apart, slurred
    ev = [{"t": a, "on": n - down, "vel": v} for a, b, n, v in N] + [{"t": b, "off": n - down} for a, b, n, v in N]
    ev.sort(key=lambda e: (e["t"], "on" in e)); json.dump({"patch": p, "events": ev, "length": 4.6}, open(TMP + "/p.json", "w"))
    r = subprocess.run([sys.argv[1], TMP + "/p.json", "--out", TMP + "/p.wav"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr + r.stdout
    x, sr = sf.read(TMP + "/p.wav"); return mel(x.mean(1) if x.ndim > 1 else x, sr)


bad = 0
for preset, down in (("singer-female-1", 0), ("singer-male-2", 12)):
    for k, (lo, hi, limit) in S.items():
        A, B = (phrase(preset, down, **{k: v, "wobble": k in MOVING}) for v in (lo, hi))
        on = np.maximum(A, B) > max(A.max(), B.max()) - 50
        d = np.abs(A - B); far = float(np.sort(d[on])[-max(1, on.sum() // 10):].mean())  # the tenth that changes most
        ok = far == 0 if limit == 0 else far > limit
        why = "" if ok else ("  greyed out, yet it changes the sound" if limit == 0 else f"  under {limit}")
        if (limit == 0) != (k in grey): ok, why = False, "  its grey state in ui/layout.json disagrees with this list"
        bad += not ok
        print(("PASS " if ok else "FAIL ") + f"{preset:16} {k:18} {far:5.1f} dB{why}")
for preset, down in (("singer-female-1", 0), ("singer-male-2", 12)):
    # Onset itself, on the first note (soft) and one struck 0.1 s after the last ended (row 460: 2.3 s)
    for name, at in (("from silence", 20), ("just after a note", 460)):
        L = {h: 10 * np.log10((10 ** (phrase(preset, down, **{"onset.type": h, "onset.velocity": 0})[:, 18:] / 10)).sum(1)) for h in (-1, 0, 1)}  # over 2 kHz
        L = {h: v - np.median(v[at + 70:at + 110]) for h, v in L.items()}
        breath, soft, hard = float(L[-1][at + 6:at + 14].mean()), float(L[0][at + 4]), float(L[1][at + 4])
        for ok, said in ((-26 < breath < -4, f"breathy: air {breath:.0f} dB under the note before it speaks"), (hard > soft + 3 and hard > -5, f"hard: {hard:.0f} dB at 20 ms, {soft:.0f} at Onset 0")):
            bad += not ok
            print(("PASS " if ok else "FAIL ") + f"{preset:16} onset {name}, {said}")
for preset, down in (("singer-female-1", 0), ("singer-male-2", 12)):
    # A hard start may be a little louder than the note, not a spike (a blank first frame was 14 dB over)
    phrase(preset, down, **{"onset.type": 1, "vib.depth": 0}); x, sr = sf.read(TMP + "/p.wav"); x = np.abs(x.mean(1) if x.ndim > 1 else x)
    over = 20 * np.log10(x[int(.1 * sr):int(.16 * sr)].max() / x[int(.45 * sr):int(.8 * sr)].max())
    bad += over > 6
    print(("PASS " if over <= 6 else "FAIL ") + f"{preset:16} hard start peaks {over:.1f} dB over the note (limit 6)")
# A sound saved before patch version 2: its two variation settings become one, and its Glide goes
def raw(version, **par):
    p = {"synthkit": 1, "synth": "vox", "patchVersion": version, "name": "t", "params": {"voice.singer": 1, "voiceMode": 2, **par}}
    json.dump({"patch": p, "events": [{"t": .1, "on": 60, "vel": 90}, {"t": 1, "on": 67, "vel": 90}, {"t": 1.1, "off": 60}, {"t": 2, "off": 67}], "length": 2.5}, open(TMP + "/m.json", "w"))
    r = subprocess.run([sys.argv[1], TMP + "/m.json", "--out", TMP + "/m.wav"], capture_output=True, text=True); assert r.returncode == 0, r.stderr + r.stdout
    return sf.read(TMP + "/m.wav")[0]
same = np.array_equal(raw(1, **{"voice.effort": 0.5, "src.variation": 0.6, "glide": 0.4}), raw(2, **{"voice.variation": 1.0}))
bad += not same
print(("PASS " if same else "FAIL ") + "an old saved sound loads with its settings merged")
sys.exit(1 if bad else 0)
