# Speech transitions: how consonants are sung

The held vowel is Vox's tract. The way into it (onset) and out of it (a diphthong's glide, the coda) is
played from **measured speech**, because that's where words are recognised
([intelligibility.md](intelligibility.md)). Built 22 to 28 December 2026;
what was learned on the way is in [lessons.md](lessons.md).

## How it works

- **A unit** (`src/dsp/speech_units_data.h`) is one onset + vowel ("/m/ into /iy/") or vowel + ending
  ("/ao/ into /st/"): 5 ms frames, each a voiced spectrum in 48 mel bands and a noise spectrum in 24. There are 696. The voiced one has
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
- **Held vowels** /aa/, /ae/, /ey/ and the schwa: see [lyrics.md](lyrics.md).
- **Voice size:** the speaker's spectrum is stretched by tract length (15.5 cm taken for her; her formants say 15.5–16.5, and 14.6 to 16.4 score alike).
- **No unit for this vowel:** the same consonants from the nearest vowel. For a cluster that was never
  measured, the older gestures (docs/lyrics.md).
- **Pace:** units play up to 2.5 times faster in quick playing ([lyrics.md](lyrics.md)).
- `lyric.consonants` scales the units' length; `lyric.diction` lifts their noise (0 dB, speech's balance,
  is now the default; it was +6 dB for the gestures).

## Result

Ten made-up everyday lines, sung legato in Poly and transcribed freely, words right:

| | Whisper small | Whisper base |
|---|---|---|
| First version (193 units; endings covered 40 % of one-syllable words) | 39 % | 27 % |
| Projected endings (682 units) | 84 % | 71 % |
| Vowels, voiced endings (696 units) | 96 % | 95 % |
| /ey/ opened, clicks fixed | 97 % | 92 % |
| **Now, with the shorter delay** | **88 %** | **88 %** |
| **Now, Legato mode** | **96 %** | **92 %** |

These are at 0.55 s a syllable. Faster lyrics gained from the shorter delay: at 0.25 s, Poly went from 14 to 77 %
and Legato mode from 57 to 83 % (Whisper small).

Rhyme test, 300 words on A3 (chance 17 %):

| | wav2vec2 | Whisper base |
|---|---|---|
| Gestures only | 41 % | 38 % |
| First version | 72 % | 82 % |
| Projected endings | 70 % | 80 % |
| Now | 70 % | not run |

Endings alone score 57 % (first version 62 %) by wav2vec2, onsets 83 %: no better on isolated rhyme words, where
b/d/g, m/n and v/f are still confused. The gain is in ordinary words.

## Limits

- **"But" and "like" end weakly**, and b/d/g, m/n and v/f are mixed up at word ends ([lessons.md](lessons.md),
  Known faults).
- **Timing:** the vowel comes 125–275 ms after the key, by pace ([lyrics.md](lyrics.md)); only look-ahead in a DAW
  could put it on the beat.
- **Cost:** 2.2 MB of data; the page is 8.7 MB. The lyric hymn renders at about 9× real time in the browser.
- synthkit frees a voice after 50 ms of silence. None of the 111 stop endings tested is cut short.

## Making the units

```
cd tools/intelligibility
pip install numpy scipy soundfile pyworld pyarrow cmudict torch transformers
./fetch.sh units                                        # 1.9 GB of recordings and the aligner
python3 align.py                                        # 20-60 min: writes aligned.pkl (900 MB)
g++ -O2 -std=c++20 ../lf_spectrum.cpp -o /tmp/lf && /tmp/lf > lf200.txt
python3 ../make_speech_units.py aligned.pkl lf200.txt   # 6 min: src/dsp/speech_units_data.h
python3 ../make_speech_units.py aligned.pkl lf200.txt units_raw.pkl   # seconds: only the last steps again
```

- `align.py` picks sentences holding the 700 commonest transitions (about 98 % of running speech), words outside the
  rhyme test first, and aligns their phones (charsiu/en_w2v2_fc_10ms).
- `make_speech_units.py` measures each candidate (WORLD), drops creaky or badly aligned ones, keeps the one closest
  to all the others that has an audible release, and projects its ending. `TARGET` holds the endings' levels.
- `lf_spectrum.cpp` is Vox's glottal source, divided out of the voiced spectra: re-run all of it if the source changes.
- `tools/measure_vowels.py` (with `vowel_grid.cpp`; needs praat-parselmouth) finds where the speaker's vowels sit on
  the map.

## Source and licence

Hi-Fi Multi-Speaker English TTS Dataset (Bakhturina, Lavrukhin, Ginsburg, Zhang, 2021), speaker 8051,
CC BY 4.0, from LibriVox recordings; read from the Hugging Face mirror MikhailT/hifi-tts. Credited in
NOTICE.md; the credit must stay with anything built from Vox.
