# Speech transitions: how consonants are sung

The held vowel is Vox's tract. The way into it (onset) and out of it (a diphthong's glide, the coda) is
played from **measured speech**, because that's where words are recognised
([intelligibility.md](intelligibility.md)). Steps 1 and 2 of that page's proposal, 22 December 2026.

## How it works

- **A unit** (`src/dsp/speech_units_data.h`) is one onset + vowel ("/m/ into /iy/") or vowel + ending
  ("/ao/ into /st/"): 5 ms frames, each a voiced and a noise spectrum in 48 mel bands. The voiced one has
  Vox's glottal source divided out.
- **Playing one** (`src/dsp/speech_edges.h`): Vox's own source (pitch, vibrato, Rd, jitter) goes through the
  voiced spectrum and white noise through the other, as minimum-phase filters redesigned every 5 ms.
- **The join:** when the tract's shape changes, its own response is measured with an impulse. A unit is set
  to that level at the pitch being sung, its spectrum morphs into that response over 50 ms, then the sound
  crosses to the real tract in 40 ms. The level guard holds still meanwhile.
- **Bursts** are one frame long, so no noise frame is skipped or averaged with its neighbours.
- **Word endings are projected.** Speech swallows final stops and fades towards a word's end. The picker
  prefers released endings and sets each final consonant's peak to a target under the held vowel
  (t and k −9 dB, s −7 dB, m and n at least −4 dB [T]; 3 dB up from the first projected version).
- **Final b, d, g, z, v stay voiced.** Before a pause her voice dies in them, so "found" ended with 80 ms of
  hiss, like "fount". Their closure and soft release now come from her onsets ("foun-d(uh)").
- **Held vowels** /aa/, /ae/ and the schwa: see [lyrics.md](lyrics.md).
- **Voice size:** the speaker's spectrum is stretched by tract length (15.5 cm taken for her; her formants say 15.5–16.5, and 14.6 to 16.4 score alike).
- **No unit for this vowel:** the same consonants from the nearest vowel. For a cluster that was never
  measured, the older gestures (docs/lyrics.md).
- `lyric.consonants` scales the units' length; `lyric.diction` lifts their noise (0 dB, speech's balance,
  is now the default; it was +6 dB for the gestures).

## Result

Ten made-up everyday lines, sung legato in Poly and transcribed freely, words right:

| | Whisper small | Whisper base |
|---|---|---|
| First version (193 units; endings covered 40 % of one-syllable words) | 39 % | 27 % |
| Projected endings (682 units) | 84 % | 71 % |
| **Now: vowels, voiced endings (696 units)** | **96 %** | **95 %** |

Rhyme test, 300 words on A3 (chance 17 %):

| | wav2vec2 | Whisper base |
|---|---|---|
| Gestures only | 41 % | 38 % |
| First version | 72 % | 82 % |
| Projected endings | 70 % | 80 % |
| Now | 71 % | not run |

Endings alone score 59 % (first version 62 %) by wav2vec2: no better on isolated rhyme words, where
b/d/g, m/n and v/f are still confused. The gain is in ordinary words.

## Limits

- **Confusable endings:** b, d and g, m and n, v and f.
- **Timing:** the vowel comes 125–275 ms after the key, by pace ([lyrics.md](lyrics.md)); only look-ahead in a DAW
  could put it on the beat.
- **Cost:** 2.2 MB of data; the page is 7.8 MB.
- synthkit frees a voice after 50 ms of silence. None of the 111 stop endings tested is cut short.

## Making the units

`tools/intelligibility/align.py` picks sentences holding the 700 commonest transitions (about 98 % of running speech) and aligns their phones
(charsiu/en_w2v2_fc_10ms); `tools/lf_spectrum.cpp` gives the source's spectrum;
`tools/make_speech_units.py` measures each candidate (WORLD), drops creaky or badly aligned ones,
keeps the one closest to all the others and projects its ending.

## Source and licence

Hi-Fi Multi-Speaker English TTS Dataset (Bakhturina, Lavrukhin, Ginsburg, Zhang, 2021), speaker 8051,
CC BY 4.0, from LibriVox recordings; read from the Hugging Face mirror MikhailT/hifi-tts. Credited in
NOTICE.md; the credit must stay with anything built from Vox.
