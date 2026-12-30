#!/usr/bin/env python3
"""Real singers' vowels as a rule -> src/dsp/singer_tones_data.h (docs/singer-tones.md).

    python3 tools/make_singer_tones.py VocalSet/FULL lf200.txt > src/dsp/singer_tones_data.h

From VocalSet (Wilkins et al. 2018, CC BY 4.0): each singer's slow scales and arpeggios on a, e, i, o, u.
For each vowel, the spectrum (as Vox plays it: a voiced filter for its glottal source, and noise) is
fitted as a smooth function of the pitch, plus a slope with loudness and a part tied to the vibrato's
cycle. lf200.txt is from tools/lf_spectrum.cpp.
"""
import glob, multiprocessing, re, sys
import numpy as np, pyworld as pw, soundfile as sf
from scipy.ndimage import gaussian_filter1d as gf, median_filter
from scipy.signal import butter, resample_poly, sosfiltfilt

SINGERS = [("female6", "f6", "Female 1", 60, 78, 14.6), ("female1", "f1", "Female 2", 60, 78, 14.6), ("male1", "m1", "Male 1", 47, 65, 17.5),
           ("male4", "m4", "Male 2", 47, 65, 17.5), ("male11", "m11", "Male 3", 47, 65, 17.5)]
VOWELS, STEP, B, LO, HI = "aeiou", 2, 48, 60.0, 16000.0
TAKES = r"(c_slow_forte|f_slow_forte|c_slow_piano|f_slow_piano|vibrato|straight)"
KNOTS, WIDTH = np.arange(42, 88, 3.0), 2.6
mel = lambda h: 1127 * np.log(1 + h / 700)
CENT = 700 * (np.exp((mel(LO) + np.arange(B) / (B - 1) * (mel(HI) - mel(LO))) / 1127) - 1)
lf = np.loadtxt(sys.argv[2]); LF_DB = 20 * np.log10(lf[:, 1]) - 3.01  # at 200 Hz


def bands(P, sr):
    """The (already smooth) spectrum at each band's centre. A mean over the band would fill the valleys between resonances."""
    f = np.arange(P.shape[1]) * sr / 2 / (P.shape[1] - 1)
    return np.exp(np.stack([np.interp(CENT, f, q) for q in np.log(P + 1e-16)]))


def basis(p):
    b = np.exp(-0.5 * ((np.atleast_1d(p)[:, None] - KNOTS) / WIDTH) ** 2); return b / b.sum(1, keepdims=True)


def take(path):
    """Per 5 ms: slow pitch, vibrato and its rate (semitones), level, and both spectra under that level."""
    x, sr = sf.read(path); x = x.mean(1) if x.ndim > 1 else x
    if sr == 48000: x, sr = resample_poly(x, 147, 160), 44100
    f, t = pw.harvest(x, sr, f0_floor=70, f0_ceil=1000); f = pw.stonemask(x, f, t, sr); sp = pw.cheaptrick(x, f, t, sr); ap = pw.d4c(x, f, t, sr)
    fr = np.arange(sp.shape[1]) * sr / 2 / (sp.shape[1] - 1); l = gf(10 * np.log10(sp[:, (fr > 150) & (fr < 5000)].sum(1) + 1e-16), 2)
    g = (f > 0) & (l > np.percentile(l, 85) - 22)
    if g.sum() < 200: return None
    i = np.arange(len(f)); m = np.interp(i, i[g], 69 + 12 * np.log2(f[g] / 440)); g &= np.abs(m - median_filter(m, 61)) < 4
    m = np.interp(i, i[g], m[g]); slow = sosfiltfilt(butter(2, 2.8, fs=200, output="sos"), m); v = gf(m - slow, 1.5); dv = np.gradient(v) * 200 / (2 * np.pi * 5.5)
    g = g & (np.convolve(g, np.ones(9), "same") > 8.5); A = np.clip(ap ** 2, 0, 1); T0 = sr / np.where(f > 0, f, 200)
    V = 10 * np.log10(bands(sp * (1 - A), sr) * (2 / T0)[:, None] + 1e-14)
    # the source's spectrum goes with the harmonic's number, not its frequency
    V -= np.stack([np.interp(CENT * 200 / q, lf[:, 0], LF_DB) for q in np.where(f > 0, 440 * 2 ** ((slow - 69) / 12), 200)]); N = 10 * np.log10(bands(sp * A, sr) + 1e-14)
    ref = 10 * np.log10((sp[:, (fr > 150) & (fr < 5000)] * 1.0).sum(1) * 2 / T0 + 1e-14)[:, None]
    return [q[g] for q in (slow, v, dv, l, V - ref, N - ref)]


