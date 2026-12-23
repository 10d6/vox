// vox_phonemes: calibrates the consonants against English speech (research phonemes.md §8a,
// LibriSpeech), and writes src/dsp/phoneme_levels.h:
//
//  1. Fricative spectra. For /f θ s ʃ/ the frication EQ (fric::kBands gains) is fitted so the
//     radiated noise matches LibriSpeech's third-octave templates, men's on the men's tract and
//     women's on the women's at once (one EQ: the tract's length moves the peak). The tract's
//     response to the noise is measured once with a flat EQ (the EQ acts before the tract, so any
//     setting's spectrum follows exactly from it), averaged over /ɑ/, /i/ and /u/ around the gesture.
//  2. Voiced fricatives /v ð z ʒ/ use their partner's EQ; the noise's level against the voicing is
//     fitted to their own templates (voicing low, frication high).
//  3. Levels. Each consonant held steady (on /ɑ/, /i/, /u/, women's and men's tracts) is compared
//     with the plain vowel, and gets the gain that brings it to its level relative to the vowels.
//
//   vox_phonemes --write src/dsp/phoneme_levels.h
//   vox_phonemes --check [--table]
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../src/dsp/phonemes.h"
#include "../src/dsp/voice_dsp.h"
#include "../src/dsp/vowel_map.h"
#include "librispeech_templates.h"
#if __has_include("../src/dsp/phoneme_levels.h")
#include "../src/dsp/phoneme_levels.h"
#define VOX_HAVE_PHONEME_LEVELS 1
#endif

using namespace vox;
namespace ls = vox::librispeech;

namespace {

constexpr float kFs = 48000.f;
constexpr int kNfft = 4096;
static const int kGroups[2] = {1, 2};  // women, men
static const char kSex[2] = {'f', 'm'};
static const float kF0[2] = {220.f, 131.f};
static const int kVowels[3] = {5, 0, 9};  // /ɑ/, /i/, /u/
static const float kPitchSpread[5] = {0.71f, 0.84f, 1.f, 1.19f, 1.41f};

// Target level relative to the vowels (dB). Sonorants, /h/ and fricatives from LibriSpeech
// (phonemes.md §8a). Stop closures: a voiced closure's murmur ~20 dB under the vowel and a
// voiceless one silent apart from its aspiration (~/h/) [T]; affricates' closures as their fricative.
float targetDb(const char* a) {
  struct T { const char* a; float db; };
  static const T t[] = {{"M", -2.7f}, {"N", -2.2f}, {"NG", -3.0f}, {"L", -1.5f}, {"R", -1.1f}, {"W", -4.2f},
                        {"Y", -1.8f}, {"HH", -7.4f}, {"S", -8.1f}, {"Z", -7.3f}, {"SH", -5.4f}, {"ZH", -5.1f},
                        {"F", -14.9f}, {"TH", -14.7f}, {"V", -9.0f}, {"DH", -8.3f}, {"CH", -5.4f}, {"JH", -5.4f},
                        {"B", -20.f}, {"D", -20.f}, {"G", -20.f}, {"P", -7.4f}, {"T", -7.4f}, {"K", -7.4f}};
  for (const auto& e : t)
    if (std::strcmp(e.a, a) == 0) return e.db;
  return 0.f;
}

// ---- spectra ------------------------------------------------------------------------------------
void fft(std::vector<std::complex<double>>& a) {
  const size_t n = a.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(a[i], a[j]);
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    const double ang = -2 * 3.14159265358979323846 / double(len);
    const std::complex<double> wl(std::cos(ang), std::sin(ang));
    for (size_t i = 0; i < n; i += len) {
      std::complex<double> w(1);
      for (size_t k = 0; k < len / 2; ++k) {
        const auto u = a[i + k], v = a[i + k + len / 2] * w;
        a[i + k] = u + v; a[i + k + len / 2] = u - v;
        w *= wl;
      }
    }
  }
}

