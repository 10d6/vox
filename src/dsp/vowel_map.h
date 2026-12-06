// vowel_map.h — a tract shape for any point on the vowel map and any tract length.
//
// The map (back, close) in [0, 1]^2 holds the 12 fitted vowels (vowels.h). A point inside their
// convex hull blends the log areas of its Delaunay triangle's three vowels by barycentric weight;
// a point outside is moved to the nearest point of the hull. The tract length blends between the
// fitted groups (children 13.6 cm, women 14.6 cm, men 17.1 cm); beyond them the nearest group's
// shape is used, stretched to the length. Real-time safe: no allocation, a few hundred flops.
#pragma once
#include <algorithm>
#include <cmath>

#include "vowels.h"

namespace vox {

struct VowelWeights {
  int v[3] = {0, 0, 0};
  float w[3] = {1.f, 0.f, 0.f};
};

inline VowelWeights locateVowel(float back, float close) {
  back = std::clamp(back, 0.f, 1.f);
  close = std::clamp(close, 0.f, 1.f);
  VowelWeights out;
  for (const auto& t : kVowelTriangle) {
    const auto &a = kVowelInfo[t[0]], &b = kVowelInfo[t[1]], &c = kVowelInfo[t[2]];
    const float det = (b.close - c.close) * (a.back - c.back) + (c.back - b.back) * (a.close - c.close);
    if (std::fabs(det) < 1e-9f) continue;
    const float l0 = ((b.close - c.close) * (back - c.back) + (c.back - b.back) * (close - c.close)) / det;
    const float l1 = ((c.close - a.close) * (back - c.back) + (a.back - c.back) * (close - c.close)) / det;
    const float l2 = 1.f - l0 - l1;
    const float tol = -1e-5f;
    if (l0 >= tol && l1 >= tol && l2 >= tol) {
      out.v[0] = t[0]; out.v[1] = t[1]; out.v[2] = t[2];
      const float s0 = std::max(l0, 0.f), s1 = std::max(l1, 0.f), s2 = std::max(l2, 0.f), sum = s0 + s1 + s2;
      out.w[0] = s0 / sum; out.w[1] = s1 / sum; out.w[2] = s2 / sum;
      return out;
    }
  }
  // outside the hull: nearest point on its edges
  float best = 1e9f;
  for (const auto& e : kVowelHull) {
    const auto &a = kVowelInfo[e[0]], &b = kVowelInfo[e[1]];
    const float dx = b.back - a.back, dy = b.close - a.close;
    const float t = std::clamp(((back - a.back) * dx + (close - a.close) * dy) / (dx * dx + dy * dy), 0.f, 1.f);
    const float px = a.back + t * dx - back, py = a.close + t * dy - close;
    const float d = px * px + py * py;
    if (d < best) {
      best = d;
      out.v[0] = e[0]; out.v[1] = e[1]; out.v[2] = e[1];
      out.w[0] = 1.f - t; out.w[1] = t; out.w[2] = 0.f;
    }
  }
  return out;
}

// Blend of the fitted groups for a tract length: two groups and the weight of the second.
struct GroupWeights { int g0 = 0, g1 = 0; float w1 = 0.f; };
inline GroupWeights locateGroup(float lengthCm) {
  GroupWeights g;
  if (lengthCm <= kGroupLength[0]) return g;
  for (int i = 0; i + 1 < kVowelGroups; ++i) {
    if (lengthCm <= kGroupLength[i + 1]) {
      g.g0 = i; g.g1 = i + 1;
      g.w1 = (lengthCm - kGroupLength[i]) / (kGroupLength[i + 1] - kGroupLength[i]);
      return g;
    }
  }
  g.g0 = g.g1 = kVowelGroups - 1;
  return g;
}

// Areas (cm^2) at kVowelSections points, glottis to lips, for located vowel and group weights.
inline void vowelAreas(const VowelWeights& v, const GroupWeights& g, float* areas) {
  for (int s = 0; s < kVowelSections; ++s) {
    float la0 = 0.f, la1 = 0.f;
    for (int k = 0; k < 3; ++k) {
      la0 += v.w[k] * kLogArea[g.g0][v.v[k]][s];
      la1 += v.w[k] * kLogArea[g.g1][v.v[k]][s];
    }
    areas[s] = std::exp(la0 + g.w1 * (la1 - la0));
  }
}

// ... for a map point and a tract length.
inline void vowelAreas(float back, float close, float lengthCm, float* areas) {
  vowelAreas(locateVowel(back, close), locateGroup(lengthCm), areas);
}

}  // namespace vox
