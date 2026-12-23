# Speech transitions: how consonants are sung

The held vowel is Vox's tract. The way into it (onset) and out of it (a diphthong's glide, the coda) is
played from **measured speech**, because that's where words are recognised
([intelligibility.md](intelligibility.md)). Step 1 of that page's proposal, 22 December 2026.

## How it works

- **A unit** (`src/dsp/speech_units_data.h`) is one onset + vowel ("/m/ into /iy/") or vowel + ending
  ("/ao/ into /st/"): 5 ms frames, each a voiced and a noise spectrum in 48 mel bands. The voiced one has
  Vox's glottal source divided out.
- **Playing one** (`src/dsp/speech_edges.h`): Vox's own source (pitch, vibrato, Rd, jitter) goes through the
  voiced spectrum and white noise through the other, as minimum-phase filters redesigned every 5 ms.
- **The join:** when the tract's shape changes, its own response is measured with an impulse. A unit is
  set to that level and its spectrum morphs into that response over 50 ms, then the sound crosses to the
  real tract in 40 ms. On ten steady syllables the level stayed within +1/−3 dB of the held note.
- **Voice size:** the speaker's spectrum is stretched by tract length (14.6 cm assumed for her).
- **No unit for a transition:** the older gestures sing it (docs/lyrics.md).
- `lyric.consonants` scales the units' length; `lyric.diction` lifts their noise (0 dB, speech's balance,
  is now the default; it was +6 dB for the gestures).

## Result

The rhyme test, Vox playing live. The proof's 60 words (every fifth set) were fixed beforehand;
its pass mark was 65 % (wav2vec2). No test word was a source where another word had the transition.

| | wav2vec2 | Whisper |
|---|---|---|
| Vox before, 300 words | 41 % | 38 % |
| **Now, the proof's 60 words** | **68 %** | **87 %** |
| **Now, 300 words** | **72 %** | **82 %** |

Earlier builds of the same engine, with longer filters (wav2vec2, 300 words): 73 % on A3, 74 % for a 17.1 cm
tract on A2, 70 % on A4, 77 % on 0.25 s notes, 70 % breathy. They gave 72–73 % on the 60 words, so
a few points either way is noise.

## Limits

- **Coverage:** 193 transitions, enough for the rhyme test and the hymn preset. Other lyrics mix units
  and gestures until step 2.
- **Weak syllables** ("a-", "-zing" in "Amazing") are still unclear: Whisper hears the hymn line "I once
  was lost but now am found" exactly but not "Amazing". Unstressed vowels use stressed units.
- **Timing:** onsets last 110–230 ms and endings up to about 400 ms after the key, so fast playing lags.
- **Final stops:** synthkit frees a voice after 50 ms of silence; long closures in quiet units are at risk.
- **Cost:** the lyric hymn renders at 11× real time natively (17× before) and 9× in the browser. The
  data is 766 KB, about 3 MB as source.

## Making the units

`tools/intelligibility/align.py` picks sentences that hold the needed transitions and aligns their phones
(charsiu/en_w2v2_fc_10ms); `tools/lf_spectrum.cpp` gives the source's spectrum;
`tools/make_speech_units.py` measures each candidate (WORLD), drops creaky or badly aligned ones and
keeps the one closest to all the others.

## Source and licence

Hi-Fi Multi-Speaker English TTS Dataset (Bakhturina, Lavrukhin, Ginsburg, Zhang, 2021), speaker 8051,
CC BY 4.0, from LibriVox recordings; read from the Hugging Face mirror MikhailT/hifi-tts. Credited in
NOTICE.md; the credit must stay with anything built from Vox.
