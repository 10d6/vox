// vox_formants: checks that the tract still sings the vowels it was fitted to.
//
// For each fitted vowel (12 vowels x children, women, men) it builds the shape through the same
// path the synth uses (vowel map point + tract length -> vowelAreas -> Tract), takes the tract's
// impulse response (tract_measure.h), picks the first four spectral peaks and compares F1-F3 with
// Hillenbrand's means. It also checks that a length between two groups
// gives formants between theirs.
//
//   vox_formants [--table]     exit 1 on failure; --table prints every vowel
//   vox_formants --spectrum <back> <close> <length cm>   the impulse response's spectrum, Hz dB
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "../src/dsp/vowel_map.h"
#include "tract_measure.h"

using namespace vox;

namespace {

std::vector<float> formants(float back, float close, float length, FILE* dump = nullptr) {
  float a[kVowelSections];
  vowelAreas(back, close, length, a);
  return measure::formants(a, kVowelSections, length, dump);
}

float median(std::vector<float> v) {
  std::sort(v.begin(), v.end());
  return v.empty() ? 0.f : v[v.size() / 2];
}

}  // namespace

int main(int argc, char** argv) {
  if (argc == 5 && std::strcmp(argv[1], "--spectrum") == 0) {  // --spectrum back close length: Hz dB
    formants(float(std::atof(argv[2])), float(std::atof(argv[3])), float(std::atof(argv[4])), stdout);
    return 0;
  }
  const bool table = argc > 1 && std::strcmp(argv[1], "--table") == 0;
  static const char* groups[] = {"children", "women", "men"};
  // Limits: a little above what the shapes reach today (median 1.4-2.5 %, worst ~14 %, KB §8.3).
  const float kMedianLimit = 3.5f, kWorstLimit = 20.f;
  int failures = 0;
  std::vector<std::vector<float>> found(kVowelGroups * kVowelCount);
  for (int g = 0; g < kVowelGroups; ++g) {
    std::vector<float> errs;
    float worst = 0.f;
    const char* worstName = "";
    for (int v = 0; v < kVowelCount; ++v) {
      const auto& info = kVowelInfo[v];
      const auto f = formants(info.back, info.close, kGroupLength[g]);
      found[g * kVowelCount + v] = f;
      if (table) std::printf("%-8s %-3s", groups[g], info.code);
      for (int k = 0; k < 3; ++k) {
        const float target = kTargetFormants[g][v][k];
        const float e = k < int(f.size()) ? 100.f * (f[k] / target - 1.f) : 100.f;
        errs.push_back(std::fabs(e));
        if (std::fabs(e) > worst) { worst = std::fabs(e); worstName = info.code; }
        if (table) std::printf("  F%d %5.0f/%5.0f (%+5.1f%%)", k + 1, k < int(f.size()) ? f[k] : 0.f, target, e);
      }
      if (table) std::printf("\n");
    }
    const float med = median(errs);
    const bool ok = med <= kMedianLimit && worst <= kWorstLimit;
    std::printf("%s  %-8s median |error| F1-F3 %.1f %% (limit %.1f), worst %.1f %% (%s; limit %.0f)\n",
                ok ? "PASS" : "FAIL", groups[g], med, kMedianLimit, worst, worstName, kWorstLimit);
    failures += !ok;
  }
  // a length half way between women and men: F1 and F2 between theirs (5 % slack for peak picking)
  const float mid = 0.5f * (kGroupLength[1] + kGroupLength[2]);
  int outside = 0;
  for (int v = 0; v < kVowelCount; ++v) {
    const auto f = formants(kVowelInfo[v].back, kVowelInfo[v].close, mid);
    const auto &fw = found[1 * kVowelCount + v], &fm = found[2 * kVowelCount + v];
    for (int k = 0; k < 2; ++k) {
      if (k >= int(f.size()) || k >= int(fw.size()) || k >= int(fm.size())) { ++outside; continue; }
      const float lo = std::min(fw[k], fm[k]) * 0.95f, hi = std::max(fw[k], fm[k]) * 1.05f;
      if (f[k] < lo || f[k] > hi) {
        ++outside;
        std::printf("      %s F%d at %.1f cm: %.0f Hz, outside %.0f-%.0f\n", kVowelInfo[v].code, k + 1, mid, f[k], lo, hi);
      }
    }
  }
  const bool midOk = outside <= 1;
  std::printf("%s  a %.1f cm tract sits between women and men (%d of %d F1/F2 outside)\n", midOk ? "PASS" : "FAIL", mid,
              outside, 2 * kVowelCount);
  failures += !midOk;
  std::printf(failures ? "FAILED: %d\n" : "OK\n", failures);
  return failures ? 1 : 0;
}
