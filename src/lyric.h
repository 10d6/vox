// lyric.h — the lyric a patch sings (docs/lyrics.md).
//
// Stored as custom state "lyric": the text as typed, and its syllables as ARPAbet strings
// ("M AA1 N"), which the page's lyrics editor makes from the text (CMUdict and a syllabifier).
// The engine only reads the syllables: each is split here, off the audio thread, into onset
// consonants, a nucleus vowel and coda consonants.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "dsp/phonemes.h"
#include "dsp/speech_units.h"

namespace vox {

struct Syllable {
  static constexpr int kMax = 4;  // consonants on each side (English onsets have up to 3, codas 4)
  uint8_t onset[kMax] = {}, coda[kMax] = {};
  uint8_t nOnset = 0, nCoda = 0;
  int16_t onsetUnit = -1, codaUnit = -1;  // measured transitions (speech_units.h), or -1: the gestures
  uint8_t nucleus = ph::kNoPhone;  // a vowel or diphthong; kNoPhone for a consonant-only "syllable"
};

struct Lyric {
  std::string text;                  // as typed, for the page
  std::vector<std::string> spelled;  // each syllable's ARPAbet, as saved
  std::vector<std::string> labels;   // each syllable's letters, for the page
  std::vector<Syllable> syllables;
};

// "M AA1 N" -> onset {M}, nucleus AA, coda {N}. Unknown symbols are skipped; a syllable with no
// vowel keeps its consonants as onset (a hummed /m/).
inline Syllable parseSyllable(const std::string& s) {
  Syllable out;
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '-' || s[i] == '\t')) ++i;
    size_t j = i;
    while (j < s.size() && s[j] != ' ' && s[j] != '-' && s[j] != '\t') ++j;
    if (j > i) {
      const uint8_t id = ph::lookup(s.data() + i, j - i);
      if (id != ph::kNoPhone) {
        if (ph::isVowel(id) && out.nucleus == ph::kNoPhone) out.nucleus = id;
        else if (out.nucleus == ph::kNoPhone) { if (out.nOnset < Syllable::kMax) out.onset[out.nOnset++] = id; }
        else if (!ph::isVowel(id) && out.nCoda < Syllable::kMax) out.coda[out.nCoda++] = id;
      }
    }
    i = j;
  }
  out.onsetUnit = int16_t(units::find(true, out.nucleus, out.onset, out.nOnset));
  out.codaUnit = int16_t(units::find(false, out.nucleus, out.coda, out.nCoda));
  return out;
}

}  // namespace vox
