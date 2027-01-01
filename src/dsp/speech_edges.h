// speech_edges.h — measured speech transitions around the sung vowel (docs/speech-edges.md).
//
// Vox's tract sings the held vowel; the way into it (onset) and out of it (diphthong glide, coda) is
// played from measured spectra: a "unit" is a run of 5 ms frames, each a voiced filter (driven by
// Vox's own glottal source) and a noise filter (driven by white noise), in bands. Where a unit meets
// the vowel its spectrum morphs into the tract's own response, so the hand-over between the two is
// between two nearly equal sounds. Real-time safe: no allocation, no exceptions.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "voice_dsp.h"

namespace vox::edge {

constexpr int kBands = 48;           // voiced and noise bands, mel-spaced
constexpr float kLoHz = 60.f, kHiHz = 16000.f;
constexpr float kFrameSec = 0.005f;
constexpr int kFft = 1024;
constexpr int kVoicedTaps = 384, kNoiseTaps = 192;  // 8 ms and 4 ms at 48 kHz: noise needs less resolution
constexpr float kFloorDb = -100.f;
constexpr float kSpeakerF0 = 205.f;     // Hz: her median pitch
constexpr float kSpeakerLength = 15.5f;  // cm: the measured speaker's tract. Her formants say 15.5-16.5 (tools/measure_vowels.py); 14.6 to 16.4 score alike [T]

inline float mel(float hz) { return 1127.f * std::log(1.f + hz / 700.f); }
inline float bandOf(float hz) {  // fractional band index of a frequency
  return (mel(hz) - mel(kLoHz)) / (mel(kHiHz) - mel(kLoHz)) * float(kBands - 1);
}

inline float hzOf(int band) {
  return 700.f * (std::exp((mel(kLoHz) + float(band) / float(kBands - 1) * (mel(kHiHz) - mel(kLoHz))) / 1127.f) - 1.f);
}

// In-place radix-2 FFT of kFft complex points (tables built once by build()).
struct Fft {
  float c[kFft], s[kFft];  // each stage's own twiddles, in a row: stage of half-length h from h on
  uint16_t rev[kFft];
  void build() {
    for (int h = 1; h < kFft; h <<= 1)
      for (int j = 0; j < h; ++j) { const int i = j * (kFft / 2 / h); c[h + j] = float(std::cos(2 * 3.141592653589793 * i / kFft)); s[h + j] = float(std::sin(2 * 3.141592653589793 * i / kFft)); }
    int bits = 0; while ((1 << bits) < kFft) ++bits;
    for (int i = 0; i < kFft; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i >> b & 1) r |= 1 << (bits - 1 - b); rev[i] = uint16_t(r); }
  }
  void run(float* re, float* im, bool inverse) const {
    for (int i = 0; i < kFft; ++i) if (rev[i] > i) { std::swap(re[i], re[rev[i]]); std::swap(im[i], im[rev[i]]); }
    const float sign = inverse ? 1.f : -1.f;
    for (int h = 1; h < kFft; h <<= 1) {
      const float* wc = c + h;
      const float* ws = s + h;
      for (int i = 0; i < kFft; i += 2 * h) {
        float* __restrict r0 = re + i; float* __restrict i0 = im + i;
        float* __restrict r1 = re + i + h; float* __restrict i1 = im + i + h;
        for (int j = 0; j < h; ++j) {
          const float wr = wc[j], wi = sign * ws[j];
          const float a = r1[j] * wr - i1[j] * wi, b = r1[j] * wi + i1[j] * wr;
          r1[j] = r0[j] - a; i1[j] = i0[j] - b;
          r0[j] += a; i0[j] += b;
        }
      }
    }
  }
};

// Shared tables: the FFT and each bin's band position.
struct Tables {
  Fft fft;
  float binBand[kFft / 2 + 1];
  float sr = 0.f;
  void build(float sampleRate) {
    if (sr == sampleRate) return;
    sr = sampleRate;
    fft.build();
    for (int k = 0; k <= kFft / 2; ++k) binBand[k] = std::clamp(bandOf(float(k) * sr / kFft), 0.f, float(kBands - 1));
  }
};

