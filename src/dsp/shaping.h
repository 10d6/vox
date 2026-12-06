// shaping.h — changes a singer makes to the vowel's tract shape: ring, twang, brightness and the
// resonance-tuning bend (docs/resonance.md; research KB §3.2, §5.2-5.4).
//
// Applied to the blended vowel areas (kVowelSections samples, glottis to lips) before they go to
// the tract. Real-time safe: a few hundred flops, no allocation.
#pragma once
#include <algorithm>
#include <cmath>

#include "tuning.h"
#include "vowel_map.h"

namespace vox {

struct Shaping {
  float ring = 0.f;    // 0..1: narrow epilarynx, wide pharynx above it (the singer's formant)
  float twang = 0.f;   // 0..1: narrow aryepiglottic region (the first ~3 cm)
  float bright = 0.f;  // -1..1: dark (rounded lips) ... bright (ring, spread lips)
  float bend = 0.f;    // resonance-tuning bend: log-area along -cos(pi x / L), R1 up for bend > 0
};

namespace shape {
// Epilarynx and pharynx regions (cm from the glottis) and how far each control moves them [T,
// sized in docs/resonance.md: ring lifts 2.5-3.5 kHz by ~6-8 dB on men's /ɑ/ and /u/].
constexpr float kRingEpiEnd = 2.5f, kRingEpiNarrow = 0.8f;           // area x (1 - 0.8 ring)
constexpr float kRingPharEnd = 6.5f, kRingPharWiden = 1.3f;          // area x (1 + 1.3 ring)
constexpr float kTwangEnd = 3.2f, kTwangNarrow = 0.85f;              // area x (1 - 0.85 twang)
constexpr float kTwangPharEnd = 6.0f, kTwangPharNarrow = 0.1f;
constexpr float kBrightRing = 0.6f;     // brightness > 0 adds this much ring
constexpr float kLipsFrom = 0.85f;      // the last 15 % of the tract: lips
constexpr float kBrightLips = 0.4f;     // lip area x (1 + 0.4 brightness): spread or rounded
constexpr float kBendFrom = 2.0f;       // the bend leaves the epilarynx alone
constexpr float kEdge = 0.3f;           // cm: soft edges, so the sampling doesn't matter

inline float below(float x, float edge) {  // 1 below edge, 0 above, smooth over +-kEdge
  const float t = std::clamp((x - (edge - kEdge)) / (2 * kEdge), 0.f, 1.f);
  return 1.f - t * t * (3.f - 2.f * t);
}
}  // namespace shape

inline void applyShaping(float* areas, float lengthCm, const Shaping& s) {
  using namespace shape;
  const float ring = std::clamp(s.ring + kBrightRing * std::max(0.f, s.bright), 0.f, 1.f);
  const float twang = std::clamp(s.twang, 0.f, 1.f);
  const float lips = 1.f + kBrightLips * std::clamp(s.bright, -1.f, 1.f);
  if (ring == 0.f && twang == 0.f && lips == 1.f && s.bend == 0.f) return;
  constexpr float kPi = 3.14159265358979f;
  for (int i = 0; i < kVowelSections; ++i) {
    const float x = lengthCm * float(i) / float(kVowelSections - 1);
    float m = 1.f;
    if (s.bend != 0.f && x >= kBendFrom) m *= std::exp(-s.bend * std::cos(kPi * x / lengthCm));
    const float epiR = below(x, kRingEpiEnd), pharR = below(x, kRingPharEnd) - epiR;
    m *= (1.f - kRingEpiNarrow * ring * epiR) * (1.f + kRingPharWiden * ring * pharR);
    const float epiT = below(x, kTwangEnd), pharT = below(x, kTwangPharEnd) - epiT;
    m *= (1.f - kTwangNarrow * twang * epiT) * (1.f - kTwangPharNarrow * twang * pharT);
    if (x > kLipsFrom * lengthCm) m *= lips;
    areas[i] *= m;
  }
}

// --- resonance tuning ----------------------------------------------------------------------

enum class TuningRule { Off = 0, Classical = 1, Belt = 2 };

// The vowel's R1 (Hz) as the model sings it, for located vowel and group weights, a tract length
// (lengths beyond the fitted groups scale it) and the shaping controls (ring, twang, brightness;
// not the bend), each taken as a linear shift in log R1 from the calibration.
inline float spokenR1(const VowelWeights& v, const GroupWeights& g, float lengthCm, const Shaping& s = {}) {
  const float ring = std::clamp(s.ring, 0.f, 1.f), twang = std::clamp(s.twang, 0.f, 1.f);
  const float bp = std::max(0.f, s.bright), bn = std::max(0.f, -s.bright);
  auto atGroup = [&](int grp) {
    float l = 0.f;
    for (int k = 0; k < 3; ++k) {
      const auto& sh = tuning::kShapeLnF1[grp][v.v[k]];
      l += v.w[k] * (std::log(tuning::kF1[grp][v.v[k]]) + ring * sh[0] + twang * sh[1] + bp * sh[2] + bn * sh[3]);
    }
    return l;
  };
  float l = atGroup(g.g0) + g.w1 * (atGroup(g.g1) - atGroup(g.g0));
  const float fittedLen = kGroupLength[g.g0] + g.w1 * (kGroupLength[g.g1] - kGroupLength[g.g0]);
  return std::exp(l) * fittedLen / lengthCm;
}

// The bend that moves R1 by `lnRatio` (natural log of new/old), from the calibrated response,
// clamped to what the bend can reach; `reached` gets the ln ratio it actually gives.
inline float bendFor(float lnRatio, const VowelWeights& v, const GroupWeights& g, float* reached = nullptr) {
  using namespace tuning;
  float curve[kBends];
  for (int i = 0; i < kBends; ++i) {
    auto atGroup = [&](int grp) {
      float r = 0.f;
      for (int k = 0; k < 3; ++k) r += v.w[k] * kLnF1[grp][v.v[k]][i];
      return r;
    };
    curve[i] = atGroup(g.g0) + g.w1 * (atGroup(g.g1) - atGroup(g.g0));
  }
  if (lnRatio <= curve[0]) { if (reached) *reached = curve[0]; return kBendMin; }
  for (int i = 0; i + 1 < kBends; ++i)
    if (lnRatio <= curve[i + 1]) {
      const float d = curve[i + 1] - curve[i];
      const float t = d > 1e-6f ? (lnRatio - curve[i]) / d : 0.f;
      if (reached) *reached = lnRatio;
      return kBendMin + (float(i) + t) * kBendStep;
    }
  if (reached) *reached = curve[kBends - 1];
  return kBendMin + float(kBends - 1) * kBendStep;
}

// How far (natural log) to move R1 for this pitch: Classical keeps R1 just above f0 once f0
// nears it (R1:f0); Belt pulls R1 to 2 f0 over roughly 300-750 Hz (R1:2f0). Research KB §5.3.
inline float tuningLnRatio(TuningRule rule, float f0, float r1, float strength) {
  if (rule == TuningRule::Off || strength <= 0.f || r1 <= 0.f) return 0.f;
  if (rule == TuningRule::Classical) {
    // smooth max of R1 and 1.05 f0, so tuning eases in as f0 approaches R1
    const float want = std::pow(std::pow(r1, 8.f) + std::pow(1.05f * f0, 8.f), 1.f / 8.f);
    return strength * std::log(want / r1);
  }
  const float ln = std::log(2.f * f0 / r1);
  const float reach = std::clamp(1.f - std::fabs(ln) / std::log(1.8f), 0.f, 1.f);  // fades far from 2 f0
  const float onset = std::clamp((f0 - 220.f) / 80.f, 0.f, 1.f);                    // from ~220-300 Hz
  return strength * reach * onset * ln;
}

}  // namespace vox