// Welch power spectrum (Hann, 50 % overlap), kNfft/2 bins
std::vector<double> psd(const std::vector<float>& x) {
  std::vector<double> p(kNfft / 2, 0.0), win(kNfft);
  for (int i = 0; i < kNfft; ++i) win[i] = 0.5 - 0.5 * std::cos(2 * 3.14159265358979323846 * i / kNfft);
  int segs = 0;
  std::vector<std::complex<double>> a(kNfft);
  for (size_t s = 0; s + kNfft <= x.size(); s += kNfft / 2, ++segs) {
    for (int i = 0; i < kNfft; ++i) a[size_t(i)] = x[s + size_t(i)] * win[size_t(i)];
    fft(a);
    for (int k = 0; k < kNfft / 2; ++k) p[size_t(k)] += std::norm(a[size_t(k)]);
  }
  for (auto& v : p) v /= std::max(1, segs);
  return p;
}
inline double binHz(int k) { return double(k) * kFs / kNfft; }

// Bands: LibriSpeech's 16 third-octaves, plus two above (8 and 10 kHz) that its 16 kHz audio lacks.
constexpr int kNb = ls::kBands + 2;
float bandHz(int b) { return b < ls::kBands ? ls::kHz[b] : ls::kHz[ls::kBands - 1] * std::pow(2.f, float(b - ls::kBands + 1) / 3.f); }
std::vector<double> bands(const std::vector<double>& p, const std::vector<double>* gain = nullptr) {
  std::vector<double> out(kNb, 1e-30);
  for (int b = 0; b < kNb; ++b) {
    const double lo = bandHz(b) * std::pow(2.0, -1.0 / 6), hi = bandHz(b) * std::pow(2.0, 1.0 / 6);
    for (int k = 1; k < kNfft / 2; ++k)
      if (binHz(k) >= lo && binHz(k) < hi) out[size_t(b)] += p[size_t(k)] * (gain ? (*gain)[size_t(k)] : 1.0);
  }
  return out;
}

// The EQ's power response on the Welch bins (it runs at the internal rate, 2 x kFs).
std::vector<double> eqPower(const float* db) {
  std::vector<double> g(kNfft / 2, 1.0);
  for (int b = 0; b < fric::kBands; ++b) {
    float c[5];
    fric::design(b, db[b], 2 * kFs, c);
    for (int k = 0; k < kNfft / 2; ++k) {
      const std::complex<double> z1 = std::polar(1.0, -2 * 3.14159265358979323846 * binHz(k) / (2 * kFs));
      const auto h = (double(c[0]) + double(c[1]) * z1 + double(c[2]) * z1 * z1) / (1.0 + double(c[3]) * z1 + double(c[4]) * z1 * z1);
      g[size_t(k)] *= std::norm(h);
    }
  }
  return g;
}

// ---- the model ----------------------------------------------------------------------------------
LFShapeTable gTable;

struct Setup {
  const ph::Phone* c = nullptr;  // nullptr: the plain vowel
  float voicing = -1.f;          // override (-1: the phone's)
  float breath = 0.05f;
  float fric = 0.f;
  const float* eq = nullptr;
};

std::vector<float> render(int group, int vowel, const Setup& su, float f0, int settle, int n) {
  Singer s;
  s.prepare(kFs, 777);
  s.source().setTable(&gTable);
  const float L = kGroupLength[group];
  auto& t = s.tract();
  t.configure(L);
  float a[kVowelSections];
  float back = kVowelInfo[vowel].back, close = kVowelInfo[vowel].close;
  const auto* c = su.c;
  if (c && c->back >= 0.f) { back = c->back; close = c->close; }  // glides and /r/ have their own vowel
  vowelAreas(back, close, L, a);
  VoiceParams p;
  p.f0 = f0; p.rd = 1.0f; p.vibCents = 0.f; p.jitter = 0.f; p.shimmer = 0.f; p.variation = 0.f;
  p.breath = su.breath; p.gain = 1.f;
  if (c) {
    ph::applyGesture(*c, a, L);
    p.velum = c->velum;
    p.voicing = c->voicing;
    // a voiceless stop's closure is silent; its level here is its aspiration (the release)
    if (c->kind == ph::Kind::Stop && c->voicing == 0.f) vowelAreas(back, close, L, a);
    p.breath += c->noise;
    if (c->fricCm >= 0.f) p.fricCm = c->fricCm * L / ph::kRefLength;
    if (c->kind == ph::Kind::Fricative && c->voicing > 0.f) p.rd += ph::kVoicedFricativeRd;
  }
  if (su.voicing >= 0.f) p.voicing = su.voicing;
  p.fric = su.fric;
  if (su.eq) std::copy(su.eq, su.eq + fric::kBands, p.fricEqDb);
  t.setTarget(a, kVowelSections);
  s.set(p);
  std::vector<float> buf(size_t(std::max(settle, n)), 0.f);
  s.render(buf.data(), settle);
  std::fill(buf.begin(), buf.end(), 0.f);
  s.render(buf.data(), n);
  buf.resize(size_t(n));
  return buf;
}

