// phonemes.h — the sounds Vox sings, as targets for the tract (docs/lyrics.md).
//
// Phonemes are ARPAbet (CMUdict's symbols, stress digits dropped, except that unstressed AH0 is a
// schwa). Each is a point on the vowel map (two for a diphthong), or a consonant gesture laid on
// the neighbouring vowel's shape: a constriction at a place, the lips, the velum, voicing, noise.
//
// v1 (research phonemes.md §1): the vowels and diphthongs, /m n ŋ/, /l/, /w j/, plus /r/ (a glide
// toward /ɝ/ with slightly rounded lips: F3 at ~0.7 of the vowels', research §8a) and /h/ (aspiration
// through the vowel's shape). Fricatives (M3b) are frication noise in front of a narrowing. Stops
// and affricates' closures are rough stand-ins ("standIn") until M3c: a closure at the right place,
// with breath noise from the glottis for the release.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

#include "vowels.h"

namespace vox::ph {

enum class Kind : uint8_t { Vowel, Diphthong, Nasal, Liquid, Glide, Aspirate, Stop, Fricative, Affricate };

// Where a consonant narrows the tract, as distances from the lips (cm, for a 17.1 cm tract;
// scaled with the tract length). Research phonemes.md §3-5 [T for the exact spans].
struct Place { float from, to; };
constexpr Place kNone{0.f, 0.f}, kLips{0.f, 1.0f}, kLabioDental{0.f, 0.6f}, kDental{1.0f, 1.6f},
    kAlveolar{1.6f, 2.6f}, kPostAlveolar{2.4f, 3.6f}, kPalatal{3.0f, 5.0f}, kVelar{6.0f, 8.0f},
    kSibilant{1.0f, 1.8f};  // /s z/: the groove just behind the teeth (its front cavity sets the 4-6 kHz peak)
constexpr float kRefLength = 17.1f;
constexpr float kClosed = 0.02f;  // cm^2: a closure (the waveguide keeps a sliver open)
// Voiced fricatives' voicing is weak and low (the narrow constriction leaves little pressure across
// the glottis): their pulse shape is this much breathier (Rd) [T, fitted by ear to research §8a's
// "voicing band 10-25 dB above the frication"].
constexpr float kVoicedFricativeRd = 1.0f;
// cm^2: the least opening in front of a fricative made behind the lips (then its lips factor): sound
// leaves through the lip opening in this model, and a rounded vowel's small one smothers the hiss [T]
constexpr float kFricativeLipArea = 8.0f;

struct Phone {
  const char* arpa;
  Kind kind;
  float back = -1.f, close = -1.f;    // vowel map point (vowels, glides /w j r/); -1: the nucleus's
  float back2 = -1.f, close2 = -1.f;  // a diphthong's second element
  Place place = kNone;
  float area = 0.f;        // cm^2 at the place (absolute)
  float lips = 1.f;        // lip area multiplier (last 1 cm)
  float velum = 0.f;       // cm^2
  float voicing = 1.f;     // 0..1
  float noise = 0.f;       // extra breath noise (same units as src.breath)
  float ms = 0.f;          // base duration of a consonant (sung, before the consonant-length control)
  bool standIn = false;    // a rough stand-in until M3c (stops)
  float fricCm = -1.f;     // fricatives: frication enters this far from the lips (cm, 17.1 cm tract)
};

// vowel map points (vowels.h order: iy ih ei eh ae ah aw oa oo uw uh er)
constexpr float P(int v, bool b) { return b ? kVowelInfo[v].back : kVowelInfo[v].close; }
#define VX(v) P(v, true), P(v, false)

inline constexpr Phone kPhones[] = {
    // vowels. The map's points are Michigan speakers' (Hillenbrand 1995), whose /ae/ is raised and /aa/
    // fronted: these two are where the transitions' speaker has them (tools/measure_vowels.py)
    {"AA", Kind::Vowel, 0.76f, 0.12f},
    {"AE", Kind::Vowel, 0.32f, 0.04f},
    {"AH", Kind::Vowel, VX(10)},
    // schwa (CMUdict's AH0): held on a note it opens to "uh", as singers do. (The middle of the map, where
    // a spoken schwa belongs, is next to /er/ and sounded like it: F3 2140 Hz against 2900.)
    {"AX", Kind::Vowel, VX(10)},
    {"AO", Kind::Vowel, VX(6)},
    {"EH", Kind::Vowel, VX(3)},
    {"ER", Kind::Vowel, VX(11)},
    {"IH", Kind::Vowel, VX(1)},
    {"IY", Kind::Vowel, VX(0)},
    {"UH", Kind::Vowel, VX(8)},
    {"UW", Kind::Vowel, VX(9)},
    // diphthongs: hold the first element, glide to the second at the note's end (research §2)
    {"AW", Kind::Diphthong, VX(5), VX(8)},
    {"AY", Kind::Diphthong, VX(5), VX(1)},
    // (/ey/ is held more open than the map's point, at about 580/2430 Hz as sung: there, at 466/2637, "grace" was heard as "grease")
    {"EY", Kind::Diphthong, 0.14f, 0.32f, VX(1)},
    {"OW", Kind::Diphthong, VX(7), VX(8)},
    {"OY", Kind::Diphthong, VX(6), VX(1)},
    // nasals: oral closure, velum open (research §3.1; KB §3.4's hum used 1.2 cm^2)
    {"M", Kind::Nasal, -1, -1, -1, -1, kLips, kClosed, 1.f, 1.2f, 1.f, 0.f, 70.f},
    {"N", Kind::Nasal, -1, -1, -1, -1, kAlveolar, kClosed, 1.f, 1.2f, 1.f, 0.f, 60.f},
    {"NG", Kind::Nasal, -1, -1, -1, -1, kVelar, kClosed, 1.f, 1.2f, 1.f, 0.f, 80.f},
    // liquids and glides (research §3.2-3.3, §8a)
    {"L", Kind::Liquid, -1, -1, -1, -1, kAlveolar, 0.2f, 1.f, 0.f, 1.f, 0.f, 60.f},
    {"R", Kind::Liquid, VX(11), -1, -1, kNone, 0.f, 0.85f, 0.f, 1.f, 0.f, 60.f},  // F1, F2 as LibriSpeech; F3 0.66 of the vowels'
    {"W", Kind::Glide, VX(9), -1, -1, kNone, 0.f, 0.45f, 0.f, 1.f, 0.f, 50.f},
    {"Y", Kind::Glide, VX(0), -1, -1, kPalatal, 0.3f, 1.f, 0.f, 1.f, 0.f, 50.f},
    // /h/: aspiration through the vowel's shape (research §4)
    {"HH", Kind::Aspirate, -1, -1, -1, -1, kNone, 0.f, 1.f, 0.f, 0.f, 0.35f, 60.f},
    // stand-ins until M3c: closure (voiced: murmur; voiceless: silence, then aspiration)
    {"B", Kind::Stop, -1, -1, -1, -1, kLips, kClosed, 1.f, 0.f, 0.6f, 0.f, 50.f, true},
    {"D", Kind::Stop, -1, -1, -1, -1, kAlveolar, kClosed, 1.f, 0.f, 0.6f, 0.f, 45.f, true},
    {"G", Kind::Stop, -1, -1, -1, -1, kVelar, kClosed, 1.f, 0.f, 0.6f, 0.f, 50.f, true},
    {"P", Kind::Stop, -1, -1, -1, -1, kLips, kClosed, 1.f, 0.f, 0.f, 0.35f, 55.f, true},
    {"T", Kind::Stop, -1, -1, -1, -1, kAlveolar, kClosed, 1.f, 0.f, 0.f, 0.35f, 50.f, true},
    {"K", Kind::Stop, -1, -1, -1, -1, kVelar, kClosed, 1.f, 0.f, 0.f, 0.35f, 55.f, true},
    // fricatives (M3b, docs/fricatives.md): a narrowing at the place, frication noise entering just in
    // front of it (sibilants: at the teeth, where the jet strikes). Spectra and levels: vox_phonemes.
    // Voiced ones add voicing to their voiceless partner's noise (research §8a).
    {"F", Kind::Fricative, -1, -1, -1, -1, kLabioDental, 0.15f, 1.f, 0.f, 0.f, 0.f, 90.f, false, 0.f},
    {"V", Kind::Fricative, -1, -1, -1, -1, kLabioDental, 0.15f, 1.f, 0.f, 0.8f, 0.f, 60.f, false, 0.f},
    {"TH", Kind::Fricative, -1, -1, -1, -1, kDental, 0.15f, 1.f, 0.f, 0.f, 0.f, 80.f, false, 1.0f},
    {"DH", Kind::Fricative, -1, -1, -1, -1, kDental, 0.15f, 1.f, 0.f, 0.8f, 0.f, 50.f, false, 1.0f},
    {"S", Kind::Fricative, -1, -1, -1, -1, kSibilant, 0.1f, 1.f, 0.f, 0.f, 0.f, 100.f, false, 0.6f},
    {"Z", Kind::Fricative, -1, -1, -1, -1, kSibilant, 0.1f, 1.f, 0.f, 0.8f, 0.f, 80.f, false, 0.6f},
    {"SH", Kind::Fricative, -1, -1, -1, -1, kPostAlveolar, 0.2f, 0.7f, 0.f, 0.f, 0.f, 110.f, false, 1.0f},
    {"ZH", Kind::Fricative, -1, -1, -1, -1, kPostAlveolar, 0.2f, 0.7f, 0.f, 0.8f, 0.f, 80.f, false, 1.0f},
    // affricates: a closure released into /ʃ ʒ/ (the closure part is a stand-in until M3c)
    {"CH", Kind::Affricate, -1, -1, -1, -1, kPostAlveolar, kClosed, 0.7f, 0.f, 0.f, 0.45f, 85.f, true},
    {"JH", Kind::Affricate, -1, -1, -1, -1, kPostAlveolar, kClosed, 0.7f, 0.f, 0.8f, 0.35f, 70.f, true},
};
#undef VX
constexpr int kCount = int(sizeof(kPhones) / sizeof(kPhones[0]));
constexpr uint8_t kNoPhone = 255;

inline bool isVowel(uint8_t id) {
  return id < kCount && (kPhones[id].kind == Kind::Vowel || kPhones[id].kind == Kind::Diphthong);
}

// ARPAbet symbol (stress digits allowed: "AH0" is the schwa) to an id, or kNoPhone.
inline uint8_t lookup(const char* sym, size_t len) {
  char s[4] = {0, 0, 0, 0};
  size_t n = 0;
  bool unstressed = false;
  for (size_t i = 0; i < len && n < 3; ++i) {
    const char c = sym[i];
    if (c >= '0' && c <= '9') { unstressed = c == '0'; continue; }
    s[n++] = (c >= 'a' && c <= 'z') ? char(c - 32) : c;
  }
  if (unstressed && std::strcmp(s, "AH") == 0) std::strcpy(s, "AX");
  for (int i = 0; i < kCount; ++i)
    if (std::strcmp(kPhones[i].arpa, s) == 0) return uint8_t(i);
  return kNoPhone;
}

// A fricative's noise: voiced ones use their voiceless partner's (V F, DH TH, Z S, ZH SH).
inline uint8_t noiseSource(uint8_t id) {
  if (id >= kCount) return id;
  static constexpr const char* pairs[4][2] = {{"V", "F"}, {"DH", "TH"}, {"Z", "S"}, {"ZH", "SH"}};
  for (const auto& pr : pairs)
    if (std::strcmp(kPhones[id].arpa, pr[0]) == 0) return lookup(pr[1], std::strlen(pr[1]));
  return id;
}

// Lays a consonant's gesture onto vowel areas (kVowelSections samples, glottis to lips).
inline void applyGesture(const Phone& p, float* areas, float lengthCm) {
  const float scale = lengthCm / kRefLength;
  for (int i = 0; i < kVowelSections; ++i) {
    const float fromLips = lengthCm * (1.f - float(i) / float(kVowelSections - 1));
    if (p.place.to > 0.f && fromLips >= p.place.from * scale && fromLips <= p.place.to * scale)
      areas[i] = std::min(areas[i], p.area);
    // a fricative made behind the lips opens the space in front of it at least this far, whatever
    // the vowel: after a rounded vowel the lips stay rounded but don't smother the hiss (/s/ in
    // "lost", "use"; that space is the cavity that shapes it)
    if (p.kind == Kind::Fricative && p.fricCm > 0.f && fromLips < p.place.from * scale)
      areas[i] = std::max(areas[i], kFricativeLipArea);
    if (fromLips < 1.0f * scale) areas[i] *= p.lips;
    areas[i] = std::max(areas[i], kClosed);
  }
}

}  // namespace vox::ph
