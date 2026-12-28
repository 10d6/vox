// speech_units.h — finds and reads the measured speech transitions (speech_units_data.h).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

#include "phonemes.h"
#include "speech_units_data.h"

namespace vox::units {

// The unit for an onset + vowel, or a vowel + ending, by phoneme ids; -1 if there's none. Without one
// for this vowel, the same consonants with the nearest vowel: the unit morphs into the vowel being
// sung anyway. (For an ending, near where a diphthong ends; a diphthong alone needs its own.)
inline int find(bool onset, uint8_t nucleus, const uint8_t* cons, int nCons) {
  if (nucleus >= ph::kCount || (onset && nCons == 0)) return -1;
  const ph::Phone& want = ph::kPhones[nucleus];
  auto place = [onset](const ph::Phone& p, float& b, float& c) {
    const bool second = !onset && p.back2 >= 0.f;
    b = second ? p.back2 : p.back;
    c = second ? p.close2 : p.close;
  };
  float wb, wc;
  place(want, wb, wc);
  int best = -1;
  float near = 1e9f;
  for (int i = 0; i < kUnitCount; ++i) {
    const Unit& u = kUnits[i];
    if (u.onset != onset || u.nCons != nCons) continue;
    bool same = true;
    for (int k = 0; k < nCons && same; ++k) same = std::strcmp(u.cons[k], ph::kPhones[cons[k]].arpa) == 0;
    if (!same) continue;
    if (std::strcmp(u.nucleus, want.arpa) == 0) return i;
    if (nCons == 0) continue;
    const uint8_t v = ph::lookup(u.nucleus, std::strlen(u.nucleus));
    if (v >= ph::kCount) continue;
    float b, c;
    place(ph::kPhones[v], b, c);
    float d = (b - wb) * (b - wb) + (c - wc) * (c - wc);
    if ((ph::kPhones[v].back2 >= 0.f) != (want.back2 >= 0.f)) d += 0.1f;  // a diphthong for a plain vowel, or back
    if (d < near) { near = d; best = i; }
  }
  return best;
}

// A unit's spectra at frame `to`, in dB. The noise is the loudest of frames `from`..`to`, so a burst
// (one 5 ms frame) sounds whatever the playing speed.
template <class Frame>
inline void read(int unit, int from, int to, Frame& out) {
  constexpr int kStride = kUnitBands + kUnitNoiseBands;
  const Unit& u = kUnits[unit];
  to = std::clamp(to, 0, int(u.frames) - 1);
  from = std::clamp(from, 0, to);
  const uint8_t* at = kData + u.at + uint32_t(to) * kStride;
  for (int x = 0; x < kUnitBands; ++x) out.v[x] = 0.5f * at[x] - 100.f;
  float noise[kUnitNoiseBands];
  for (int n = 0; n < kUnitNoiseBands; ++n) {
    uint8_t top = 0;
    for (int f = from; f <= to; ++f) top = std::max(top, kData[u.at + uint32_t(f) * kStride + kUnitBands + uint32_t(n)]);
    noise[n] = 0.5f * top - 100.f;
  }
  for (int x = 0; x < kUnitBands; ++x) {  // one value per two bands, interpolated
    const float p = std::clamp((float(x) - 0.5f) * 0.5f, 0.f, float(kUnitNoiseBands - 1));
    const int n = std::min(int(p), kUnitNoiseBands - 2);
    out.n[x] = noise[n] + (p - float(n)) * (noise[n + 1] - noise[n]);
  }
}

}  // namespace vox::units
