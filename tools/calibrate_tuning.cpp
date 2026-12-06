// vox_tuning: calibrates the resonance-tuning bend (src/dsp/shaping.h) against the tract.
//
// For each fitted vowel and group it measures R1 of the plain shape and of the shape bent by
// -0.8 ... +0.8 (log-area along -cos(pi x / L)), and records ln(R1 / R1 unbent). The synth inverts
// this to find the bend that puts R1 where a tuning rule wants it. It also records how far ring,
// twang and brightness move R1, so tuning starts from the shaped vowel's R1.
//
//   vox_tuning --write src/dsp/tuning.h   measure and write (then commit the header)
//   vox_tuning --check [--table]          measure and compare with the compiled-in header
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "../src/dsp/shaping.h"
#include "tract_measure.h"

using namespace vox;

namespace {
constexpr int kBends = 9;
constexpr float kBendMin = -0.8f, kBendStep = 0.2f;

// R1 at a bend, as the peak nearest `near` (Hz; 0 = the first peak). Tracking R1 from the unbent
// shape outward keeps it from jumping to R2 where the two merge (/ɔ/).
float r1(int g, int v, float bend, float near = 0.f, Shaping s = {}) {
  const float L = kGroupLength[g];
  float a[kVowelSections];
  vowelAreas(kVowelInfo[v].back, kVowelInfo[v].close, L, a);
  s.bend = bend;
  applyShaping(a, L, s);
  const auto pk = measure::formants(a, kVowelSections, L);
  if (pk.empty()) return near;
  if (near <= 0.f) return pk[0];
  float best = pk[0];
  for (size_t i = 0; i < std::min<size_t>(pk.size(), 2); ++i)
    if (std::fabs(std::log(pk[i] / near)) < std::fabs(std::log(best / near))) best = pk[i];
  return best;
}

// R1 over the bend grid, tracked outward from 0 in steps of a quarter grid step. Where R1 merges
// with R2 into one peak (/ɔ/ bent open), the nearest peak jumps by more than 20 % in a step; R1
// then continues its last step's trend (in log) instead.
int gMerged = 0;

// ln(R1 shaped / R1 plain) for a shaping control at full setting, tracked in 8 steps.
float shapeShift(int g, int v, float f1, Shaping full) {
  float prev = f1;
  for (int k = 1; k <= 8; ++k) {
    Shaping s;
    s.ring = full.ring * k / 8.f; s.twang = full.twang * k / 8.f; s.bright = full.bright * k / 8.f;
    const float next = r1(g, v, 0.f, prev, s);
    if (std::fabs(std::log(next / prev)) > 0.2f) break;  // merged with R2: keep the last
    prev = next;
  }
  return std::log(prev / f1);
}
void track(int g, int v, float f1, float* out) {
  const int mid = kBends / 2, sub = 4;
  out[mid] = f1;
  for (int dir = -1; dir <= 1; dir += 2) {
    float prev = f1, lastStep = 0.f;
    bool merged = false;
    for (int i = 1; i <= mid; ++i) {
      for (int k = 1; k <= sub; ++k) {
        const float next = r1(g, v, dir * (float(i - 1) + float(k) / sub) * kBendStep, prev);
        if (merged || std::fabs(std::log(next / prev)) > 0.2f) {
          if (!merged) ++gMerged;
          merged = true;
          prev *= std::exp(lastStep);
        } else {
          lastStep = std::log(next / prev);
          prev = next;
        }
      }
      out[mid + dir * i] = prev;
    }
  }
}
}  // namespace

