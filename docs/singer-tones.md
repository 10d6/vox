# Singer tones

`voice.singer` swaps the held vowel's spectrum from the modelled tract's to a real singer's. No recording is
played: each tone is a rule learned from one VocalSet singer (Wilkins et al. 2018, CC BY 4.0), driven by Vox's own
source, pitch, vibrato, legato and dynamics.

## Why

The owner's listening, 29 December 2026, on real "ah" arpeggios turned into Vox one step at a time:

- Vox's loudness in place of the singer's: still fairly real.
- The singer's tone replayed over Vox's pitch: a wah-wah. Her tone pulses with her own vibrato.
- The singer's average tone in each note: better than Vox's tone with everything else hers.
- A tone made from pitch and loudness instead of replayed: better than Vox on a melody she never sang.

Modelled vowels put 15-25 dB more than these singers at 6-10 kHz, and lack their clusters near 1 kHz and at 3-4.5 kHz.

## The rule

`tools/make_singer_tones.py`: 11-12 slow scales and arpeggios per vowel (a e i o u), about 7 to 11 minutes per singer. Voiced
and noise spectra at 48 mel-spaced frequencies, each fitted as

- a smooth function of pitch (Gaussian bases 3 semitones apart), stored every 2 semitones,
- a slope with loudness over the singer's usual level at that pitch,
- a part tied to the vibrato's swing and its rate, shared by the vowels. It explains little (offline, at most a
  quarter of the movement at vibrato rate on an unseen take), so swings over a semitone don't add to it.

| Control | In a singer's tone |
|---|---|
| Vowel chart | blends the five measured vowels (spectra, so half way is a mix more than a vowel between) |
| Dynamics, effort | her own change of colour with loudness |
| Tract length | stretches the spectrum, against 14.6 cm (women) and 17.5 cm (men) |
| Ring, brightness | an EQ: at 3 kHz, and over 1 kHz |
| Pressed–relaxed, breath | the source, as ever; dynamics no longer move Rd |
| Vowel movement | shifts the first three resonances (more than in proportion: 0.2 is as it was, 1 about twice) |
| Vowel glide | how fast the tone follows the vowel chart |
| Onset | below 0, her breath leads the voice by up to 90 ms; above 0 less bloom, and past 0.3 a sharper, brighter attack |
| Register, twang, resonance tuning, nasal | nothing, the level included (greyed out) |

`tools/test_settings.py` renders every setting at both ends on two singers: each must do something, or be greyed out
and do nothing. It exists because the owner couldn't hear the articulation settings, and was right: a breathy onset
was 90 ms of silence, a hard one was slowed by the soft start, Register and Vowel glide did nothing, tract length
moved the level by 20 dB, and greyed-out settings moved it by up to 3.

The level is set as the modelled tract's is, so dynamics and the balance with consonants are unchanged. Consonants are still
the tract's, or measured speech with lyrics.

The voiced spectrum has Vox's source divided out **by harmonic number**: the source's shape goes with the note.
(Divided out by frequency, low notes had their first two harmonics 5-7 dB too strong: the first Male 1 was boomy.)

## How a note starts

Medians of 92 starts of held notes, scales and arpeggios in VocalSet (`tools/measure_starts.py`, a cleaned-up version, finds 97 and agrees within about 1.5 dB), against the note once settled:

| ms after the start | 0 | 20 | 40 | 60 | 100 | 150 | 225 |
|---|---|---|---|---|---|---|---|
| Level (dB) | -16.5 | -8.2 | -7.4 | -6.2 | -4.8 | -4.1 | -1.4 |
| 2-5 kHz against the lows (dB) | -5.8 | -5.6 | -5.9 | -5.1 | -4.3 | -2.8 | -1.1 |

Vox's modelled start reaches 90 % in 18 ms, and on the singers it sounded like a click. Their notes now start soft and
dull and bloom (8 dB and 6 dB, 0.12 s). A harder onset (velocity, Onset) blooms less. The breath rises with the
voice, and a note struck in the last one's fade starts from that level instead of snapping back.

## Consonants to start with

`vowel.start` (lyrics off) used the modelled tract's gestures, cross-faded into the vowel: a hard seam where they met.
It now plays the measured speech transitions the lyrics use ([speech-edges.md](speech-edges.md)), for whichever of
ah, eh, ee, oh, oo is nearest the vowel set, for Modelled as well.

- **Trimmed:** it begins 80 ms before the vowel opens (m n l w y) or 55 ms (d b). Whole units take 120-230 ms and start
  with the end of the word before. It fades in over 25 ms.
- **In the singer's voice:** the broad difference between her vowel and the speaker's (over about 8 bands each way,
  15 dB at most) is added to the whole unit. This also applies to lyrics sung with a singer's tone.
- **Under the vowel:** at most 5 dB below it by the engine's estimate, about 7 measured. High hums came out as loud as the vowel.

The speaker is one woman, speaking; singing consonants may differ.

**W and Y** with a singer's tone don't use the speech. They are quick vowels, so they are her own oo and ee, 7 dB down,
gliding into the vowel in 0.11 s after 0.03 s. Both vowels are stretched so that their first three resonances travel
together (`tone::glide`; the resonances were read off the tones). Fading between them alone jumped. The measured Y had a
patch of the speaker's breath and a 3-6 dB bulge as the vowel opened; m, n and l now have no more breath than the
vowel, and no start opens louder than it holds.

## A note struck in the last one's fade

Two clicks, both louder with harder strikes: the filters still held the old note's last 8 ms, which came up with the new
level (11-16 dB in 4 ms; the level is now applied after them), and the first 12 ms kept the old vowel's shape
before the new consonant (below 35 % of the held level the new shape is now taken at once; a slur still runs on).

## A blank first frame

A start from silence took the right shape for 5 ms, then ran on for 15 ms from a "last segment" that was blank, 20 dB
too loud. The soft start mostly hid it; a hard onset showed a spike five times the note. Every start had it, and at the
default settings was 4 to 6 dB too strong in its first 25 ms. Modelled lyrics had the same fault in another place: the first
slur onto a consonant ran on from a tract shape nobody had measured yet (10 dB over the note). Both are in `test_clicks.py` and
`test_settings.py` now.

## Remaking the data

`tools/make_singer_tones.py VocalSet/FULL lf200.txt > src/dsp/singer_tones_data.h`. VocalSet is 2 GB
(https://zenodo.org/records/1442513); `lf200.txt` comes from `tools/lf_spectrum.cpp`. Needed when the glottal source's spectrum
changes, or for another singer (add a row to `SINGERS`, a choice to `voice.singer`, and a preset).

## Limits

- Range: C4-F#5 (women), B2-F4 (men). Outside it the nearest measured pitch is used.
- One take of each vowel's behaviour per singer: medium dynamics, -12 to +8 dB.
- CPU: one voice costs about twice a modelled one natively.
