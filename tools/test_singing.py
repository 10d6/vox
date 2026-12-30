#!/usr/bin/env python3
"""Regression checks for how Vox sings words. Each one is a fault the owner heard (docs/lessons.md).

    python3 tools/test_singing.py build/vox_render [check ...]     # fails if any check does

  endings    a released word is sung to its end, and final stops have an audible burst
  legato     a key lifted just before the next one doesn't lose the word's ending in Legato mode
  delay      key press to vowel, at three paces
  voiced     a final d keeps the voice going instead of ending in hiss ("found", not "fount")
  vowels     resonances of held vowels: "the" isn't "err", "grace" isn't "greece"

Clicks have their own test, tools/test_clicks.py. Needs numpy, scipy and soundfile. The limits are
set between the build that had the fault and the one that fixed it, nearer the fixed one.
"""
import json, os, re, subprocess, sys, tempfile

import numpy as np, soundfile as sf
from scipy.signal import butter, resample_poly, sosfilt, sosfiltfilt

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
TMP = tempfile.mkdtemp()
BIN = sys.argv[1]
failures = 0
KNOWN = {"endings: \"but\"", "endings: \"like\""}  # faults not fixed yet (docs/lessons.md, Known faults): shown, not failed
db = lambda a: 10 * np.log10(np.mean(np.square(a)) + 1e-15)


def report(ok, text):
    global failures
    known = any(text.startswith(k) for k in KNOWN)
    failures += not ok and not known
    print(("FIXED?" if ok and known else "PASS  " if ok else "KNOWN " if known else "FAIL  ") + text)


def render(syllables, events, length, **params):
    """Syllables are ARPAbet strings; events are (time, midi note, seconds held). Returns mono, rate."""
    ev = []
    for t, n, held in events:
        ev += [{"t": round(t, 4), "on": n, "vel": 90}, {"t": round(t + held, 4), "off": n}]
    ev.sort(key=lambda e: e["t"])
    patch = {"format": 1, "synth": "vox", "name": "test", "params": {"lyric.on": 1, "vib.depth": 0, **params},
             "custom": {"lyric": {"text": "x", "syllables": [{"p": p, "t": "x"} for p in syllables]}}}
    json.dump({"patch": patch, "length": length, "events": ev}, open(f"{TMP}/s.json", "w"))
    r = subprocess.run([BIN, f"{TMP}/s.json", "--out", f"{TMP}/s.wav"], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout + r.stderr)
    x, sr = sf.read(f"{TMP}/s.wav")
    return (x.mean(1) if x.ndim > 1 else x), sr


def band(x, sr, kind, hz):
    return sosfilt(butter(4 if kind == "lp" else 6, hz, kind, fs=sr, output="sos"), x)


def endings():
    words = {"lost": "L AO1 S T", "but": "B AH1 T", "sweet": "S W IY1 T", "like": "L AY1 K", "kept": "K EH1 P T",
             "back": "B AE1 K", "stop": "S T AA1 P", "dust": "D AH1 S T", "boat": "B OW1 T", "light": "L AY1 T"}
    step = 1.6
    x, sr = render(list(words.values()), [(0.2 + i * step, 57, 0.6) for i in range(len(words))], len(words) * step + 0.5)
    h, w = band(x, sr, "hp", 1500), int(0.005 * sr)
    for i, name in enumerate(words):
        off = 0.8 + i * step
        vowel = db(x[int((off - 0.15) * sr):int((off - 0.02) * sr)])
        L = np.array([db(h[k:k + w]) for k in range(int(off * sr), int((off + 0.6) * sr), w)]) - vowel
        # a burst: a rise of 8 dB or more out of the closure before it, late in the ending
        rise = [L[i] - L[max(0, i - 10):i].min() for i in range(1, len(L))]
        peaks = [L[i + 1] for i, r in enumerate(rise) if r > 8 and i > 6]
        top = max(peaks) if peaks else -99
        report(top > -22, f"endings: \"{name}\" ends with a burst {top:.0f} dB re the vowel (over -22)")


def legato():
    words = ["L AO1 S T", "B AH1 T", "W AA1 Z", "B L AY1 N D"]
    for gap in (0.02, 0.05, -0.1):
        kept = []
        for mode in (0, 2):
            x, sr = render(words, [(0.2 + 0.7 * i, n, 0.7 - gap) for i, n in enumerate((62, 67, 71, 69))], 4, voiceMode=mode)
            h, w, t = band(x, sr, "hp", 3500), int(0.01 * sr), 0.9
            v = db(x[int((t - 0.3) * sr):int((t - 0.1) * sr)])
            kept.append(10 * sum(db(h[k:k + w]) > v - 24 for k in range(int((t - max(gap, 0)) * sr), int((t + 0.3) * sr), w)))
        how = f"lifted {gap * 1000:.0f} ms early" if gap > 0 else f"held {-gap * 1000:.0f} ms over"
        report(kept[1] >= 0.6 * kept[0] and kept[1] >= 60, f"legato: \"lost\", key {how}: {kept[1]} ms of hiss at its end (Poly {kept[0]})")


