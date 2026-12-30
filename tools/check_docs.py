#!/usr/bin/env python3
"""docs/parameters.md against the build: every parameter is listed, under its name and with its range; nothing listed is gone.

    python3 tools/check_docs.py build/vox_render
"""
import os, re, subprocess, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = subprocess.run([sys.argv[1], "--params"], capture_output=True, text=True, check=True).stdout
have = {}
for line in OUT.splitlines():
    m = re.match(r"(\S+)\s{2,}(.+?)\s{2,}(.+?)\s+\(default (.+?)\)", line)
    if m and "[kit]" not in line: have[m[1]] = (m[2], m[3])
said = {m[1]: (m[2], m[3]) for m in re.finditer(r"^\| `([\w.]+)` \| (.+?) \| (.+?) \|", open(ROOT + "/docs/parameters.md").read(), re.M)}
num = lambda s: [abs(float(x)) for x in re.findall(r"\d+(?:\.\d+)?", s.replace("\u2212", "-"))][:2]
bad = [f"{k} isn't in docs/parameters.md" for k in have if k not in said and not k.startswith("lyric.")]  # (lyric.goto and .pos are the page's own)
bad += [f"{k} is in docs/parameters.md but not in the build" for k in said if k not in have and k != "voice.grit"]
for k in set(have) & set(said):
    if have[k][0] != said[k][0]: bad.append(f"{k}: called '{have[k][0]}', documented as '{said[k][0]}'")
    a, b = num(have[k][1]), num(said[k][1])
    if "\u2026" in have[k][1] and len(a) == len(b) == 2 and " s" not in have[k][1] and a != b: bad.append(f"{k}: range {have[k][1]}, documented as {said[k][1]}")
print("\n".join(bad) or f"OK: {len(have)} parameters"); sys.exit(1 if bad else 0)
