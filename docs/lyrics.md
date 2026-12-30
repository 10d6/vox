# Lyrics

Vox sings words: type a lyric and each note sings the next syllable. This page covers how the
text becomes syllables, how syllables are timed against notes, and how each phoneme is made. The consonants
themselves are mostly measured speech: [`speech-edges.md`](speech-edges.md).

## Typing a lyric

The **Lyrics** panel has a text box, a **Start** button and a row of syllable chips. The chip
outlined in the accent colour is the one the next note will sing; the shaded chip is the one
sounding now. Clicking a chip makes it the next one.

- **Words** are looked up in the CMU Pronouncing Dictionary (125,000 words, embedded in the
  page; see [Licensing](#licensing)). "'s" endings are added to the dictionary word ("singer's").
- **Unknown words** get a letter-to-sound guess. Their chips have a dashed border; hover for the
  phonemes and type them yourself if the guess is wrong.
- **Syllables** follow the maximal-onset rule: the consonants between two vowels start the
  second syllable as far as English allows ("ha-ppy" sings /hæ/ + /pi/, "ex-tra" /ɛk/ + /strə/;
  /ŋ/ never starts one, so "sing-er"). That puts consonants at the start of notes, where singers
  put them.
- **Hyphens** inside a word ("A-ma-zing") label the chips by hand when the count matches the
  dictionary's syllables; the phonemes still come from the dictionary.
- **Phonemes** in square brackets are sung as typed: `[M AA1 - N IY0]` is two syllables. Without
  `-` they are split by the same rule. Symbols: ARPAbet, as below.
- **`_`** holds the previous syllable's vowel over another note; its final consonants move to the
  last `_` (`home _ _` sings "ho-o-ome" over three notes).
- Punctuation is ignored. The lyric and its syllables are saved with the patch (custom state
  `lyric`), so a preset carries its words; the page re-reads the text only when it is edited.

Typing a lyric switches **Lyrics** on and goes back to the first syllable.

## Notes and syllables

| Setting | Effect |
|---|---|
| Lyrics (`lyric.on`) | Off: the Vowel panel sets the vowel, as before M3. |
| Next syllable on (`lyric.advance`) | **Every note**: each note-on takes the next syllable. **Detached notes**: a note played while another key is held keeps the current syllable, so a slurred run is a melisma; only notes from silence move on. |
| Consonant length (`lyric.consonants`) | Scales every consonant (0.5–3×). Longer is clearer in a big room or a busy mix. |
| Consonant level (`lyric.diction`) | The noisy consonants (s, z, f, t, k, h…) above speech's level, −6 to +12 dB (default 0). Sonorants (m n l r w y) aren't changed. |
| Restart on play (`lyric.restart`) | The host's transport starting goes back to the first syllable. |

Notes struck within 40 ms of each other (a chord) share one syllable. After the last syllable the
lyric starts again from the first.

A syllable is sung in three parts:

1. **Onset** at note-on: the way from its consonants into the vowel. In live play there is no look-ahead, so
   the onset starts at the key; putting the vowel on the beat needs the notes in advance (planned for
   sequenced playback).
2. **Nucleus** while the key is held. A diphthong holds its first element and glides to the
   second only when the key is released, as singers do (research `phonemes.md` §2).
3. **Coda** after release (or when the next syllable takes over): the final consonants sound, then
   the voice fades (60 dB over `env1.release`). This is why the synth applies its own envelope
   (`ampEnv` off).

**Pace.** The time since the last syllable sets how long consonants may take before the vowel: 27 % of it for
the last word's end (45–200 ms), 42 % for the new onset (70 ms or more), never faster than 2.5 times their
measured speed. From key to vowel, median over 12 words, legato in Poly: 125 ms at five notes a second, 148 at three,
222 at 0.45 s a note, about 275 when slow; before, about 370 at any speed, and in quick playing words piled up.
Notes after a rest keep their full onset. **Consonant length** still scales everything first.

**No clicks after a release.** A note that waited for the last word fades in over 10 ms, since its
envelope's attack ran out while it waited; a restruck voice's level falls from where it was (30 ms) instead of
jumping to the new note's envelope. `tools/test_clicks.py` plays at random and looks for jumps.

**Measured transitions.** Where Vox has a measured onset or ending for the syllable, that is played
instead of the consonants below: [`speech-edges.md`](speech-edges.md).

**One singer.** The lyric is one line, whatever the voice mode:

- In voice mode Legato, an overlapping note sings the end of the previous syllable
  (a diphthong's glide, then its coda) and then the new onset, while
  the vowel moves with the legato pitch glide. If the key was lifted just before the next one was
  pressed, whatever is left of the word's end is still sung first, as Poly does with a second voice.
- In Poly, an overlapping note with a new syllable takes the line over: the voice that was singing
  ends its syllable at once (its coda, as if released) and the new voice starts under its last
  50 ms, so the end of "lost" isn't buried under "but". With Detached notes, an overlapping
  note continues the same vowel on the new voice and the old one fades in 40 ms without its coda,
  which comes at the end of the melisma. Chord notes (within 40 ms) still share a syllable and
  sound together.

## How phonemes are made

All in [`src/dsp/phonemes.h`](../src/dsp/phonemes.h). Each phoneme is a target for the tract. **The vowels are always
sung this way. The consonants below are the fallback**, for clusters with no measured transition: ordinary
English rarely reaches them.

- **Vowels** are points on the vowel map (the same map as the Vowel panel). AH0, the schwa, opens to the
  "uh" of "but" when held, as singers do; in the middle of the map it had /er/'s low third formant (2.1 kHz
  against 2.9) and "the" sounded like "err". /ae/ and /aa/ sit where the transitions' speaker has them
  (`tools/measure_vowels.py`): the map's own points are Michigan speakers', with /ae/ raised towards "bet"
  and /aa/ fronted. /ey/ is held more open than the map's (580/2430 Hz as sung, not 466/2637), where a long
  "grace" was heard as "grease".
- **Diphthongs** AW AY EY OW OY: two vowel-map points.
- **Nasals** M N NG: an oral closure at the lips, alveolar ridge or velum (scaled with the tract
  length), velum open 1.2 cm².
- **L**: a 0.2 cm² narrowing at the alveolar ridge. **R**: a glide to /ɝ/ with lips at 0.85 (F1
  and F2 as LibriSpeech's; F3 falls to 0.66 of the vowels', research §8a: 0.70). **W**: /u/ with lips at 0.45. **Y**: /i/ with a
  0.3 cm² palatal narrowing.
- **HH**: breath noise through the next vowel's shape, voicing off.
- **Fricatives** F V TH DH S Z SH ZH (M3b): frication noise entering the tube in front of a
  narrowing, shaped to LibriSpeech's spectra; voiced ones add weak, low voicing. See
  [`fricatives.md`](fricatives.md).
- **Stops and affricates' closures** are stand-ins (the measured transitions replaced the plan to model them): a closure at the right place, voiced ones
  with a murmur, voiceless ones followed by a short aspiration (breath noise from the glottis).
  An affricate's release is its real fricative.

Each consonant's level relative to the vowels (and each fricative's spectrum) is calibrated to LibriSpeech (research
`data/voice_measurements/librispeech_*`, CC BY 4.0): `tools/calibrate_phonemes.cpp` measures the
tract for each phoneme and writes the gains to `src/dsp/phoneme_levels.h`
(`vox_phonemes --write src/dsp/phoneme_levels.h`; CI runs `--check`). Voiced closures sit 20 dB
under the vowel; voiceless stops use /h/'s level. Re-run it after changing the tract or
`phonemes.h`.

Measured against LibriSpeech's consonant formants: /j/ F2 2300 Hz (speech 2764), /r/ F3 1660 Hz
(1880), nasal murmur F1 280–372 Hz. Sung consonants are a little more vowel-like than spoken
ones, which is in the right direction.

## ARPAbet

| Vowels | | Consonants | |
|---|---|---|---|
| AA f**a**ther | AY b**i**te | B D G P T K | stops |
| AE c**a**t | EY b**ai**t | F V TH DH S Z SH ZH HH | fricatives, /h/ |
| AH c**u**t (AH0: schwa) | OW b**oa**t | CH JH | affricates |
| AO c**au**ght | OY b**oy** | M N NG | nasals |
| EH b**e**t | AW b**ou**t | L R W Y | liquids and glides |
| ER b**ir**d | IH b**i**t | | |
| IY b**ea**t | UH b**oo**k, UW b**oo**t | | |

Stress digits (0, 1, 2) are accepted and kept, but only AH0 changes the sound.

## Licensing

The dictionary is the CMU Pronouncing Dictionary (cmusphinx/cmudict), 2-clause BSD, Carnegie
Mellon University. `tools/make_dictionary.py` re-encodes its first pronunciations into
`ui/custom.js`, with the licence text above the data; it ships inside the page and the plugins,
and `NOTICE.md` carries the notice too. See [`LICENSING.md`](../LICENSING.md).

To update it: clone cmudict, run `python3 -I tools/make_dictionary.py <checkout> ui/custom.js`,
then `node tools/test_lyrics.mjs`.
