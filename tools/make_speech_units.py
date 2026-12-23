#!/usr/bin/env python3
"""Measured speech transitions -> src/dsp/speech_units_data.h (docs/speech-edges.md).

    python3 tools/make_speech_units.py aligned.pkl lf200.txt

aligned.pkl: utterances of one Hi-Fi TTS speaker (CC BY 4.0) with phone alignments, and which
transitions each may supply (tools/intelligibility/align.py: the 700 commonest onset+vowel and
vowel+ending types, about 98 % of running speech). lf200.txt: harmonic amplitudes of
Vox's glottal source at Rd 1.1 and 200 Hz, so that a unit's voiced filter times that source gives the
speech's spectrum. For each transition the candidate nearest to all the others is kept (medoid), but
endings also need an audible release: ordinary speech swallows its final stops, and it fades towards a
word's end where a singer holds the vowel at full level. So each final consonant's peak, as Vox will play
it, is set to TARGET under the held vowel (lifted by at most MAX_LIFT).
"""
import collections, multiprocessing, os, pickle, re, sys
import numpy as np, pyworld as pw

FP, B, LO, HI = 5.0, 48, 60.0, 16000.0
TARGET = dict(S=-7, Z=-8, SH=-6, ZH=-8, CH=-7, JH=-8, T=-9, K=-9, P=-11, D=-10, G=-10, B=-10,
              F=-14, TH=-15, V=-10, DH=-11, M=-4, N=-4, NG=-4, L=-3, R=-3)  # dB [T]
MAX_LIFT = 21.0
VOICELESS = set("P T K F TH S SH CH HH".split())
VOW = "AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW".split()
DIPH = {"AW", "AY", "EY", "OW", "OY"}
STOPS = set("P T K B D G CH JH".split())
mel = lambda h: 1127 * np.log(1 + h / 700)
CENT = 700 * (np.exp((mel(LO) + np.arange(B) / (B - 1) * (mel(HI) - mel(LO))) / 1127) - 1)
bare = lambda p: re.sub(r"\d", "", p)

data = pickle.load(open(sys.argv[1], "rb"))  # (read before the workers fork, so they share it)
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


def played_db(V, N):
    """Level of each frame as Vox plays it: the voiced filter at the speaker's pitch with Vox's source, plus noise."""
    h = 205.0 * np.arange(1, 25); x = np.clip((mel(h) - mel(LO)) / (mel(HI) - mel(LO)) * (B - 1), 0, B - 1)
    a = np.interp(h, lf[:, 0], 20 * np.log10(lf[:, 1]) - 3.01)
    f = np.arange(0, 22000, 50.0); y = np.clip((mel(np.maximum(f, 1)) - mel(LO)) / (mel(HI) - mel(LO)) * (B - 1), 0, B - 1)
    v = np.array([(10 ** ((np.interp(x, np.arange(B), q) + a) / 10)).sum() for q in V])
    n = np.array([(10 ** (np.interp(y, np.arange(B), q) / 10)).mean() for q in N])
    return 10 * np.log10(v + n + 1e-14)


def vowel_db(v):
    keep = (CENT >= 200) & (CENT <= 5000); w = np.where(CENT < 300, 1, (300 / CENT) ** 2) * CENT
    return 10 * np.log10((10 ** (v / 10) * w * keep).sum())