double rmsDb(const std::vector<float>& x) {
  double e = 0;
  for (float v : x) e += double(v) * v;
  return 10 * std::log10(e / double(x.size()) + 1e-30);
}

// ---- templates ----------------------------------------------------------------------------------
// LibriSpeech's template, extended to 8 and 10 kHz by continuing the 5-6.3 kHz slope (no rise;
// at most 6 dB per band) [T], weighted 0.3. Bands 20 dB or more below the peak are ceilings: as
// much the recordings' floor as the fricative, so the model may be quieter there but not louder
// (a low rumble under /s/ makes it sound like /h/).
struct Target { float db[kNb]; float w[kNb]; bool ceiling[kNb]; };
Target target(const char* phone, char sex) {
  Target t{};
  for (const auto& e : ls::kFricatives)
    if (std::strcmp(e.phone, phone) == 0 && e.sex == sex) {
      for (int b = 0; b < ls::kBands; ++b) { t.db[b] = e.db[b]; t.w[b] = 1.f; t.ceiling[b] = e.db[b] < -20.f; }
      const float slope = std::clamp(e.db[ls::kBands - 1] - e.db[ls::kBands - 2], -6.f, 0.f);
      for (int b = ls::kBands; b < kNb; ++b) { t.db[b] = e.db[ls::kBands - 1] + slope * float(b - ls::kBands + 1); t.w[b] = 0.3f; }
    }
  return t;
}

// Weighted RMS error (dB) of a band spectrum against a target, after the best level offset (set
// by the bands that aren't ceilings; a ceiling band counts only where the model is above it).
double fitError(const std::vector<double>& pw, const Target& t, bool all = true) {
  auto weight = [&](int b) { return all ? double(t.w[b]) : (b < ls::kBands ? 1.0 : 0.0); };
  double sw = 0, swr = 0;
  std::vector<double> r(kNb);
  for (int b = 0; b < kNb; ++b) {
    r[size_t(b)] = t.db[b] - 10 * std::log10(pw[size_t(b)]);
    if (!t.ceiling[b]) { sw += weight(b); swr += weight(b) * r[size_t(b)]; }
  }
  const double off = swr / sw;
  double e = 0, n = 0;
  for (int b = 0; b < kNb; ++b) {
    const double d = r[size_t(b)] - off;  // > 0: the model is below the target
    n += weight(b);
    if (!t.ceiling[b] || d < 0) e += weight(b) * d * d;
  }
  return std::sqrt(e / n);
}

// ---- 1. voiceless EQ --------------------------------------------------------------------------
struct EqFit { float db[fric::kBands]; double err[2]; };