int main(int argc, char** argv) {
  const bool write = argc == 3 && std::strcmp(argv[1], "--write") == 0;
  const bool check = argc >= 2 && std::strcmp(argv[1], "--check") == 0;
  const bool table = argc == 3 && std::strcmp(argv[2], "--table") == 0;
  if (!write && !check) { std::fprintf(stderr, "usage: vox_tuning --write <tuning.h> | --check [--table]\n"); return 2; }

  float F1[kVowelGroups][kVowelCount], ln[kVowelGroups][kVowelCount][kBends];
  float shift[kVowelGroups][kVowelCount][4];  // ring, twang, bright +1, bright -1
  for (int g = 0; g < kVowelGroups; ++g)
    for (int v = 0; v < kVowelCount; ++v) {
      F1[g][v] = r1(g, v, 0.f);
      float hz[kBends];
      track(g, v, F1[g][v], hz);
      for (int i = 0; i < kBends; ++i) ln[g][v][i] = std::log(hz[i] / F1[g][v]);
      shift[g][v][0] = shapeShift(g, v, F1[g][v], Shaping{1.f, 0.f, 0.f, 0.f});
      shift[g][v][1] = shapeShift(g, v, F1[g][v], Shaping{0.f, 1.f, 0.f, 0.f});
      shift[g][v][2] = shapeShift(g, v, F1[g][v], Shaping{0.f, 0.f, 1.f, 0.f});
      shift[g][v][3] = shapeShift(g, v, F1[g][v], Shaping{0.f, 0.f, -1.f, 0.f});
      // keep the response monotonic (a bend never moves R1 back), so it can be inverted
      for (int i = kBends / 2 + 1; i < kBends; ++i) ln[g][v][i] = std::max(ln[g][v][i], ln[g][v][i - 1]);
      for (int i = kBends / 2 - 1; i >= 0; --i) ln[g][v][i] = std::min(ln[g][v][i], ln[g][v][i + 1]);
      if (table) {
        std::printf("g%d %-3s R1 %5.0f Hz:", g, kVowelInfo[v].code, F1[g][v]);
        for (int i = 0; i < kBends; ++i) std::printf(" %+5.0f%%", 100 * (std::exp(ln[g][v][i]) - 1));
        std::printf("  | ring %+3.0f%% twang %+3.0f%% bright %+3.0f%%/%+3.0f%%\n", 100 * (std::exp(shift[g][v][0]) - 1),
                    100 * (std::exp(shift[g][v][1]) - 1), 100 * (std::exp(shift[g][v][2]) - 1), 100 * (std::exp(shift[g][v][3]) - 1));
      }
    }

  if (gMerged) std::printf("R1 merged with R2 and was extrapolated in %d direction(s)\n", gMerged);
  if (write) {
    FILE* o = std::fopen(argv[2], "w");
    if (!o) { std::perror(argv[2]); return 1; }
    std::fprintf(o, "// Generated by tools/calibrate_tuning.cpp (vox_tuning --write). Do not edit.\n");
    std::fprintf(o, "// R1 of each fitted vowel (Hz) and ln(R1 / R1 unbent) under the resonance-tuning bend.\n");
    std::fprintf(o, "#pragma once\n\nnamespace vox::tuning {\n\n");
    std::fprintf(o, "constexpr int kBends = %d;\nconstexpr float kBendMin = %.1ff, kBendStep = %.1ff;\n", kBends, kBendMin, kBendStep);
    std::fprintf(o, "inline constexpr float kF1[%d][%d] = {\n", kVowelGroups, kVowelCount);
    for (int g = 0; g < kVowelGroups; ++g) {
      std::fprintf(o, "  {");
      for (int v = 0; v < kVowelCount; ++v) std::fprintf(o, "%s%.1ff", v ? ", " : "", F1[g][v]);
      std::fprintf(o, "},\n");
    }
    std::fprintf(o, "};\ninline constexpr float kLnF1[%d][%d][kBends] = {\n", kVowelGroups, kVowelCount);
    for (int g = 0; g < kVowelGroups; ++g) {
      std::fprintf(o, "  {");
      for (int v = 0; v < kVowelCount; ++v) {
        std::fprintf(o, "%s{", v ? ", " : "");
        for (int i = 0; i < kBends; ++i) std::fprintf(o, "%s%.4ff", i ? ", " : "", ln[g][v][i]);
        std::fprintf(o, "}");
      }
      std::fprintf(o, "},\n");
    }
    std::fprintf(o, "};\n// ln(R1 shaped / R1 plain) at ring 1, twang 1, brightness +1 and brightness -1\n");
    std::fprintf(o, "inline constexpr float kShapeLnF1[%d][%d][4] = {\n", kVowelGroups, kVowelCount);
    for (int g = 0; g < kVowelGroups; ++g) {
      std::fprintf(o, "  {");
      for (int v = 0; v < kVowelCount; ++v)
        std::fprintf(o, "%s{%.4ff, %.4ff, %.4ff, %.4ff}", v ? ", " : "", shift[g][v][0], shift[g][v][1], shift[g][v][2], shift[g][v][3]);
      std::fprintf(o, "},\n");
    }
    std::fprintf(o, "};\n\n}  // namespace vox::tuning\n");
    std::fclose(o);
    std::printf("wrote %s\n", argv[2]);
    return 0;
  }
  float drift = 0.f;
  for (int g = 0; g < kVowelGroups; ++g)
    for (int v = 0; v < kVowelCount; ++v) {
      drift = std::max(drift, std::fabs(std::log(F1[g][v] / tuning::kF1[g][v])));
      for (int i = 0; i < kBends; ++i) drift = std::max(drift, std::fabs(ln[g][v][i] - tuning::kLnF1[g][v][i]));
      for (int k = 0; k < 4; ++k) drift = std::max(drift, std::fabs(shift[g][v][k] - tuning::kShapeLnF1[g][v][k]));
    }
  const bool ok = drift <= 0.02f;
  std::printf("%s  tuning.h is within %.1f %% of the tract (limit 2 %%)\n", ok ? "PASS" : "FAIL", 100 * drift);
  if (!ok) std::printf("      the tract changed: run vox_tuning --write src/dsp/tuning.h and commit it\n");
  return ok ? 0 : 1;
}
