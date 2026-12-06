// level_model.h — how loud the raw voice model is, from the calibration in levels.h, and the
// singer's own pitch landmarks by tract length. The synth sets each voice's gain so its level
// follows the dynamics control rather than the model's own dependence on pitch, Rd, vowel and
// tract length (docs/dynamics.md).
#pragma once
#include <algorithm>
#include <cmath>

#include "levels.h"
#include "vowel_map.h"

namespace vox {

// Raw level (dB) of a steady note. `vowelKeep` (0..1) is the share of the vowel's own level
// difference to leave out of the estimate, so it stays in the output (open vowels louder than
// close ones, as in singing).
inline float rawLevelDb(float f0, float rd, const VowelWeights& v, const GroupWeights& g, float vowelKeep) {
  using namespace levels;
  const float x = std::clamp(std::log2(std::max(f0, 1.f) / 55.f) * (kF0s - 1) / 5.f, 0.f, float(kF0s - 1));
  const int f0i = std::min(int(x), kF0s - 2);
  const float ff = x - f0i;
  auto groupLevel = [&](int grp, int fi) {
    float mean = 0.f, blend = 0.f;
    for (int k = 0; k < kVowelCount; ++k) mean += kM[fi][grp][k];
    mean /= kVowelCount;
    for (int k = 0; k < 3; ++k) blend += v.w[k] * kM[fi][grp][v.v[k]];
    return mean + (1.f - vowelKeep) * (blend - mean);
  };
  auto atF = [&](int fi) { return groupLevel(g.g0, fi) + g.w1 * (groupLevel(g.g1, fi) - groupLevel(g.g0, fi)); };
  const float m = atF(f0i) + ff * (atF(f0i + 1) - atF(f0i));
  const float r = std::clamp((rd - 0.3f) / 0.3f, 0.f, float(kRds - 1));
  const int ri = std::min(int(r), kRds - 2);
  const float b = kB[ri] + (r - ri) * (kB[ri + 1] - kB[ri]);
  return m + b;
}

// Piecewise-linear in log f0 over tract length (cm), clamped at the ends.
struct LengthCurve { float len[4]; float hz[4]; };
inline float alongLength(const LengthCurve& c, float lengthCm) {
  if (lengthCm <= c.len[0]) return c.hz[0];
  for (int i = 0; i < 3; ++i)
    if (lengthCm <= c.len[i + 1]) {
      const float t = (lengthCm - c.len[i]) / (c.len[i + 1] - c.len[i]);
      return c.hz[i] * std::exp2(t * std::log2(c.hz[i + 1] / c.hz[i]));
    }
  return c.hz[3];
}
// The middle of a singer's range [T]: child C5, woman (14.6 cm) A4, man (17.1 cm) G3, bass (18.5 cm) D3.
inline constexpr LengthCurve kRangeCentre{{13.6f, 14.6f, 17.1f, 18.5f}, {523.f, 440.f, 196.f, 147.f}};
// Where the automatic register moves from chest (M1) to head (M2) [T]: child C5, woman F4,
// man G4, bass F#4 (research KB §2.1, technique atlas §0).
inline constexpr LengthCurve kRegisterBreak{{13.6f, 14.6f, 17.1f, 18.5f}, {523.f, 349.f, 392.f, 370.f}};

}  // namespace vox