EqFit fitEq(uint8_t id) {
  const auto& c = ph::kPhones[id];
  std::vector<double> base[2];
  Target tg[2];
  for (int g = 0; g < 2; ++g) {
    base[g].assign(kNfft / 2, 0.0);
    for (int v : kVowels) {  // noise only, flat EQ
      Setup su; su.c = &c; su.voicing = 0.f; su.breath = 0.f; su.fric = 1.f;
      const auto p = psd(render(kGroups[g], v, su, kF0[g], 4800, 96000));
      for (size_t k = 0; k < p.size(); ++k) base[g][k] += p[k] / 3;
    }
    tg[g] = target(c.arpa, kSex[g]);
  }
  constexpr double kRidge = 0.01;  // per dB^2: keeps the gains from wandering where nothing is measured
  auto cost = [&](const float* db) {
    const auto gp = eqPower(db);
    double e = 0;
    for (int g = 0; g < 2; ++g) { const double f = fitError(bands(base[g], &gp), tg[g]); e += f * f; }
    for (int b = 0; b < fric::kBands; ++b) e += kRidge * db[b] * db[b];
    return e;
  };
  EqFit f{};
  // coordinate descent with shrinking steps: smooth, seven parameters, cheap to evaluate
  double best = cost(f.db);
  for (float step = 8.f; step > 0.05f; step *= 0.5f) {
    for (int pass = 0; pass < 6; ++pass) {
      bool moved = false;
      for (int b = 0; b < fric::kBands; ++b)
        for (float dir : {1.f, -1.f}) {
          float trial[fric::kBands];
          std::copy(f.db, f.db + fric::kBands, trial);
          trial[b] = std::clamp(trial[b] + dir * step, -30.f, 30.f);
          const double c2 = cost(trial);
          if (c2 < best - 1e-9) { best = c2; std::copy(trial, trial + fric::kBands, f.db); moved = true; }
        }
      if (!moved) break;
    }
  }
  const auto gp = eqPower(f.db);
  for (int g = 0; g < 2; ++g) f.err[g] = fitError(bands(base[g], &gp), tg[g], false);
  return f;
}

// ---- 2. voiced fricatives: noise against voicing -------------------------------------------
// Read speech half-devoices them (LibriSpeech's voiced fraction: /z/ 0.38, /ʒ/ 0.62, /ð/ 0.67,
// /v/ 0.91), so its templates have weak voicing; singers keep them voiced (the pitch carries
// through them). The voicing bands (up to 500 Hz) of the target are raised this much [T].
constexpr float kSungVoicingDb = 10.f;
float fitMix(uint8_t id, const float* eq, double* err) {
  const auto& c = ph::kPhones[id];
  std::vector<double> pv[2], pn[2];
  Target tg[2];
  for (int g = 0; g < 2; ++g) {
    pv[g].assign(kNb, 0.0); pn[g].assign(kNb, 0.0);
    // over five pitches across an octave, so the harmonics fill the bands as in many speakers' speech
    for (int v : kVowels)
      for (float r : kPitchSpread) {
        Setup su; su.c = &c; su.breath = 0.f; su.eq = eq;
        const auto bv = bands(psd(render(kGroups[g], v, su, kF0[g] * r, 4800, 48000)));
        su.fric = 1.f;
        const auto bt = bands(psd(render(kGroups[g], v, su, kF0[g] * r, 4800, 48000)));
        for (int b = 0; b < kNb; ++b) { pv[g][size_t(b)] += bv[size_t(b)]; pn[g][size_t(b)] += std::max(bt[size_t(b)] - bv[size_t(b)], 1e-3 * bt[size_t(b)]); }
      }
    tg[g] = target(c.arpa, kSex[g]);
    for (int b = 0; b < kNb; ++b)
      if (bandHz(b) <= 500.f) { tg[g].db[b] += kSungVoicingDb; tg[g].ceiling[b] = false; }
  }
  float bestDb = 0.f;
  double best = 1e30;
  for (float db = -30.f; db <= 30.f; db += 0.25f) {
    const double m2 = std::pow(10.0, db / 10.0);
    double e = 0;
    for (int g = 0; g < 2; ++g) {
      std::vector<double> p(kNb);
      for (int b = 0; b < kNb; ++b) p[size_t(b)] = pv[g][size_t(b)] + m2 * pn[g][size_t(b)];
      const double f = fitError(p, tg[g]);
      e += f * f;
    }
    if (e < best) { best = e; bestDb = db; }
  }
  const double m2 = std::pow(10.0, bestDb / 10.0);
  for (int g = 0; g < 2; ++g) {
    std::vector<double> p(kNb);
    for (int b = 0; b < kNb; ++b) p[size_t(b)] = pv[g][size_t(b)] + m2 * pn[g][size_t(b)];
    err[g] = fitError(p, tg[g], false);
  }
  return std::pow(10.f, bestDb / 20.f);
}

