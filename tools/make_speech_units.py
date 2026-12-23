#!/usr/bin/env python3
"""Measured speech transitions -> src/dsp/speech_units_data.h (docs/speech-edges.md).

    python3 tools/make_speech_units.py aligned.pkl lf200.txt

aligned.pkl: utterances of one Hi-Fi TTS speaker (CC BY 4.0) with phone alignments, and which
transitions each may supply (tools/intelligibility/align.py). lf200.txt: harmonic amplitudes of
Vox's glottal source at Rd 1.1 and 200 Hz, so that a unit's voiced filter times that source gives the
speech's spectrum. For each transition the candidate nearest to all the others is kept (medoid).
"""
import collections, os, pickle, re, sys
import numpy as np, pyworld as pw

FP, B, LO, HI = 5.0, 48, 60.0, 16000.0
VOW = "AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW".split()
DIPH = {"AW", "AY", "EY", "OW", "OY"}
STOPS = set("P T K B D G CH JH".split())
mel = lambda h: 1127 * np.log(1 + h / 700)
CENT = 700 * (np.exp((mel(LO) + np.arange(B) / (B - 1) * (mel(HI) - mel(LO))) / 1127) - 1)
bare = lambda p: re.sub(r"\d", "", p)

data = pickle.load(open(sys.argv[1], "rb"))
lf = np.loadtxt(sys.argv[2])


def bands(P, sr):
    """Mean power in each band (triangles between neighbouring centres) of a spectrum per frame."""
    f = np.arange(P.shape[1]) * sr / 2 / (P.shape[1] - 1)
    pos = np.clip((mel(np.maximum(f, 1)) - mel(LO)) / (mel(HI) - mel(LO)) * (B - 1), 0, B - 1)
    i = np.minimum(pos.astype(int), B - 2); w = np.zeros((P.shape[1], B))
    use = (f >= LO) & (f <= HI)
    w[np.arange(len(f)), i] += (1 - (pos - i)) * use; w[np.arange(len(f)), i + 1] += (pos - i) * use
    s = w.sum(0); out = P @ w / np.maximum(s, 1e-9)
    for b in np.where(s < 0.8)[0]:
        out[:, b] = [np.interp(CENT[b], f, q) for q in P]
    return out


def vowel_db(v):
    keep = (CENT >= 200) & (CENT <= 5000); w = np.where(CENT < 300, 1, (300 / CENT) ** 2) * CENT
    return 10 * np.log10((10 ** (v / 10) * w * keep).sum())


def candidate(u, kind, t, k, strict=True):
    ph = [bare(p) for p in u["phones"][k]]; seg = u["seg"]; vi = [i for i, p in enumerate(ph) if p in VOW]
    v = vi[0] if kind == "O" else vi[-1]
    (a, z), sv = seg[k, v]
    a, z = a / 100, z / 100
    if z - a < (0.07 if strict else 0.04): return None
    cons = range(0, v) if kind == "O" else range(v + 1, len(ph))
    lp = np.mean([seg[k, i][1] for i in list(cons) + [v]])
    if min([seg[k, i][1] for i in list(cons) + [v]]) < -2.5: return None
    nuc = t[1] if kind == "O" else t[0]
    if kind == "O":
        s = seg[k, 0][0][0] / 100; e = z
        if ph[0] in STOPS: s = max(s, seg[k, 0][0][1] / 100 - 0.10)
        s -= 0.01
    else:
        s = a; e = (seg[k, len(ph) - 1][0][1] / 100 + 0.03) if len(ph) > v + 1 else z
    sr = u["sr"]; x = u["x"].astype(float); i0 = max(0, int((s - 0.12) * sr)); x = x[i0:int((e + 0.12) * sr)]
    if len(x) < 0.2 * sr: return None
    f0, tm = pw.harvest(x, sr, f0_floor=90, f0_ceil=450, frame_period=FP)
    sp = pw.cheaptrick(x, f0, tm, sr); ap = pw.d4c(x, f0, tm, sr)
    fr = lambda sec: int(round((sec - i0 / sr) * 1000 / FP))
    va, vz = fr(a), min(fr(z), len(f0) - 1)
    vf = f0[va:vz]
    if (vf > 0).mean() < (0.85 if strict else 0.7): return None  # creaky or whispered
    lo, hi = ((0.3, 0.45) if nuc in DIPH else (0.35, 0.65)) if kind == "O" else ((0.15, 0.35) if nuc in DIPH else (0.35, 0.65))
    L = np.log(sp + 1e-16); fl = np.r_[0, np.sqrt(((L[1:] - L[:-1]) ** 2).mean(1))]; fl = np.convolve(fl, np.ones(5) / 5, "same")
    ja, jz = int(va + lo * (vz - va)), max(int(va + lo * (vz - va)) + 1, int(va + hi * (vz - va)))
    ok = [j for j in range(ja, jz) if f0[j] > 0]
    if not ok: return None
    j = min(ok, key=lambda q: fl[q])
    A = np.clip(ap ** 2, 0, 1)
    per, noi = sp * (1 - A), sp * A
    per[f0 <= 0] = 0
    # voiced filter: speech's harmonic power (a pulse train of height sqrt(T0)) over the source's
    src = np.interp(CENT, lf[:, 0], 20 * np.log10(lf[:, 1]) - 3.01)
    T0 = sr / np.where(f0 > 0, f0, 200)
    V = 10 * np.log10(bands(per, sr) * (2 / T0)[:, None] + 1e-14) - src
    N = 10 * np.log10(bands(noi, sr) + 1e-14)
    V[f0 <= 0] = -200
    i1, i2 = (max(0, fr(s)), j + 1) if kind == "O" else (j, min(len(f0), fr(e)))
    jv = V[max(0, j - 1):j + 2].mean(0); lev = vowel_db(jv)
    V, N = V[i1:i2] - lev, N[i1:i2] - lev
    if len(V) < 6 or len(V) > 110: return None
    tot = 10 * np.log10(10 ** ((V + src) / 10) + 10 ** (N / 10) + 1e-9)
    f = np.maximum(tot - tot.max(), -60)
    return dict(V=V, N=N, f=f[:, 4:], lp=lp, join=jv - lev, pause=(u["before"][k] if kind == "O" else u["after"][k]) or 0, word=u["words"][k])