def candidate(u, kind, t, k, vi, a0, e0, strict=True):
    """One unit from word k of an utterance: phones a0..e0 of it, whose vowel is phone vi."""
    ph = [bare(p) for p in u["phones"][k]]; seg = u["seg"]
    nuc = t[1] if kind == "O" else t[0]
    (a, z), sv = seg[k, vi]
    a, z = a / 100, z / 100
    shortest = 0.03 if nuc == "AX" else 0.07 if strict else 0.04
    if z - a < shortest: return None
    cons = list(range(a0, vi)) if kind == "O" else list(range(vi + 1, e0))
    lps = [seg[k, i][1] for i in cons + [vi]]
    lp = np.mean(lps)
    if min(lps) < (-2.5 if strict else -4): return None
    pause = (u["after"][k] if kind == "C" and e0 == len(ph) else 0) or 0
    if kind == "O":
        s = seg[k, a0][0][0] / 100; e = z
        if ph[a0] in STOPS: s = max(s, seg[k, a0][0][1] / 100 - 0.10)
        s -= 0.01
    else:
        s = a; e = z
        if cons: e = seg[k, e0 - 1][0][1] / 100 + (0.06 if pause and ph[e0 - 1] in STOPS else 0.03 if pause else 0)
    sr = u["sr"]; x = u["x"].astype(float) / 32767; i0 = max(0, int((s - 0.12) * sr)); x = x[i0:int((e + 0.12) * sr)]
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
    # voiceless consonants are noise only: pitch tracking spills a little voicing into them
    for i in cons:
        if ph[i] not in VOICELESS: continue
        c0, c1 = fr(seg[k, i][0][0] / 100) + 1, fr(seg[k, i][0][1] / 100) - 1
        if i == cons[-1] and kind == "C" and e0 == len(ph): c1 = len(V)
        c0, c1 = max(0, c0), min(len(V), c1)
        if ph[i] in STOPS and c1 - c0 > 4:  # only after the closure's quietest point: before it the vowel is still ending
            c0 += int(np.argmin(sp[c0:c1 - 3].sum(1)))
        elif kind == "C": c0 += 2
        if c1 > c0: N[c0:c1] = 10 * np.log10(bands(sp[c0:c1], sr) + 1e-14); V[c0:c1] = -200
    i1, i2 = (max(0, fr(s)), j + 1) if kind == "O" else (j, min(len(f0), fr(e)))
    jv = V[max(0, j - 1):j + 2].mean(0); lev = vowel_db(jv)
    V, N = V[i1:i2] - lev, N[i1:i2] - lev
    # power under the vowel's, and the lift of each final consonant to its target
    pw_ = played_db(V, N) - played_db(jv[None] - lev, np.full((1, B), -200.0))[0]
    release = 0.0; last = len(V)
    if kind == "C" and cons:
        lift = np.zeros(len(V))
        for i in cons:
            c0, c1 = fr(seg[k, i][0][0] / 100) - i1, fr(seg[k, i][0][1] / 100) - i1
            if i == cons[-1]: c1 = len(V)
            c0, c1 = max(0, c0), min(len(V), c1)
            if i == cons[-1]: last = c0
            if c1 - c0 < 2: continue
            y = pw_[c0:c1]; at = 0
            if ph[i] in STOPS:  # after the closure's quietest point
                at = int(np.argmin(y[:max(1, len(y) - 2)])); 
            pk = y[at:].max()
            if ph[i] in TARGET:
                g = np.clip(TARGET[ph[i]] - pk, -MAX_LIFT if ph[i] in STOPS | {"S", "Z", "SH", "ZH"} else 0, MAX_LIFT); lift[c0 + at:c1] = g
                if i == cons[-1] or ph[i] not in ("M", "N", "NG", "L", "R"): release += min(0, pk + g - TARGET[ph[i]])
        lift = np.convolve(np.pad(lift, 1, "edge"), [0.25, 0.5, 0.25], "valid")
        V, N = V + lift[:, None], N + lift[:, None]; pw_ = pw_ + lift
        live = np.where(pw_ > -38)[0]
        if len(live): n = min(len(V), live[-1] + 3); V, N, pw_ = V[:n], N[:n], pw_[:n]
    if len(V) < 6 or len(V) > 110: return None
    tot = 10 * np.log10(10 ** ((V + src) / 10) + 10 ** (N / 10) + 1e-9)
    f = np.maximum(tot - tot.max(), -60)
    return dict(V=V, N=N, f=f[:, 4:], lp=lp, join=jv - lev, pause=pause, release=release, last=last, word=u["words"][k])


def dtw(a, b):
    D = np.sqrt(((a[:, None] - b[None]) ** 2).mean(2)); n, m = D.shape
    C = np.full((n + 1, m + 1), 1e9); C[0, 0] = 0
    for i in range(n):
        for k in range(m): C[i + 1, k + 1] = D[i, k] + min(C[i, k], C[i, k + 1], C[i + 1, k])
    return C[n, m] / (n + m)


def voice_endings(units):
    """Final voiced consonants, voiced. Before a pause speakers let the voice die in them ("found" ends
    nearly as "fount"); singers keep it going and let a stop go into a short, soft vowel. The closure
    and release of a final /b d g/ come from the same speaker's onset, before a schwa."""
    onset = {t: c for k, t, c in units if k == "O"}
    for kind, t, c in units:
        if kind != "C" or not t[1]: continue
        V, N, n, end = c["V"], c["N"], len(c["V"]), t[1][-1]
        lev = lambda v, x: played_db(v, x) - played_db(c["join"][None], np.full((1, B), -200.0))[0]
        if end in ("Z", "V", "DH"):
            i0, i1 = c["last"], c["last"] + int(0.65 * (n - c["last"]))
            for i in range(max(1, i0), i1):
                if V[i].max() < -90: V[i] = V[i - 1] - 0.4
        if end not in ("B", "D", "G"): continue
        best = None  # the onset with room for a full release, the neutral vowels first
        for v in ("AX", "AH", "IH", "EH"):
            o = onset.get(((end,), v))
            if o is None: continue
            ol = played_db(o["V"], o["N"]) - played_db(o["join"][None], np.full((1, B), -200.0))[0]
            low = np.where(ol[:max(3, int(len(ol) * 0.8))] < -11)[0]; r = int(low.max()) + 1 if len(low) else 3
            if best is None or min(12, len(ol) - r) > min(12, len(best[1]) - best[2]): best = (o, ol, r)
        if best is None: continue
        o, ol, r = best; ov, on = o["V"], o["N"]
        l = lev(V, N); q = next((i for i in range(min(c["last"] + 1, n), n) if l[i] < -14), min(c["last"] + 3, n))
        a = max(0, r - 8); shut_v, shut_n = ov[a:r].copy(), on[a:r].copy()
        shut_v += np.clip(-21 - (ol[a:r]), -14, 12)[:, None]  # the voice bar
        k = min(14, len(ov) - r); g = TARGET[end] - ol[r:r + k].max() - np.r_[np.zeros(3), np.linspace(0, 24, max(1, k - 3))][:k]
        c["V"] = np.concatenate([V[:q], shut_v, ov[r:r + k] + g[:, None]]); c["N"] = np.concatenate([N[:q], shut_n, on[r:r + k] + g[:, None]])
        c["release"] = 0.0