// Spectral peak and centroid (0.5-7.5 kHz) of a fricative as the model makes it, for the report.
void moments(uint8_t id, int g, float mix, const float* eq, double& peak, double& centroid) {
  std::vector<double> p(kNfft / 2, 0.0);
  for (int v : kVowels) {
    Setup su; su.c = &ph::kPhones[id]; su.breath = 0.f; su.fric = mix; su.eq = eq;
    const auto q = psd(render(kGroups[g], v, su, kF0[g], 4800, 96000));
    for (size_t k = 0; k < q.size(); ++k) p[k] += q[k];
  }
  double sw = 0, swf = 0, mx = 0;
  peak = 0;
  for (int k = 0; k < kNfft / 2; ++k) {
    const double f = binHz(k);
    if (f < 500 || f > 7500) continue;
    sw += p[size_t(k)]; swf += p[size_t(k)] * f;
    if (p[size_t(k)] > mx) { mx = p[size_t(k)]; peak = f; }
  }
  centroid = swf / sw;
}

}  // namespace

int main(int argc, char** argv) {
  const bool write = argc == 3 && std::strcmp(argv[1], "--write") == 0;
  const bool check = argc >= 2 && std::strcmp(argv[1], "--check") == 0;
  const bool table = argc == 3 && std::strcmp(argv[2], "--table") == 0;
  if (!write && !check) { std::fprintf(stderr, "usage: vox_phonemes --write <phoneme_levels.h> | --check [--table]\n"); return 2; }
  gTable.build();

  float eq[ph::kCount][fric::kBands] = {};
  float mix[ph::kCount] = {};
  float gain[ph::kCount] = {};

  // 1. voiceless fricatives' spectra
  for (int k = 0; k < ph::kCount; ++k) {
    const auto& c = ph::kPhones[k];
    if (c.fricCm < 0.f || c.voicing > 0.f) continue;
    const EqFit f = fitEq(uint8_t(k));
    std::copy(f.db, f.db + fric::kBands, eq[k]);
    mix[k] = 1.f;
    if (table) {
      std::printf("%-3s EQ", c.arpa);
      for (float v : f.db) std::printf(" %+5.1f", v);
      std::printf("  | template error women %.1f dB, men %.1f dB\n", f.err[0], f.err[1]);
    }
  }
  // 2. voiced ones: the partner's EQ, their own noise level
  for (int k = 0; k < ph::kCount; ++k) {
    const auto& c = ph::kPhones[k];
    if (c.fricCm < 0.f || c.voicing == 0.f) continue;
    const uint8_t src = ph::noiseSource(uint8_t(k));
    std::copy(eq[src], eq[src] + fric::kBands, eq[k]);
    double err[2];
    mix[k] = fitMix(uint8_t(k), eq[k], err);
    if (table) std::printf("%-3s noise %+5.1f dB (with %s's EQ)  | template error women %.1f dB, men %.1f dB\n", c.arpa,
                           20 * std::log10(mix[k]), ph::kPhones[src].arpa, err[0], err[1]);
  }
  if (table) {
    std::printf("\n     peak Hz (women / men)  centroid Hz (women / men)   LibriSpeech peak / centroid\n");
    struct M { const char* a; const char* ref; };
    static const M ref[] = {{"S", "6266/4578  5825/4910"}, {"Z", "6000/4438  5555/4734"}, {"SH", "3703/2609  4022/3488"},
                            {"ZH", "3118/2734  3698/3573"}, {"F", "1758/1742  3187/3220"}, {"V", "578/500  1496/1536"},
                            {"TH", "610/1774  2442/3552"}, {"DH", "554/516  1716/1525"}};
    for (const auto& r : ref) {
      const uint8_t id = ph::lookup(r.a, std::strlen(r.a));
      double pk[2], ce[2];
      for (int g = 0; g < 2; ++g) moments(id, g, mix[id], eq[id], pk[g], ce[g]);
      std::printf("%-3s  %5.0f / %5.0f          %5.0f / %5.0f              %s\n", r.a, pk[0], pk[1], ce[0], ce[1], r.ref);
    }
    std::printf("\n");
  }
  // 3. levels against the vowels
  for (int k = 0; k < ph::kCount; ++k) {
    const auto& c = ph::kPhones[k];
    if (ph::isVowel(uint8_t(k))) continue;
    double rel = 0;
    int n = 0;
    for (int g = 0; g < 2; ++g)
      for (int v : kVowels) {
        Setup su; su.c = &c; su.fric = mix[k]; su.eq = eq[k];
        Setup vo;
        rel += rmsDb(render(kGroups[g], v, su, kF0[g], 9600, 14400)) - rmsDb(render(kGroups[g], v, vo, kF0[g], 9600, 14400));
        ++n;
      }
    const float raw = float(rel / n);
    gain[k] = targetDb(c.arpa) - raw;
    if (table) std::printf("%-3s raw %+6.1f dB re vowel, target %+6.1f, gain %+6.1f%s\n", c.arpa, raw, targetDb(c.arpa), gain[k], c.standIn ? "  (stand-in)" : "");
  }

  if (write) {
    FILE* o = std::fopen(argv[2], "w");
    if (!o) { std::perror(argv[2]); return 1; }
    std::fprintf(o, "// Generated by tools/calibrate_phonemes.cpp (vox_phonemes --write). Do not edit.\n");
    std::fprintf(o, "// Calibrated against English speech (research phonemes.md §8a, LibriSpeech, CC BY 4.0).\n");
    std::fprintf(o, "// Indexed like ph::kPhones.\n#pragma once\n\nnamespace vox::ph {\n\n");
    std::fprintf(o, "// Gain (dB) that brings each consonant, held in the model, to its level relative to the vowels; 0 for vowels.\n");
    std::fprintf(o, "inline constexpr float kLevelGainDb[%d] = {", ph::kCount);
    for (int k = 0; k < ph::kCount; ++k) std::fprintf(o, "%s%.2ff", k ? ", " : "", gain[k]);
    std::fprintf(o, "};\n\n// Frication level (fricatives; 0 otherwise): 1 for voiceless ones, the noise against the voicing for voiced ones.\n");
    std::fprintf(o, "inline constexpr float kFricMix[%d] = {", ph::kCount);
    for (int k = 0; k < ph::kCount; ++k) std::fprintf(o, "%s%.4ff", k ? ", " : "", mix[k]);
    std::fprintf(o, "};\n\n// Frication EQ (dB, fric::kHz bands), fitted to LibriSpeech's spectra.\n");
    std::fprintf(o, "inline constexpr float kFricEqDb[%d][%d] = {\n", ph::kCount, fric::kBands);
    for (int k = 0; k < ph::kCount; ++k) {
      std::fprintf(o, "    {");
      for (int b = 0; b < fric::kBands; ++b) std::fprintf(o, "%s%.2ff", b ? ", " : "", eq[k][b]);
      std::fprintf(o, "},  // %s\n", ph::kPhones[k].arpa);
    }
    std::fprintf(o, "};\n\n}  // namespace vox::ph\n");
    std::fclose(o);
    std::printf("wrote %s\n", argv[2]);
    return 0;
  }
#ifdef VOX_HAVE_PHONEME_LEVELS
  float drift = 0.f;
  for (int k = 0; k < ph::kCount; ++k) {
    drift = std::max(drift, std::fabs(gain[k] - ph::kLevelGainDb[k]));
    drift = std::max(drift, std::fabs(20.f * std::log10((mix[k] + 1e-3f) / (ph::kFricMix[k] + 1e-3f))));
    for (int b = 0; b < fric::kBands; ++b) drift = std::max(drift, std::fabs(eq[k][b] - ph::kFricEqDb[k][b]));
  }
  const bool ok = drift <= 0.5f;
  std::printf("%s  phoneme_levels.h is within %.2f dB of the model (limit 0.5)\n", ok ? "PASS" : "FAIL", drift);
  if (!ok) std::printf("      the model changed: run vox_phonemes --write src/dsp/phoneme_levels.h and commit it\n");
  return ok ? 0 : 1;
#else
  std::printf("FAIL  no src/dsp/phoneme_levels.h yet: run --write\n");
  return 1;
#endif
}