def dtw(a, b):
    D = np.sqrt(((a[:, None] - b[None]) ** 2).mean(2)); n, m = D.shape
    C = np.full((n + 1, m + 1), 1e9); C[0, 0] = 0
    for i in range(n):
        for k in range(m): C[i + 1, k + 1] = D[i, k] + min(C[i, k], C[i, k + 1], C[i + 1, k])
    return C[n, m] / (n + m)


def main():
    groups = collections.defaultdict(list)
    for u in data:
        for kind, t, k, test in u["want"]:
            if kind == "C" and not t[1] and t[0] not in DIPH: continue
            groups[kind, t].append((test, u, k))
    units = []
    for (kind, t), L in sorted(groups.items()):
        clean = [x for x in L if not x[0]]  # words outside the rhyme test first
        for pool, strict in ((clean, True), (clean, False), (L, True), (L, False)):
            C = [c for c in (candidate(u, kind, t, k, strict) for _, u, k in pool) if c]
            if kind == "C" and t[1] and sum(c["pause"] >= 5 for c in C) >= 3: C = [c for c in C if c["pause"] >= 5]
            if C: break
        if not C: print("no usable candidate:", kind, t); continue
        n = len(C); d = np.zeros((n, n))
        for i in range(n):
            for k in range(i): d[i, k] = d[k, i] = dtw(C[i]["f"], C[k]["f"])
        med = np.median([len(c["V"]) for c in C])
        cost = [d[i].sum() / max(1, n - 1) - 1.0 * C[i]["lp"] + 6 * max(0, 1 - len(C[i]["V"]) / med) for i in range(n)]
        c = C[int(np.argmin(cost))]; units.append((kind, t, c))
        print(kind, t, f"{n} candidates, from '{c['word']}', {len(c['V']) * 5} ms")
    q = lambda x: np.clip(np.round((x + 100) * 2), 0, 255).astype(int)
    out = open(os.path.join(os.path.dirname(__file__), "..", "src/dsp/speech_units_data.h"), "w")
    w = out.write
    w('// speech_units_data.h — generated by tools/make_speech_units.py: do not edit. Measured speech transitions\n'
      '// (docs/speech-edges.md) from Hi-Fi TTS (Bakhturina et al. 2021), speaker 8051, CC BY 4.0: spectra measured\n'
      '// from the recordings, changed from the original (see NOTICE.md).\n'
      '#pragma once\n#include <cstdint>\n\nnamespace vox::units {\n'
      'struct Unit { bool onset; const char* nucleus; const char* cons[4]; uint8_t nCons; uint16_t frames; float vowelDb; uint32_t at; };\n'
      f'constexpr int kUnitBands = {B};\nconstexpr int kUnitCount = {len(units)};\n\n')
    w('inline constexpr Unit kUnits[kUnitCount] = {\n')
    at = 0
    for kind, t, c in units:
        cons, nuc = (t if kind == "O" else (t[1], t[0]))
        cs = ", ".join([f'"{x}"' for x in cons] + ["nullptr"] * (4 - len(cons)))
        w(f'    {{{"true" if kind == "O" else "false"}, "{nuc}", {{{cs}}}, {len(cons)}, {len(c["V"])}, 0.f, {at}u}},  // {c["word"]}\n')
        at += len(c["V"]) * 2 * B
    w('};\ninline constexpr uint8_t kData[] = {\n')
    for kind, t, c in units:
        for row in np.concatenate([q(c["V"]), q(c["N"])], 1): w(",".join(map(str, row)) + ",\n")
    w('};\n}  // namespace vox::units\n'); out.close()
    print(len(units), "units,", at // 1024, "KB")


main()
