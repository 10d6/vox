#!/usr/bin/env python3
"""A listening clip for the owner: one phrase on several builds or settings, one after the other at the same loudness.

    python3 tools/make_clips.py "Onset - breathy, middle, hard.mp3" apart build/vox_render onset.type=-1 onset.type=0 onset.type=1
    python3 tools/make_clips.py "Slurs - before, now.mp3" slurs /tmp/old_vox_render build/vox_render
    python3 tools/make_clips.py "Belt.mp3" "64:.5 67:.5 -:.3 72:1.2:120" build/vox_render preset=singer-male-2,transpose=-12

Phrase: apart, slurs, fast, or notes as key:seconds[:velocity] (- is a rest; notes without one between them are slurred).
Then builds, and settings (comma-separated); each build plays each group. It prints the peak and the sharpest corner of each
part: a part far from the others has a fault, so look before sending it. Needs ffmpeg for mp3.
"""
import os, subprocess, sys, tempfile

import numpy as np, soundfile as sf
from singing_lib import SR, render

PHRASES = {"apart": "64:.6:85 -:.15 67:.6:85 -:.15 69:.6:85 -:.15 67:1.4:85", "slurs": "64:.7 67:.5 69:1 67:.5 64:.5 62:.9 64:.4 67:.4 72:1.2 71:.5 67:1.4",
           "fast": "67:.8 69:.12 72:.12 74:.12 76:.12 74:.12 72:.12 69:.12 67:.12 64:.12 62:.12 60:.5 62:.12 64:.12 67:.12 69:.12 67:.12 64:.12 62:.12 60:1.3"}


def notes(text, up):
    out, t = [], .1; items = [q.split(":") for q in text.split()]
    for i, q in enumerate(items):
        d = float(q[1]); tied = i + 1 < len(items) and items[i + 1][0] != "-"
        if q[0] != "-": out.append((t, t + d + (.03 if tied else 0), int(q[0]) + up, int(q[2]) if len(q) > 2 else 95))
        t += d
    return out


if __name__ == "__main__":
    out, phrase, *rest = sys.argv[1:]
    builds = [a for a in rest if "=" not in a]; groups = [dict(kv.split("=") for kv in a.split(",")) for a in rest if "=" in a] or [{}]
    parts = []
    for b in builds:
        for g in groups:
            g = dict(g); preset, up = g.pop("preset", "singer-female-1"), int(g.pop("transpose", 0))
            x = render(b, notes(PHRASES.get(phrase, phrase), up), preset, **{k: float(v) for k, v in g.items()})
            a = np.abs(x); x = x / np.sqrt(np.mean(x[a > .02 * a.max()] ** 2)) * .09; d = np.abs(np.diff(x, 2))
            print(f"{os.path.basename(b)} {preset} {g or ''}: peak {np.abs(x).max():.2f}, sharpest corner {d.max() / np.percentile(d[np.abs(x[2:]) > 1e-3], 99.5):.1f}")
            parts += [x, np.zeros(SR // 2)]
    z = np.concatenate(parts); z *= min(1, .95 / np.abs(z).max())
    with tempfile.TemporaryDirectory() as t:
        sf.write(t + "/z.wav", z, SR); subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", t + "/z.wav", "-b:a", "256k", out], check=True)