def fit(F, T, lam=3.0): return np.linalg.solve(F.T @ F + lam * np.eye(F.shape[1]), F.T @ T)


def main():
    pool = multiprocessing.Pool()
    out = []; stat = []
    for folder, who, label, lo, hi, length in SINGERS:
        D = {}
        for v in VOWELS:
            fs = [p for p in sorted(glob.glob(f"{sys.argv[1]}/{folder}/**/*.wav", recursive=True)) if re.fullmatch(rf"({who}_)?(scales|arpeggios)_{TAKES}_{v}\.wav", p.split("/")[-1].lower())]
            T = [t for t in pool.map(take, fs) if t]; D[v] = [np.concatenate([t[k] for t in T]) for k in range(6)]; stat.append(f"{label} {v}: {len(T)} takes, {len(D[v][0]) / 200:.0f} s")
        nodes = np.arange(lo, hi + 1, STEP); link = []; res = {}
        for v in VOWELS:
            s, vb, dv, l, V, N = D[v]; b = basis(s); lw = fit(b, l - l.mean()); rel = (l - l.mean() - b @ lw) / 10; rel = np.clip(rel, -1.5, 1.5)
            F = np.hstack([b, rel[:, None]]); mv, mn = V.mean(0), N.mean(0); wv, wn = fit(F, V - mv), fit(F, N - mn); bn = basis(nodes)
            res[v] = (bn @ wv[:-1] + mv, bn @ wn[:-1] + mn, wv[-1], wn[-1]); r = V - mv - F @ wv; r = r - gf(r, 30, axis=0); link.append((vb, dv, r))
        vb, dv, r = [np.concatenate([q[k] for q in link]) for k in range(3)]; e = np.clip(vb, -1, 1)  # semitones; the widest swings don't set the link
        Lk = fit(np.stack([e, np.clip(dv, -1, 1)], 1), r, lam=0.05 * len(r)); out.append((label, lo, len(nodes), length, res, Lk))
    n = max(q[2] for q in out); arr = lambda a: "{" + ",".join(str(int(round(10 * float(x)))) for x in np.clip(a, -160, 160)) + "}"; pad = lambda M: np.vstack([M, np.repeat(M[-1:], n - len(M), 0)])
    print("// Generated by tools/make_singer_tones.py from VocalSet (Wilkins, Seetharaman, Wahl, Pardo 2018, CC BY 4.0; NOTICE.md).\n// Tenths of a dB. docs/singer-tones.md\n#pragma once\n#include <cstdint>\n\nnamespace vox::tone {\n")
    print(f"constexpr int kSingers = {len(out)}, kVowels = {len(VOWELS)}, kNodes = {n}, kToneBands = {B};\nconstexpr float kNodeStep = {STEP}.f;  // semitones\n")
    print("struct Vowel { int16_t v[kNodes][kToneBands], n[kNodes][kToneBands], vLoud[kToneBands], nLoud[kToneBands]; };  // at each pitch; per 10 dB louder")
    print("struct Singer { const char* name; float low; int nodes; float length; int16_t swing[kToneBands], rise[kToneBands]; Vowel vowels[kVowels]; };  // swing, rise: per semitone of vibrato, and of its rate\n\ninline constexpr Singer kSinger[kSingers] = {")
    for label, lo, k, length, res, Lk in out:
        print(f'  {{"{label}", {lo}.f, {k}, {length}f, {arr(Lk[0])}, {arr(Lk[1])}, {{')
        for v in VOWELS:
            a, b, c, d = res[v]; print("    {{" + ",".join(arr(q) for q in pad(a)) + "}, {" + ",".join(arr(q) for q in pad(b)) + f"}}, {arr(c)}, {arr(d)}}},  // {v}")
        print("  }},")
    print("};\n\n}  // namespace vox::tone"); print("\n".join(stat), file=sys.stderr)


if __name__ == "__main__":
    main()
