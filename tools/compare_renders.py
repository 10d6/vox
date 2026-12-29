#!/usr/bin/env python3
"""Is the sound unchanged? Renders every scenario in tests/ with two builds and compares them.

    python3 tools/compare_renders.py <old vox_render> build/vox_render

For changes that shouldn't be heard: a kit update, a refactor, a speed-up. Keep a copy of vox_render from
before. "identical" means bit for bit. Needs numpy and soundfile.
"""
import glob, os, subprocess, sys, tempfile

import numpy as np, soundfile as sf

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
tmp, changed = tempfile.mkdtemp(), 0
for t in sorted(glob.glob(f"{root}/tests/*.json")):
    x = []
    for i, b in enumerate(sys.argv[1:3]):
        r = subprocess.run([os.path.abspath(b), t, "--out", f"{tmp}/{i}.wav"], capture_output=True, text=True, cwd=root)
        x.append(sf.read(f"{tmp}/{i}.wav")[0] if r.returncode == 0 else None)
    name = os.path.basename(t)[:-5]
    if x[0] is None or x[1] is None: print(f"{name:26} doesn't render"); changed += 1; continue
    if x[0].shape == x[1].shape and (x[0] == x[1]).all(): print(f"{name:26} identical"); continue
    n = min(len(x[0]), len(x[1])); d = np.sqrt(np.mean((x[0][:n] - x[1][:n]) ** 2) / (np.mean(x[0] ** 2) + 1e-20))
    print(f"{name:26} differs by {20 * np.log10(d + 1e-15):.1f} dB re the signal"); changed += 1
print(f"{changed} changed"); sys.exit(1 if changed else 0)
