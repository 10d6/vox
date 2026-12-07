// tract_measure.h — the tract's resonances, measured from its impulse response at 96 kHz (the
// internal rate at 48 kHz). Shared by vox_formants and vox_tuning. Method as in instrument-research
// tools/analysis/voice_proto_check.py (KB §8.3).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "../src/dsp/voice_dsp.h"
#include "../src/dsp/vowels.h"

namespace vox::measure {

constexpr float kFs = 96000.f;
constexpr int kIrLen = 16384;
constexpr float kStepHz = 4.f, kLoHz = 80.f, kHiHz = 5500.f;

// Magnitude response (dB) on kLoHz..kHiHz in kStepHz steps for a tract shape.
inline std::vector<float> spectrum(const float* areas, int count, float length, float velum = 0.f) {
  Tract t;
  t.prepare(kFs);
  t.configure(length);
  t.setLosses(0.0004f);
  t.setVelum(velum);
  t.snap();
  t.setTarget(areas, count);
  std::vector<float> ir(kIrLen);
  for (int i = 0; i < kIrLen; ++i) ir[i] = t.step(i == 0 ? 1.f : 0.f);
  const int nb = int((kHiHz - kLoHz) / kStepHz);
  std::vector<float> db(nb);
  for (int k = 0; k < nb; ++k) {
    const double w = 2 * 3.14159265358979323846 * (kLoHz + k * kStepHz) / kFs;
    double re = 0, im = 0, c = 1, s = 0;
    const double cw = std::cos(w), sw = std::sin(w);
    for (int i = 0; i < kIrLen; ++i) {  // rotate a phasor rather than calling sin/cos per sample
      re += ir[i] * c; im -= ir[i] * s;
      const double cn = c * cw - s * sw; s = s * cw + c * sw; c = cn;
    }
    db[k] = float(10 * std::log10(re * re + im * im + 1e-24));
  }
  return db;
}

inline float binHz(int k) { return kLoHz + k * kStepHz; }

// First `count` prominent peaks: >= 1 dB above the higher of the neighbouring troughs within
// 250 Hz. The response is noise-free, and merged F1-F2 pairs such as women's /ɔ/ dip only ~1 dB.
inline std::vector<float> peaks(const std::vector<float>& db, size_t count = 4) {
  const int nb = int(db.size()), win = int(250 / kStepHz);
  std::vector<float> pk;
  for (int k = 1; k + 1 < nb && pk.size() < count; ++k) {
    if (!(db[k] > db[k - 1] && db[k] >= db[k + 1])) continue;
    float lo = db[k], hi = db[k];
    for (int j = std::max(0, k - win); j < k; ++j) lo = std::min(lo, db[j]);
    for (int j = k; j < std::min(nb, k + win); ++j) hi = std::min(hi, db[j]);
    if (db[k] - std::max(lo, hi) >= 1.f) pk.push_back(binHz(k));
  }
  return pk;
}

inline std::vector<float> formants(const float* areas, int count, float length, FILE* dump = nullptr, float velum = 0.f) {
  const auto db = spectrum(areas, count, length, velum);
  if (dump)
    for (size_t k = 0; k < db.size(); ++k) std::fprintf(dump, "%.0f %.2f\n", binHz(int(k)), db[k]);
  return peaks(db);
}

}  // namespace vox::measure
