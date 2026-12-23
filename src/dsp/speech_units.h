// speech_units.h — finds and reads the measured speech transitions (speech_units_data.h).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

#include "phonemes.h"
#include "speech_units_data.h"

namespace vox::units {

// The unit for an onset + vowel, or a vowel + ending, by phoneme ids; -1 if there's none.
inline int find(bool onset, uint8_t nucleus, const uint8_t* cons, int nCons) {
  if (nucleus >= ph::kCount || (onset && nCons == 0)) return -1;
  const char* nuc = ph::kPhones[nucleus].arpa;
  if (std::strcmp(nuc, "AX") == 0) nuc = "AH";  // an unstressed vowel's edges are the nearest full one's
  for (int i = 0; i < kUnitCount; ++i) {
    const Unit& u = kUnits[i];
    if (u.onset != onset || u.nCons != nCons || std::strcmp(u.nucleus, nuc) != 0) continue;
    bool same = true;
    for (int k = 0; k < nCons && same; ++k) same = std::strcmp(u.cons[k], ph::kPhones[cons[k]].arpa) == 0;
    if (same) return i;
  }
  return -1;
}

// Frame `pos` (fractional) of a unit, in dB.
template <class Frame>
inline void read(int unit, float pos, Frame& out) {
  const Unit& u = kUnits[unit];
  const int i = std::clamp(int(pos), 0, u.frames - 1), k = std::min(i + 1, int(u.frames) - 1);
  const float f = std::clamp(pos - float(i), 0.f, 1.f);
  const uint8_t* a = kData + u.at + uint32_t(i) * 2 * kUnitBands;
  const uint8_t* b = kData + u.at + uint32_t(k) * 2 * kUnitBands;
  auto db = [&](int x) { const float p = 0.5f * a[x] - 100.f, q = 0.5f * b[x] - 100.f; return p + f * (q - p); };
  for (int x = 0; x < kUnitBands; ++x) { out.v[x] = db(x); out.n[x] = db(kUnitBands + x); }
}

}  // namespace vox::units