struct Frame { float v[kBands], n[kBands]; };  // dB: voiced filter, noise filter

// A band spectrum as a minimum-phase FIR whose coefficients ramp to each new design.
template <int kTaps>
class BandFilter {
 public:
  void clear() { std::fill(h_, h_ + kTaps, 0.f); std::fill(d_, d_ + kTaps, 0.f); std::fill(x_, x_ + 2 * kRing, 0.f); pos_ = 0; left_ = 0; silent_ = true; }
  // Glides over `ramp` samples to `h` (kTaps coefficients), or to silence (nullptr).
  void glideTo(const float* h, int ramp) {
    if (!h && silent_) return;
    toSilent_ = !h;
    if (h) silent_ = false;
    for (int i = 0; i < kTaps; ++i) d_[i] = ((h ? h[i] : 0.f) - h_[i]) / float(ramp);
    left_ = ramp;
  }
  void process(const float* in, float* out, int n) {  // adds into out
    int i = 0;
    while (i < n) {
      const int m = std::min(n - i, kSub);
      if (left_ > 0) {
        const float s = float(std::min(m, left_));
        for (int k = 0; k < kTaps; ++k) h_[k] += d_[k] * s;
        left_ -= m;
        if (left_ <= 0 && toSilent_) { std::fill(h_, h_ + kTaps, 0.f); silent_ = true; }
      }
      int j = 0;
      for (; j + 4 <= m; j += 4) {  // four samples at once: the additions then don't wait for each other
        for (int q = 0; q < 4; ++q) push(in[i + j + q]);
        if (!silent_) four(x_ + pos_, out + i + j);
      }
      for (; j < m; ++j) {
        push(in[i + j]);
        if (!silent_) out[i + j] += one(x_ + pos_);
      }
      i += m;
    }
  }
 private:
  static constexpr int kSub = 16;
  static constexpr int kRing = kTaps + 8;  // (the newest four may not overwrite what the first of them still reads)
  void push(float v) { pos_ = pos_ == 0 ? kRing - 1 : pos_ - 1; x_[pos_] = x_[pos_ + kRing] = v; }
  float one(const float* x) const {
    float acc[8] = {};
    for (int k = 0; k < kTaps; k += 8)
      for (int q = 0; q < 8; ++q) acc[q] += h_[k + q] * x[k + q];
    return acc[0] + acc[1] + acc[2] + acc[3] + acc[4] + acc[5] + acc[6] + acc[7];
  }
  // The same sums, in the same order, for four samples: the newest starts at x, the first at x + 3 (wrapped).
  void four(const float* x, float* out) const {
#if defined(__GNUC__) || defined(__clang__)
    typedef float V __attribute__((vector_size(16)));
    auto load = [](const float* p) { V v; __builtin_memcpy(&v, p, sizeof v); return v; };
    const float* y[4];
    for (int q = 0; q < 4; ++q) { int at = int(x - x_) + 3 - q; if (at >= kRing) at -= kRing; y[q] = x_ + at; }
    V a0{}, b0{}, a1{}, b1{}, a2{}, b2{}, a3{}, b3{};
    for (int k = 0; k < kTaps; k += 8) {
      const V h = load(h_ + k), g = load(h_ + k + 4);
      a0 += h * load(y[0] + k); b0 += g * load(y[0] + k + 4);
      a1 += h * load(y[1] + k); b1 += g * load(y[1] + k + 4);
      a2 += h * load(y[2] + k); b2 += g * load(y[2] + k + 4);
      a3 += h * load(y[3] + k); b3 += g * load(y[3] + k + 4);
    }
    auto sum = [](V a, V b) { return a[0] + a[1] + a[2] + a[3] + b[0] + b[1] + b[2] + b[3]; };
    out[0] += sum(a0, b0); out[1] += sum(a1, b1); out[2] += sum(a2, b2); out[3] += sum(a3, b3);
#else
    for (int q = 0; q < 4; ++q) { int at = int(x - x_) + 3 - q; if (at >= kRing) at -= kRing; out[q] += one(x_ + at); }
#endif
  }
  float h_[kTaps] = {}, d_[kTaps] = {}, x_[2 * kRing] = {};
  int pos_ = 0, left_ = 0;
  bool silent_ = true, toSilent_ = false;
};

