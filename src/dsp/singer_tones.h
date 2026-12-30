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
  float shift[3] = {};   // the vowel's movement, semitones at about 0.6, 1.6 and 2.8 kHz
};

// Where a, e, i, o, u are on the vowel chart.
constexpr float kPlace[kVowels][2] = {{0.612f, 0.f}, {0.14f, 0.32f}, {0.05f, 0.95f}, {0.85f, 0.45f}, {0.95f, 0.95f}};

// The voiced filter (for Vox's source) and the noise, dB, against a level of their own.
inline void spectrum(int singer, const Sung& s, edge::Frame& out) {
  const Singer& who = kSinger[std::clamp(singer, 0, kSingers - 1)];
  float w[kVowels], sum = 0.f;
  for (int k = 0; k < kVowels; ++k) {
    const float x = s.back - kPlace[k][0], y = s.close - kPlace[k][1], d = x * x + y * y + 1e-4f;
    w[k] = 1.f / (d * d);  // close to a measured vowel it's that vowel
    sum += w[k];
  }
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
    raw.v[b] = 0.1f * (v / sum + std::clamp(s.swing, -1.f, 1.f) * float(who.swing[b]) + std::clamp(s.rise, -1.f, 1.f) * float(who.rise[b]));
    raw.n[b] = 0.1f * n / sum;
  }
  // a longer tract, and the vowel's movement: read the spectrum elsewhere
  const float size = s.length / who.length;
  constexpr float kAtHz[3] = {600.f, 1600.f, 2800.f};
  for (int b = 0; b < kToneBands; ++b) {
    const float hz = edge::hzOf(b);
    float m = hz <= kAtHz[0] ? s.shift[0] : hz >= kAtHz[2] ? s.shift[2] : 0.f;
    if (hz > kAtHz[0] && hz < kAtHz[2]) {
      const int k = hz < kAtHz[1] ? 0 : 1;
      m = s.shift[k] + (hz - kAtHz[k]) / (kAtHz[k + 1] - kAtHz[k]) * (s.shift[k + 1] - s.shift[k]);
    }
    const float p = std::clamp(edge::bandOf(hz * size * std::exp2(-m / 12.f)), 0.f, float(kToneBands - 1));
    const int j = std::min(int(p), kToneBands - 2);
    out.v[b] = raw.v[j] + (p - float(j)) * (raw.v[j + 1] - raw.v[j]);
    out.n[b] = raw.n[j] + (p - float(j)) * (raw.n[j + 1] - raw.n[j]);
  }
}

}  // namespace vox::tone
