// F1-F3 of Vox's tract (14.6 cm) over the vowel map: "back close F1 F2 F3" per line (tools/measure_vowels.py).
#include <cstdio>
#include <vector>

#include "../src/dsp/speech_edges.h"
#include "../src/dsp/vowel_map.h"
int main() {
  constexpr float kL = 14.6f, kSr = 96000.f;
  for (int i = 0; i <= 50; ++i)
    for (int j = 0; j <= 50; ++j) {
      const float b = i * 0.02f, c = j * 0.02f;
      float areas[vox::kVowelSections];
      vox::vowelAreas(b, c, kL, areas);
      vox::Tract t;
      t.prepare(kSr); t.configure(kL); t.snap(); t.setTarget(areas, vox::kVowelSections); t.setVelum(0.f); t.setLosses(0.0004f); t.setGlottalReflection(vox::kGlottisClosedR);
      std::vector<float> h(4800);
      for (size_t n = 0; n < h.size(); ++n) h[n] = t.step(n == 0 ? 1.f : 0.f) * std::exp(-3.14159f * 60.f * float(n) / kSr);  // (60 Hz wider: no ripple from the cut-off)
      float f[3] = {}, p1 = 0.f, p2 = 0.f; int k = 0;
      for (float hz = 200.f; hz < 5000.f && k < 3; hz += 10.f) {
        double re = 0, im = 0;
        for (size_t n = 0; n < h.size(); ++n) { const double a = 2 * 3.141592653589793 * hz * n / kSr; re += h[n] * std::cos(a); im += h[n] * std::sin(a); }
        const float e = float(re * re + im * im);
        if (p1 > p2 && p1 > e && p2 > 0.f) f[k++] = hz - 10.f;
        p2 = p1; p1 = e;
      }
      if (k == 3) std::printf("%g %g %g %g %g\n", b, c, f[0], f[1], f[2]);
    }
}