def choose(job):
    (kind, t), L = job
    clean = [x for x in L if not x[0]]  # words outside the rhyme test first
    for pool, strict in ((clean, True), (clean, False), (L, True), (L, False)):
        C = [c for c in (candidate(u, kind, t, *at, strict) for _, u, at in pool) if c]
        if kind == "C" and t[1] and sum(c["pause"] >= 5 for c in C) >= 3: C = [c for c in C if c["pause"] >= 5]
        if C: break
    if not C: return None
    n = len(C); d = np.zeros((n, n))
    for i in range(n):
        for k in range(i): d[i, k] = d[k, i] = dtw(C[i]["f"], C[k]["f"])
    med = np.median([len(c["V"]) for c in C])
    cost = [d[i].sum() / max(1, n - 1) - 1.0 * C[i]["lp"] + 6 * max(0, 1 - len(C[i]["V"]) / med) - 0.5 * C[i]["release"] for i in range(n)]
    c = C[int(np.argmin(cost))]; c["n"] = n; del c["f"]
    return c


def main():
    groups = collections.defaultdict(list)
    for u in data:
        for kind, t, k, test, a, v, e in u["want"]: groups[kind, t].append((test, u, (k, v, a, e)))
    units = []; jobs = sorted(groups.items())
    with multiprocessing.Pool() as pool:
        for ((kind, t), _), c in zip(jobs, pool.imap(choose, jobs, chunksize=4)):
            if not c: print("no usable candidate:", kind, t); continue
            units.append((kind, t, c))
            print(kind, t, f"{c['n']} candidates, from '{c['word']}', {len(c['V']) * 5} ms, release {c['release']:.0f}", flush=True)
    pickle.dump(units, open("units_raw.pkl", "wb"))
    write(units)


def write(units):
    voice_endings(units)
    # an ending whose last consonant stays swallowed gives way to the same consonants after another vowel
    best = collections.defaultdict(lambda: -99.0)
    for kind, t, c in units:
        if kind == "C": best[t[1]] = max(best[t[1]], c["release"])
    weak = [(k, t) for k, t, c in units if k == "C" and c["release"] < -6 and best[t[1]] > -3]
    print("swallowed, left to the nearest vowel:", weak)
    units = [u for u in units if (u[0], u[1]) not in weak]
    q = lambda x: np.clip(np.round((x + 100) * 2), 0, 255).astype(int)
    out = open(os.path.join(os.path.dirname(__file__), "..", "src/dsp/speech_units_data.h"), "w")
    w = out.write
    w('// speech_units_data.h — generated by tools/make_speech_units.py: do not edit. Measured speech transitions\n'
      '// (docs/speech-edges.md) from Hi-Fi TTS (Bakhturina et al. 2021), speaker 8051, CC BY 4.0: spectra measured\n'
      '// from the recordings, changed from the original (see NOTICE.md).\n'
      '#pragma once\n#include <cstdint>\n\nnamespace vox::units {\n'
      'struct Unit { bool onset; const char* nucleus; const char* cons[4]; uint8_t nCons; uint16_t frames; float vowelDb; uint32_t at; };\n'
      f'constexpr int kUnitBands = {B}, kUnitNoiseBands = {B // 2};\nconstexpr int kUnitCount = {len(units)};\n\n')
    w('inline constexpr Unit kUnits[kUnitCount] = {\n')
    at = 0
    for kind, t, c in units:
        cons, nuc = (t if kind == "O" else (t[1], t[0]))
        cs = ", ".join([f'"{x}"' for x in cons] + ["nullptr"] * (4 - len(cons)))
        w(f'    {{{"true" if kind == "O" else "false"}, "{nuc}", {{{cs}}}, {len(cons)}, {len(c["V"])}, 0.f, {at}u}},  // {c["word"]}\n')
        at += len(c["V"]) * (B + B // 2)
    w('};\ninline constexpr uint8_t kData[] = {\n')
    for kind, t, c in units:
        for row in np.concatenate([q(c["V"]), q(np.maximum(c["N"][:, 0::2], c["N"][:, 1::2]))], 1): w(",".join(map(str, row)) + ",\n")
    w('};\n}  // namespace vox::units\n'); out.close()
    print(len(units), "units,", at // 1024, "KB")


if __name__ == "__main__":
    # with units_raw.pkl from an earlier run as a third argument, only the last steps are redone
    write(pickle.load(open(sys.argv[3], "rb"))) if len(sys.argv) > 3 else main()
