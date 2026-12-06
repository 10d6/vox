// vox_levels: measures how loud the voice model is on its own, so the synth can set its level from
// the dynamics control instead (docs/dynamics.md).
//
// The raw model's level (RMS of a steady note, no noise or vibrato, unit gain) depends on f0, Rd,
// the vowel and the tract length. This renders the grid f0 x Rd x vowel x group, fits it as
// L = M(f0, group, vowel) + B(Rd), and either writes the fit as src/dsp/levels.h or checks the
// header in the tree against a fresh measurement.
//
//   vox_levels --write src/dsp/levels.h    measure, fit, write (then commit the header)
//   vox_levels --check                     measure, compare with the compiled-in header; exit 1 if
//                                          it has drifted (the model changed: re-run --write)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../src/dsp/voice_dsp.h"
#include "../src/dsp/vowel_map.h"
#if __has_include("../src/dsp/levels.h")
#include "../src/dsp/levels.h"
#define VOX_HAVE_LEVELS 1
#endif

using namespace vox;

namespace {

constexpr float kSr = 48000.f;
constexpr int kF0s = 31;   // 55 Hz ... 1760 Hz in sixth-octave steps (f0At)
constexpr int kRds = 9;    // Rd 0.3 ... 2.7
float f0At(int i) { return 55.f * std::exp2(i * 5.f / (kF0s - 1)); }  // 5 octaves
float rdAt(int i) { return 0.3f + i * 0.3f; }

LFShapeTable gTable;

float rawLevelDb(float f0, float rd, int group, int vowel) {
  Singer s;
  s.prepare(kSr, 12345);
  s.source().setTable(&gTable);
  auto& t = s.tract();
  t.configure(kGroupLength[group]);
  float a[kVowelSections];
  vowelAreas(kVowelInfo[vowel].back, kVowelInfo[vowel].close, kGroupLength[group], a);
  t.setTarget(a, kVowelSections);
  VoiceParams p;
  p.f0 = f0; p.rd = rd; p.breath = 0.f; p.vibCents = 0.f; p.jitter = 0.f; p.shimmer = 0.f;
  p.flutterCents = 0.f; p.gain = 1.f;
  s.set(p);
  static float buf[48000];
  const int settle = int(0.25f * kSr), n = int(0.4f * kSr);
  std::fill(buf, buf + settle, 0.f);
  s.render(buf, settle);
  std::fill(buf, buf + n, 0.f);
  s.render(buf, n);
  double e = 0;
  for (int i = 0; i < n; ++i) e += double(buf[i]) * buf[i];
  return float(10 * std::log10(e / n + 1e-30));
}

}  // namespace

