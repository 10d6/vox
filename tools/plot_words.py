#!/usr/bin/env python3
"""Spectrograms of the same words in several recordings or builds, side by side: the quickest way to see
what is wrong with a consonant (docs/lessons.md). Look for formants that move, and for a stop's silent
gap and burst.

    python3 tools/plot_words.py out.png "L AO1 S T,B AH1 T" build/vox_render <other vox_render or .wav> ...

Each argument is a row: a vox_render sings the words; a .wav is drawn as it is. Needs matplotlib too.
"""
import json, os, subprocess, sys, tempfile

import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt, numpy as np, soundfile as sf
from scipy.signal import resample_poly

out, words, rows = sys.argv[1], sys.argv[2].split(","), sys.argv[3:]
fig, ax = plt.subplots(len(rows), len(words), figsize=(3.6 * len(words), 3 * len(rows)), squeeze=False)
tmp = tempfile.mkdtemp()
for r, src in enumerate(rows):
    for c, p in enumerate(words):
        if src.endswith(".wav"):
            if c: ax[r][c].axis("off"); continue
            x, sr = sf.read(src)
        else:
            json.dump({"patch": {"format": 1, "synth": "vox", "name": "w", "params": {"lyric.on": 1}, "custom": {"lyric": {"text": "x", "syllables": [{"p": p, "t": "x"}]}}},
                       "length": 1.3, "events": [{"t": 0.05, "on": 57, "vel": 90}, {"t": 0.6, "off": 57}]}, open(f"{tmp}/w.json", "w"))
            subprocess.run([os.path.abspath(src), f"{tmp}/w.json", "--out", f"{tmp}/w.wav"], check=True, capture_output=True)
            x, sr = sf.read(f"{tmp}/w.wav")
        x = x.mean(1) if x.ndim > 1 else x
        g = np.gcd(sr, 16000); x = resample_poly(x, 16000 // g, sr // g); x = x / np.abs(x).max()
        ax[r][c].specgram(x + 1e-6 * np.random.randn(len(x)), NFFT=256, Fs=16000, noverlap=208, cmap="magma", vmin=-125, vmax=-35)
        ax[r][c].set_title(f"{os.path.basename(src)}: {p}", fontsize=8)
plt.tight_layout(); plt.savefig(out, dpi=70)
