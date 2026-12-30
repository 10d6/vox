// singer_tones.h — a real singer's vowel spectrum for the pitch, loudness, vowel and vibrato being
// sung (docs/singer-tones.md). Data: singer_tones_data.h.
#pragma once
#include <algorithm>
#include <cmath>

#include "singer_tones_data.h"
#include "speech_edges.h"

namespace vox::tone {

static_assert(kToneBands == edge::kBands);

struct Sung {
  float midi = 60.f;     // the note and its glides, without vibrato
  float louder = 0.f;    // dB over the singer's usual level at that pitch
  float swing = 0.f;     // the vibrato now, semitones
  float rise = 0.f;      // its rate of change, as a sine's: semitones, a quarter cycle ahead
  float back = 0.6f, close = 0.f;  // the vowel chart
  float length = 14.6f;  // cm: the tract's length, against the singer's own
  float shift[3] = {};   // the vowel's movement, semitones at...
  float at[3] = {600.f, 1600.f, 2800.f};  // ...these frequencies, Hz
};

// Where a, e, i, o, u are on the vowel chart.
constexpr float kPlace[kVowels][2] = {{0.612f, 0.f}, {0.14f, 0.32f}, {0.05f, 0.95f}, {0.85f, 0.45f}, {0.95f, 0.95f}};

// Their first three resonances, Hz: women, men (read off the tones themselves; docs/singer-tones.md).
constexpr float kResonance[2][kVowels][3] = {
    {{780.f, 1200.f, 3230.f}, {560.f, 2080.f, 2900.f}, {370.f, 2750.f, 3300.f}, {540.f, 1000.f, 3230.f}, {370.f, 1000.f, 2800.f}},
    {{665.f, 1010.f, 2650.f}, {495.f, 1610.f, 2330.f}, {340.f, 1850.f, 2900.f}, {490.f, 770.f, 2540.f}, {365.f, 770.f, 2450.f}}};

inline void weights(float back, float close, float* w) {  // close to a measured vowel it's that vowel
  float sum = 0.f;
  for (int k = 0; k < kVowels; ++k) {
    const float x = back - kPlace[k][0], y = close - kPlace[k][1], d = x * x + y * y + 1e-4f;
    w[k] = 1.f / (d * d);
    sum += w[k];
  }
  for (int k = 0; k < kVowels; ++k) w[k] /= sum;
}

inline void resonances(int singer, float back, float close, float* hz) {
  float w[kVowels];
  weights(back, close, w);
  const int sex = kSinger[std::clamp(singer, 0, kSingers - 1)].length > 16.f ? 1 : 0;
  for (int f = 0; f < 3; ++f) {
    float l = 0.f;
    for (int k = 0; k < kVowels; ++k) l += w[k] * std::log(kResonance[sex][k][f]);
    hz[f] = std::exp(l);
  }
}

// The voiced filter (for Vox's source) and the noise, dB, against a level of their own.
inline void spectrum(int singer, const Sung& s, edge::Frame& out) {
  const Singer& who = kSinger[std::clamp(singer, 0, kSingers - 1)];
  float w[kVowels];
  weights(s.back, s.close, w);
  const float at = std::clamp((s.midi - who.low) / kNodeStep, 0.f, float(who.nodes - 1));
  const int i = std::min(int(at), who.nodes - 2);
  const float f = at - float(i), loud = 0.1f * std::clamp(s.louder, -12.f, 8.f);
  edge::Frame raw;
  for (int b = 0; b < kToneBands; ++b) {
    float v = 0.f, n = 0.f;
    for (int k = 0; k < kVowels; ++k) {
      const Vowel& q = who.vowels[k];
      v += w[k] * (float(q.v[i][b]) + f * float(q.v[i + 1][b] - q.v[i][b]) + loud * float(q.vLoud[b]));
      n += w[k] * (float(q.n[i][b]) + f * float(q.n[i + 1][b] - q.n[i][b]) + loud * float(q.nLoud[b]));
    }
    raw.v[b] = 0.1f * (v + std::clamp(s.swing, -1.f, 1.f) * float(who.swing[b]) + std::clamp(s.rise, -1.f, 1.f) * float(who.rise[b]));
    raw.n[b] = 0.1f * n;
  }
  // a longer tract, and the vowel's movement: read the spectrum elsewhere
  const float size = s.length / who.length;
  for (int b = 0; b < kToneBands; ++b) {
    const float hz = edge::hzOf(b);
    float m = hz <= s.at[0] ? s.shift[0] : hz >= s.at[2] ? s.shift[2] : 0.f;
    if (hz > s.at[0] && hz < s.at[2]) {
      const int k = hz < s.at[1] ? 0 : 1;
      m = s.shift[k] + (hz - s.at[k]) / (s.at[k + 1] - s.at[k]) * (s.shift[k + 1] - s.shift[k]);
    }
    const float p = std::clamp(edge::bandOf(hz * size * std::exp2(-m / 12.f)), 0.f, float(kToneBands - 1));
    const int j = std::min(int(p), kToneBands - 2);
    out.v[b] = raw.v[j] + (p - float(j)) * (raw.v[j + 1] - raw.v[j]);
    out.n[b] = raw.n[j] + (p - float(j)) * (raw.n[j + 1] - raw.n[j]);
  }
}

// Between two vowels, x = 0..1: both are stretched so that their resonances sit at the same, moving
// place, and one fades into the other. Fading alone would leave two mouths at once.
inline void glide(int singer, const Sung& s, float back, float close, float x, edge::Frame& out) {
  float a[3], z[3];
  resonances(singer, back, close, a);
  resonances(singer, s.back, s.close, z);
  Sung from = s, to = s;
  from.back = back;
  from.close = close;
  for (int f = 0; f < 3; ++f) {
    const float now = a[f] * std::pow(z[f] / a[f], x);
    from.at[f] = to.at[f] = now;
    from.shift[f] = 12.f * std::log2(now / a[f]) + (1.f - x) * s.shift[f];
    to.shift[f] = 12.f * std::log2(now / z[f]) + x * s.shift[f];
  }
  edge::Frame one, two;
  spectrum(singer, from, one);
  spectrum(singer, to, two);
  for (int b = 0; b < kToneBands; ++b) {
    out.v[b] = one.v[b] + x * (two.v[b] - one.v[b]);
    out.n[b] = one.n[b] + x * (two.n[b] - one.n[b]);
  }
}

}  // namespace vox::tone