int main(int argc, char** argv) {
  const bool write = argc == 3 && std::strcmp(argv[1], "--write") == 0;
  const bool check = argc == 2 && std::strcmp(argv[1], "--check") == 0;
  if (!write && !check) { std::fprintf(stderr, "usage: vox_levels --write <levels.h> | --check\n"); return 2; }
  gTable.build();

  // L[f][r][g][v]
  std::vector<float> L(kF0s * kRds * kVowelGroups * kVowelCount);
  auto at = [&](int f, int r, int g, int v) -> float& { return L[((f * kRds + r) * kVowelGroups + g) * kVowelCount + v]; };
  for (int f = 0; f < kF0s; ++f)
    for (int r = 0; r < kRds; ++r)
      for (int g = 0; g < kVowelGroups; ++g)
        for (int v = 0; v < kVowelCount; ++v) at(f, r, g, v) = rawLevelDb(f0At(f), rdAt(r), g, v);

  if (const char* dump = std::getenv("VOX_LEVELS_DUMP")) {  // raw grid for offline study
    FILE* d = std::fopen(dump, "w");
    for (int f = 0; f < kF0s; ++f) for (int r = 0; r < kRds; ++r) for (int g = 0; g < kVowelGroups; ++g) for (int v = 0; v < kVowelCount; ++v)
      std::fprintf(d, "%g %g %d %d %.3f\n", f0At(f), rdAt(r), g, v, at(f, r, g, v));
    std::fclose(d);
  }
  // Fit: L = M(f0, group, vowel) + B(Rd). M is the mean over Rd, smoothed along log f0 (Gaussian,
  // sigma 1/6 octave) so it follows the smooth trends but not the ripple of single harmonics
  // landing on formants; B is the mean Rd effect. What's left (about 2-2.7 dB RMS in each group's
  // singing range) is level that depends on timbre, as in a real voice.
  static float M[kF0s][kVowelGroups][kVowelCount], Mraw[kF0s][kVowelGroups][kVowelCount];
  float B[kRds] = {};
  for (int f = 0; f < kF0s; ++f)
    for (int g = 0; g < kVowelGroups; ++g)
      for (int v = 0; v < kVowelCount; ++v) {
        double s = 0;
        for (int r = 0; r < kRds; ++r) s += at(f, r, g, v);
        Mraw[f][g][v] = float(s / kRds);
      }
  for (int r = 0; r < kRds; ++r) {
    double s = 0; int n = 0;
    for (int f = 0; f < kF0s; ++f) for (int g = 0; g < kVowelGroups; ++g) for (int v = 0; v < kVowelCount; ++v) { s += at(f, r, g, v) - Mraw[f][g][v]; ++n; }
    B[r] = float(s / n);
  }
  const double sigma = 1.0 / 6.0, step = 5.0 / (kF0s - 1);
  for (int f = 0; f < kF0s; ++f)
    for (int g = 0; g < kVowelGroups; ++g)
      for (int v = 0; v < kVowelCount; ++v) {
        double s = 0, w = 0;
        for (int k = 0; k < kF0s; ++k) {
          const double d = (k - f) * step / sigma, wk = std::exp(-0.5 * d * d);
          s += wk * Mraw[k][g][v]; w += wk;
        }
        M[f][g][v] = float(s / w);
      }
  // residuals in each group's singing range
  static const float lo[kVowelGroups] = {160, 160, 65}, hi[kVowelGroups] = {1100, 1100, 520};
  double rsAll = 0; int nAll = 0;
  for (int g = 0; g < kVowelGroups; ++g) {
    double rs = 0; int n = 0; float worst = 0;
    for (int f = 0; f < kF0s; ++f) {
      if (f0At(f) < lo[g] || f0At(f) > hi[g]) continue;
      for (int r = 0; r < kRds; ++r)
        for (int v = 0; v < kVowelCount; ++v) {
          const float e = at(f, r, g, v) - (M[f][g][v] + B[r]);
          rs += double(e) * e; ++n; worst = std::max(worst, std::fabs(e));
        }
    }
    rsAll += rs; nAll += n;
    std::printf("group %d (%.0f-%.0f Hz): residual RMS %.2f dB, worst %.1f dB\n", g, lo[g], hi[g], std::sqrt(rs / n), worst);
  }
  const double rmsAll = std::sqrt(rsAll / nAll);
  std::printf("B(Rd):"); for (int r = 0; r < kRds; ++r) std::printf(" %.1f:%.1f", rdAt(r), B[r]); std::printf("\n");

  if (write) {
    FILE* o = std::fopen(argv[2], "w");
    if (!o) { std::perror(argv[2]); return 1; }
    std::fprintf(o, "// Generated by tools/calibrate_levels.cpp (vox_levels --write). Do not edit.\n");
    std::fprintf(o, "// The raw voice model's level in dB (RMS of a steady note at unit gain, no noise or vibrato,\n");
    std::fprintf(o, "// 48 kHz) as kM[f0][group][vowel] + kB[Rd]. Residual in the singing ranges: RMS %.2f dB.\n", rmsAll);
    std::fprintf(o, "#pragma once\n\nnamespace vox::levels {\n\n");
    std::fprintf(o, "constexpr int kF0s = %d;  // f0 = 55 Hz * 2^(5 i / %d)\n", kF0s, kF0s - 1);
    std::fprintf(o, "constexpr int kRds = %d;  // Rd = 0.3 + 0.3 i\n", kRds);
    std::fprintf(o, "inline constexpr float kB[kRds] = {"); for (int r = 0; r < kRds; ++r) std::fprintf(o, "%s%.3ff", r ? ", " : "", B[r]); std::fprintf(o, "};\n");
    std::fprintf(o, "inline constexpr float kM[kF0s][%d][%d] = {\n", kVowelGroups, kVowelCount);
    for (int f = 0; f < kF0s; ++f) {
      std::fprintf(o, "  {");
      for (int g = 0; g < kVowelGroups; ++g) {
        std::fprintf(o, "%s{", g ? ", " : "");
        for (int v = 0; v < kVowelCount; ++v) std::fprintf(o, "%s%.2ff", v ? ", " : "", M[f][g][v]);
        std::fprintf(o, "}");
      }
      std::fprintf(o, "},\n");
    }
    std::fprintf(o, "};\n\n}  // namespace vox::levels\n");
    std::fclose(o);
    std::printf("wrote %s\n", argv[2]);
    return 0;
  }
#ifdef VOX_HAVE_LEVELS
  float drift = 0;
  for (int r = 0; r < kRds; ++r) drift = std::max(drift, std::fabs(B[r] - levels::kB[r]));
  for (int f = 0; f < kF0s; ++f) for (int g = 0; g < kVowelGroups; ++g) for (int v = 0; v < kVowelCount; ++v)
    drift = std::max(drift, std::fabs(M[f][g][v] - levels::kM[f][g][v]));
  const bool ok = drift <= 0.5f;
  std::printf("%s  levels.h is within %.2f dB of the model (limit 0.5)\n", ok ? "PASS" : "FAIL", drift);
  if (!ok) std::printf("      the model's level changed: run vox_levels --write src/dsp/levels.h and commit it\n");
  return ok ? 0 : 1;
#else
  std::printf("FAIL  no src/dsp/levels.h yet: run --write\n");
  return 1;
#endif
}