// Both band spectra of a frame to minimum-phase FIRs. The two real problems share each complex FFT.
// `kQuick`: e^x, sin and cos to about 1e-4 (-80 dB), for the singers behind a leader.
inline float quickExp2(float x) {
  x = std::clamp(x, -120.f, 120.f);
  const int i = int(x + 128.f) - 128;  // (floor)
  const float f = x - float(i), m = 1.f + f * (0.69303212f + f * (0.24137976f + f * (0.05203236f + f * 0.01355574f)));
  const int32_t bits = (i + 127) << 23;
  float e;
  std::memcpy(&e, &bits, 4);
  return e * m;
}
inline void quickSinCos(float x, float& s, float& c) {
  const float t = x * 0.63661977f;
  const int q = int(t + 16384.5f) - 16384;  // the nearest quarter turn
  const float y = (t - float(q)) * 1.57079633f, z = y * y;
  const float a = y * (1.f - z * (0.16666667f - z * (0.0083333310f - z * 0.00019840874f)));
  const float b = 1.f - z * (0.5f - z * (0.041666638f - z * 0.0013888378f));
  const bool odd = q & 1;
  s = ((q & 2) ? -1.f : 1.f) * (odd ? b : a);
  c = (((q + 1) & 2) ? -1.f : 1.f) * (odd ? a : b);
}
template <bool kQuick, int kTapsV, int kTapsN>
inline void designPair(const Tables& t, const Frame& f, BandFilter<kTapsV>& voiced, BandFilter<kTapsN>& noisy, int ramp) {
  float re[kFft], im[kFft];
  float topV = -300.f, topN = -300.f;
  for (int b = 0; b < kBands; ++b) { topV = std::max(topV, f.v[b]); topN = std::max(topN, f.n[b]); }
  const bool onV = topV > kFloorDb + 1.f, onN = topN > kFloorDb + 1.f;
  constexpr int kH = kFft / 2;
  if (onV || onN) {
    for (int k = 0; k <= kH; ++k) {  // log magnitudes (nepers)
      const int i = std::min(int(t.binBand[k]), kBands - 2);
      const float x = t.binBand[k] - float(i);
      re[k] = (f.v[i] + x * (f.v[i + 1] - f.v[i])) * 0.11512925f;
      im[k] = (f.n[i] + x * (f.n[i + 1] - f.n[i])) * 0.11512925f;
      if (k > 0 && k < kH) { re[kFft - k] = re[k]; im[kFft - k] = im[k]; }
    }
    t.fft.run(re, im, true);  // both cepstra (even spectra, so each stays in its part), then folded
    constexpr float kN = 1.f / kFft;
    re[0] *= kN; im[0] *= kN; re[kH] *= kN; im[kH] *= kN;
    for (int k = 1; k < kH; ++k) { re[k] *= 2 * kN; im[k] *= 2 * kN; re[kFft - k] = im[kFft - k] = 0.f; }
    t.fft.run(re, im, false);
    for (int k = 0; k <= kH; ++k) {  // unpack, exponentiate, pack again
      const int m = (kFft - k) & (kFft - 1);
      const float vr = 0.5f * (re[k] + re[m]), vi = 0.5f * (im[k] - im[m]);
      const float nr = 0.5f * (im[k] + im[m]), ni = 0.5f * (re[m] - re[k]);
      float a, b, c, d;
      if constexpr (kQuick) {
        const float av = quickExp2(vr * 1.44269504f) * kN, an = quickExp2(nr * 1.44269504f) * kN;
        quickSinCos(vi, b, a); quickSinCos(ni, d, c);
        a *= av; b *= av; c *= an; d *= an;
      } else {
        const float av = std::exp(vr) * kN, an = std::exp(nr) * kN;
        a = av * std::cos(vi); b = av * std::sin(vi); c = an * std::cos(ni); d = an * std::sin(ni);
      }
      re[k] = a - d; im[k] = b + c;
      re[m] = a + d; im[m] = c - b;
    }
    t.fft.run(re, im, true);
    auto fadeOut = [](float* h, int taps) {
      for (int i = taps * 3 / 4; i < taps; ++i) h[i] *= 0.5f + 0.5f * std::cos(kPi * float(i - taps * 3 / 4) / float(taps / 4));
    };
    fadeOut(re, kTapsV);
    fadeOut(im, kTapsN);
  }
  voiced.glideTo(onV ? re : nullptr, ramp);
  noisy.glideTo(onN ? im : nullptr, ramp);
}
inline void design(const Tables& t, const Frame& f, BandFilter<kVoicedTaps>& voiced, BandFilter<kNoiseTaps>& noisy, int ramp) {
  designPair<false>(t, f, voiced, noisy, ramp);
}

