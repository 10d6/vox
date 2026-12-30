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
and noise spectra, 48 mel bands, each fitted as

- a smooth function of pitch (Gaussian bases 3 semitones apart), stored every 2 semitones,
- a slope with loudness over the singer's usual level at that pitch,
- a part tied to the vibrato's swing and its rate, shared by the vowels. It explains little (offline, at most a
  quarter of the movement at vibrato rate on an unseen take), so swings over a semitone don't add to it.

| Control | In a singer's tone |
|---|---|
| Vowel chart | blends the five measured vowels (spectra, so half way is a mix more than a vowel between) |
| Dynamics, effort | her own change of colour with loudness |
| Tract length | stretches the spectrum, against 14.6 cm (women) and 17.5 cm (man) |
| Ring, brightness | an EQ: at 3 kHz, and over 1 kHz |
| Pressed-breathy, breath | the source, as ever; dynamics no longer move Rd |
| Vowel movement | shifts the first three resonances |
| Twang, resonance tuning, nasal | nothing (greyed out) |

The level is the modelled tract's, so dynamics and the balance with consonants are unchanged. Consonants are still
the tract's, or measured speech with lyrics.

## Limits

- Range: C4-F#5 (women), B2-F4 (man). Outside it the nearest measured pitch is used.
- One take of each vowel's behaviour per singer: medium dynamics, -12 to +8 dB.
- CPU: one voice costs about twice a modelled one natively.