def delay():
    words = ["L AO1 S T", "B AH1 T", "S AW1 N D", "M IY1", "G R EY1 S", "N AW1", "L AY1 K", "W AA1 Z", "HH AE1 N D", "S IH1 NG", "AY1", "D EH1 D"] * 2
    notes = [(57, 61, 65)[i % 3] for i in range(len(words))]
    for step, limit in ((0.3, 190), (0.45, 270), (0.7, 330)):
        x, sr = render(words, [(0.2 + i * step, n, step + 0.03) for i, n in enumerate(notes)], len(words) * step + 1.4)
        h, env, out = int(0.005 * sr), {}, []
        for n in set(notes):  # each note's own fundamental
            f = 440 * 2 ** ((n - 69) / 12) * 1.02
            y = sosfiltfilt(butter(2, [f / 1.1, f * 1.1], "bp", fs=sr, output="sos"), x)
            env[n] = 10 * np.log10(np.convolve(y * y, np.ones(3 * h) / (3 * h), "same")[::h] + 1e-12)
        for i in range(1, len(words) - 1):
            a, z = int((0.2 + i * step) * sr / h), int((0.2 + i * step + min(1.2 * step, 1)) * sr / h)
            e = env[notes[i]][a:z]
            out.append(5 * int(np.argmax(e > np.percentile(e, 90) - 3)))
        m = np.median(out)
        report(20 < m < limit, f"delay: a note every {step} s, the vowel is up {m:.0f} ms after its key (20 to {limit})")


def voiced():
    for name, p in {"found": "F AW1 N D", "sound": "S AW1 N D", "blind": "B L AY1 N D", "bed": "B EH1 D"}.items():
        x, sr = render([p], [(0.1, 57, 0.8)], 1.8)
        lo, hi, w = band(x, sr, "lp", 600), band(x, sr, "hp", 2500), int(0.01 * sr)
        f = lambda y: np.array([db(y[k:k + w]) for k in range(int(0.9 * sr), int(1.5 * sr), w)]) - db(x[int(0.6 * sr):int(0.88 * sr)])
        a, c, t = f(lo), f(hi), f(x)
        end = np.where(t > -32)[0].max() + 1
        hiss = 10 * int(((c > a) & (t > -32))[max(0, end - 12):end].sum())
        report(hiss <= 30, f"voiced: \"{name}\", {hiss} ms of its last 120 is more hiss than voice (30 at most)")


def formants(x, sr):
    """F1-F3 by LPC (order 11 at 11 kHz), the median over 25 ms frames."""
    y = resample_poly(x, 11000, sr)
    y = np.append(y[0], y[1:] - 0.95 * y[:-1])
    n, out = int(0.05 * 11000), []
    for k in range(0, len(y) - n, n // 2):
        s = y[k:k + n] * np.hamming(n)
        r = np.correlate(s, s, "full")[n - 1:n + 11]
        R = np.array([[r[abs(i - j)] for j in range(11)] for i in range(11)]) + 1e-9 * r[0] * np.eye(11)
        z = np.roots(np.append(1, -np.linalg.solve(R, r[1:12])))
        f = np.angle(z) * 11000 / (2 * np.pi); bw = -np.log(np.abs(z)) * 11000 / np.pi
        f = np.sort(f[(f > 200) & (bw < 600)])
        if len(f) >= 3: out.append(f[:3])
    return np.median(out, 0)


def vowels():
    # sung at A2, where the harmonics are close enough together to show the resonances
    held = {}
    for name, p in {"a": "AH0", "the": "DH AH0", "err": "ER1", "grace": "G R EY1 S", "see": "S IY1", "that": "DH AE1 T", "bed": "B EH1 D"}.items():
        x, sr = render([p], [(0.1, 45, 0.8)], 1.8)
        held[name] = formants(x[int(0.45 * sr):int(0.85 * sr)], sr)
    show = lambda n: "/".join(f"{v:.0f}" for v in held[n])
    for n in ("a", "the"):
        report(held[n][2] > 2600, f"vowels: \"{n}\" {show(n)} Hz, third resonance over 2600 (\"err\" {show('err')})")
    report(held["grace"][0] > 510 and held["grace"][1] < 2540, f"vowels: \"grace\" {show('grace')} Hz, more open than 510 and 2540 (\"see\" {show('see')})")
    report(held["that"][0] > held["bed"][0] + 40, f"vowels: \"that\" {show('that')} Hz is more open than \"bed\" {show('bed')}")


CHECKS = dict(endings=endings, legato=legato, delay=delay, voiced=voiced, vowels=vowels)
for c in sys.argv[2:] or CHECKS: CHECKS[c]()
print(f"{failures} failed" if failures else "OK")
sys.exit(1 if failures else 0)
