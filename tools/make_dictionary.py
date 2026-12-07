"""Write the CMU Pronouncing Dictionary into ui/custom.js's data block (between // @@DICT-BEGIN
and // @@DICT-END).

Usage: python3 -I tools/make_dictionary.py <cmudict checkout> ui/custom.js

cmudict: https://github.com/cmusphinx/cmudict (2-clause BSD, Carnegie Mellon University; the
notice is in NOTICE.md and must travel with every copy). First pronunciation of each word, words
of letters and apostrophes only. Encoding: words sorted, each line = chr(48 + letters shared with
the previous word) + the rest of the word + "|" + one character per phoneme (chr(33 + index into
CMU_SYMBOLS)).
"""
import json, os, re, subprocess, sys

src, out = sys.argv[1], sys.argv[2]
entries = {}
for line in open(os.path.join(src, "cmudict.dict"), encoding="utf-8"):
    line = line.split("#")[0].strip()
    if not line:
        continue
    w, *ph = line.split()
    if re.search(r"\(\d+\)$", w) or not re.fullmatch(r"[a-z']+", w):
        continue
    entries.setdefault(w, ph)
symbols = sorted({p for ph in entries.values() for p in ph})
code = {s: chr(0x21 + i) for i, s in enumerate(symbols)}
lines, prev = [], ""
for w in sorted(entries):
    k = 0
    while k < min(len(w), len(prev), 40) and w[k] == prev[k]:
        k += 1
    lines.append(chr(0x30 + k) + w[k:] + "|" + "".join(code[p] for p in entries[w]))
    prev = w
try:
    commit = subprocess.check_output(["git", "-C", src, "rev-parse", "--short", "HEAD"], text=True).strip()
except Exception:
    commit = "unknown"

notice = "".join("// " + l if l.strip() else "//\n" for l in open(os.path.join(src, "LICENSE"), encoding="utf-8"))
block = (f"// @@DICT-BEGIN\n// CMU Pronouncing Dictionary (cmusphinx/cmudict @ {commit}), first pronunciations of\n"
         f"// {len(entries)} words, re-encoded by tools/make_dictionary.py (do not edit). Its licence (2-clause BSD), which\n"
         f"// must stay with every copy of this data:\n//\n{notice}"
         f"const CMU_SYMBOLS = {json.dumps(symbols)};\n"
         f"const CMU_DATA = {json.dumps(chr(10).join(lines))};\n// @@DICT-END")
js = open(out, encoding="utf-8").read()
a, b = js.index("// @@DICT-BEGIN"), js.index("// @@DICT-END") + len("// @@DICT-END")
open(out, "w", encoding="utf-8").write(js[:a] + block + js[b:])
print(f"wrote {len(entries)} words ({len(block) // 1024} KB) into {out}")