// The tract's own response in the unit's bands: an impulse of flow derivative through a copy of the
// tube at rest in the given shape. Also its delay (samples at the output rate).
class TractProbe {
 public:
  // `areas`: the shape the voice's tract is heading for.
  void measure(const Tables& t, const float* areas, int count, float lengthCm, float outRate, float velum, float* bandsDb, float& delay) {
    static_assert(kFft % 2 == 0);
    Tract& tr = tract_;
    tr.prepare(2.f * outRate);
    tr.configure(lengthCm); tr.snap(); tr.setTarget(areas, count);
    tr.setVelum(velum); tr.setLosses(0.0004f);
    tr.setGlottalReflection(0.5f * (kGlottisClosedR + kGlottisOpenR));
    Decimator2 dec;
    float re[kFft], im[kFft] = {};
    float top = 0.f;
    for (int i = 0; i < kFft; ++i) {
      const float a = tr.step(i == 0 ? 0.04f : 0.f), b = tr.step(0.f);  // 0.02 per sample at the double rate
      re[i] = dec.process(a, b);
      top = std::max(top, std::fabs(re[i]));
    }
    int first = 0;
    while (first < kFft - 1 && std::fabs(re[first]) < 0.2f * top) ++first;
    delay = float(first);
    t.fft.run(re, im, false);
    // each band: mean power over its width (a triangle to its neighbours)
    float sum[kBands] = {}, wt[kBands] = {};
    for (int k = 1; k < kFft / 2; ++k) {
      const float p = t.binBand[k]; const int i = std::min(int(p), kBands - 2); const float f = p - float(i), e = re[k] * re[k] + im[k] * im[k];
      sum[i] += (1.f - f) * e; wt[i] += 1.f - f; sum[i + 1] += f * e; wt[i + 1] += f;
    }
    // (the lowest bands are narrower than a bin: read the nearest bin there)
    for (int b = 0; b < kBands; ++b) {
      if (wt[b] < 0.8f) {
        const float hz = hzOf(b);
        const float x = hz * kFft / t.sr; const int k = std::max(1, int(x)); const float f = std::clamp(x - float(k), 0.f, 1.f);
        const float e0 = re[k] * re[k] + im[k] * im[k], e1 = re[k + 1] * re[k + 1] + im[k + 1] * im[k + 1];
        sum[b] = e0 + f * (e1 - e0); wt[b] = 1.f;
      }
      bandsDb[b] = 10.f * std::log10(std::max(sum[b] / wt[b], 1e-12f));
    }
  }
 private:
  Tract tract_;
};

// How loud a voiced filter is with the glottal source in it at pitch f0: the power of its harmonics
// (the source's fall off as measured at Rd 1.1: tools/lf_spectrum.cpp, within 3 dB).
inline float voicedLevelDb(const float* v, float f0) {
  float e = 0.f;
  for (int k = 1; k <= 24; ++k) {
    const float hz = float(k) * f0;
    if (hz > kHiHz) break;
    const float p = std::clamp(bandOf(hz), 0.f, float(kBands - 1));
    const int i = std::min(int(p), kBands - 2);
    const float n = float(k), db = v[i] + (p - float(i)) * (v[i + 1] - v[i]);
    e += std::pow(10.f, 0.1f * db) * std::pow(n, -2.6f) / (1.f + n * n / 225.f);
  }
  return 10.f * std::log10(std::max(e, 1e-20f));
}

}  // namespace vox::edge
