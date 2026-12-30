"""Shared by the tools that measure singing (measure_slurs, measure_scoops, setting_overlap, make_clips).

Needs numpy, scipy, soundfile, and pyworld for track(). Frames are 5 ms.
"""
import json, os, subprocess, tempfile

import numpy as np, soundfile as sf
from scipy.ndimage import gaussian_filter1d
from scipy.signal import resample_poly

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SR = 44100


def load(path):
    x, sr = sf.read(path)
    x = x.mean(1) if x.ndim > 1 else x
    if sr != SR:
        g = np.gcd(sr, SR); x = resample_poly(x, SR // g, sr // g)
    return x


def render(build, notes, preset="singer-female-1", tail=.8, **params):
    """(start, end, note[, velocity]) played by a vox_render, at 44.1 kHz. Legato unless voiceMode says otherwise.

    Name parameters with their dots: render(b, n, **{"onset.type": 1}). A build from before a parameter existed ignores it.
    """
    p = json.load(open(os.path.join(ROOT, f"presets/{preset}.json")))
    p["params"].update({"voiceMode": 2, **params})
    notes = [(*n, 95)[:4] for n in notes]
    ev = [{"t": round(a, 4), "on": int(n), "vel": int(v)} for a, b, n, v in notes] + [{"t": round(b, 4), "off": int(n)} for a, b, n, v in notes]
    ev.sort(key=lambda e: (e["t"], "on" in e))
    with tempfile.TemporaryDirectory() as d:  # its own folder: runs in parallel must not share files
        json.dump({"patch": p, "events": ev, "length": max(n[1] for n in notes) + tail}, open(d + "/a.json", "w"))
        r = subprocess.run([build, d + "/a.json", "--out", d + "/a.wav"], capture_output=True, text=True)
        assert r.returncode == 0, r.stderr + r.stdout
        return load(d + "/a.wav")


def track(x):
    """Per frame: pitch in Hz (0 unvoiced), level in dB, and 2-5 kHz against 150-1200 Hz in dB."""
    import pyworld as pw
    x = np.ascontiguousarray(x, dtype=float)
    f, t = pw.harvest(x, SR, f0_floor=70, f0_ceil=1100); f = pw.stonemask(x, f, t, SR)
    P = pw.cheaptrick(x, f, t, SR); hz = np.linspace(0, SR / 2, P.shape[1])
    band = lambda a, b: 10 * np.log10(P[:, (hz > a) & (hz < b)].sum(1) + 1e-16)
    return f, gaussian_filter1d(10 * np.log10(P.sum(1) + 1e-16), 1.5), band(2000, 5000) - band(150, 1200)


def mel_db(x, bands=40, lo=80., hi=12000., n=1024):
    """Level in dB per 5 ms and mel band."""
    hop = int(.005 * SR); w = np.hanning(n); f = np.fft.rfftfreq(n, 1 / SR)
    X = np.stack([np.abs(np.fft.rfft(w * x[i:i + n])) ** 2 for i in range(0, len(x) - n, hop)])
    m = lambda h: 1127 * np.log(1 + h / 700); e = np.linspace(m(lo), m(hi), bands + 2); c = m(f)
    B = np.maximum(0, np.minimum((c[:, None] - e[:-2]) / (e[1:-1] - e[:-2]), (e[2:] - c[:, None]) / (e[2:] - e[1:-1])))
    return 10 * np.log10(X @ B + 1e-9), 700 * (np.exp(e[1:-1] / 1127) - 1)
