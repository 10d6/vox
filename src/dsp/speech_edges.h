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
  float c[kFft / 2], s[kFft / 2];
  uint16_t rev[kFft];
  void build() {
    for (int i = 0; i < kFft / 2; ++i) { c[i] = float(std::cos(2 * 3.141592653589793 * i / kFft)); s[i] = float(std::sin(2 * 3.141592653589793 * i / kFft)); }
    int bits = 0; while ((1 << bits) < kFft) ++bits;
    for (int i = 0; i < kFft; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i >> b & 1) r |= 1 << (bits - 1 - b); rev[i] = uint16_t(r); }
  }
  void run(float* re, float* im, bool inverse) const {
    for (int i = 0; i < kFft; ++i) if (rev[i] > i) { std::swap(re[i], re[rev[i]]); std::swap(im[i], im[rev[i]]); }
    for (int len = 2; len <= kFft; len <<= 1) {
      const int h = len / 2, st = kFft / len;
      for (int i = 0; i < kFft; i += len)
        for (int j = 0; j < h; ++j) {
          const float wr = c[j * st], wi = inverse ? s[j * st] : -s[j * st];
          const float a = re[i + j + h] * wr - im[i + j + h] * wi, b = re[i + j + h] * wi + im[i + j + h] * wr;
          re[i + j + h] = re[i + j] - a; im[i + j + h] = im[i + j] - b;
          re[i + j] += a; im[i + j] += b;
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
  void clear() { std::fill(h_, h_ + kTaps, 0.f); std::fill(d_, d_ + kTaps, 0.f); std::fill(x_, x_ + 2 * kTaps, 0.f); pos_ = 0; left_ = 0; silent_ = true; }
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
      for (int j = 0; j < m; ++j) {
        pos_ = pos_ == 0 ? kTaps - 1 : pos_ - 1;
        x_[pos_] = x_[pos_ + kTaps] = in[i + j];
        if (silent_) continue;
        const float* x = x_ + pos_;
        float acc[8] = {};
        for (int k = 0; k < kTaps; k += 8)
          for (int q = 0; q < 8; ++q) acc[q] += h_[k + q] * x[k + q];
        out[i + j] += acc[0] + acc[1] + acc[2] + acc[3] + acc[4] + acc[5] + acc[6] + acc[7];
      }
      i += m;
    }
  }
 private:
  static constexpr int kSub = 16;
  float h_[kTaps] = {}, d_[kTaps] = {}, x_[2 * kTaps] = {};
  int pos_ = 0, left_ = 0;
  bool silent_ = true, toSilent_ = false;
};

// Both band spectra of a frame to minimum-phase FIRs. The two real problems share each complex FFT.
inline void design(const Tables& t, const Frame& f, BandFilter<kVoicedTaps>& voiced, BandFilter<kNoiseTaps>& noisy, int ramp) {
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
      const float av = std::exp(vr) * kN, an = std::exp(nr) * kN;
      const float a = av * std::cos(vi), b = av * std::sin(vi), c = an * std::cos(ni), d = an * std::sin(ni);
      re[k] = a - d; im[k] = b + c;
      re[m] = a + d; im[m] = c - b;
    }
    t.fft.run(re, im, true);
    auto fadeOut = [](float* h, int taps) {
      for (int i = taps * 3 / 4; i < taps; ++i) h[i] *= 0.5f + 0.5f * std::cos(kPi * float(i - taps * 3 / 4) / float(taps / 4));
    };
    fadeOut(re, kVoicedTaps);
    fadeOut(im, kNoiseTaps);
  }
  voiced.glideTo(onV ? re : nullptr, ramp);
  noisy.glideTo(onN ? im : nullptr, ramp);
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
