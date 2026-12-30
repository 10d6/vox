# Fricatives (M3b)

> **Now the fallback.** Since 22 December 2026 most consonants are measured speech
> ([`speech-edges.md`](speech-edges.md)); this model sings only clusters that have no measurement.
> `vox_phonemes --check` still guards it.

/f v θ ð s z ʃ ʒ/ are turbulence noise made at a narrowing of the tract and shaped mostly by the
cavity in front of it (research `docs/voice/phonemes.md` §4). In M3a they were stand-ins (breath
noise from the glottis); since M3b they are made as follows.

## The model

- **Gesture**: each fricative narrows the tract at its place (`src/dsp/phonemes.h`): /f v/ at the
  lips and teeth, /θ ð/ dental, /s z/ in a groove just behind the teeth (`kSibilant`, 1.0–1.8 cm
  from the lips), /ʃ ʒ/ postalveolar with the lips slightly rounded. Places scale with the tract
  length.
- **Source**: white noise through a first-order high-pass at 2 kHz (the turbulence source is weak
  at low frequencies, its spectrum rising about 6 dB per octave to a broad maximum; Stevens 1998,
  ch. 8) and a seven-band EQ (a low shelf at 400 Hz, peaks at 0.8, 1.6, 2.5,
  3.5 and 5 kHz, and a high shelf at 7 kHz). It enters the waveguide as a pressure source at a
  junction just in front of the constriction (`fricCm`: at the lips for /f/, at the teeth for the
  others), so the front cavity adds the place's resonance, and the noise follows the tongue and
  lips as they move into and out of the vowel (`Tract::setFricationAt`, `Singer`).
- **Voiced fricatives** /v ð z ʒ/ use their voiceless partner's noise, plus voicing that is weak
  and low (the pulse shape 1.0 Rd breathier, `kVoicedFricativeRd`). Their noise pulses with the
  glottis (60 % dip while it is closed), as turbulence does when the flow is modulated.
- **The space in front** of a fricative made behind the lips is at least 8 cm² (`kFricativeLipArea`,
  then the fricative's own lips factor), whatever the vowel: in this model sound leaves through the
  lip opening, and a rounded vowel's small one smothered the hiss (/s/ after /u/ was 23 dB weaker
  than after /ɑ/, now ~3 dB; after /ɔ/ 7 dB, now ~5). The vowel's ring/twang/brightness/tuning
  shaping isn't applied under a fricative either.
- **Level**: on top of the calibrated level, `lyric.diction` (Consonant level, default 0 dB; +6 dB until the measured transitions) lifts
  the noisy consonants above speech's balance: a final /s/ right after a held vowel is masked at
  speech level ("lost", "was" were inaudible in review).
- **Onsets**: a syllable that starts a word (a note from silence, or a detached note on a voice
  still fading) starts in its first consonant's state, with the tongue already in place (5 ms):
  otherwise a word-initial /s/ began with a few ms of voiced vowel and noise ringing the open tube's
  low resonances, which smeared it into "uh-hs" (M3b review: "sound", "saved", "see" were hard to
  hear). Its consonants also keep their full length there (only legato shortens them).
- The frication is smoothed as it sounds, noise times the phoneme's gain, and the phoneme gain is
  applied apart from the voice's level smoothing: /z/ is a lot of noise under a large cut, and
  smoothing the two separately let a spike through.
- The frication noise has its own random generator and stops exactly when it fades out, so playing
  a fricative doesn't shift the rest of the voice's randomness (and the browser stays sample-exact
  with the native engine).

## Calibration (`vox_phonemes`)

`tools/calibrate_phonemes.cpp` fits everything to LibriSpeech's measurements (research §8a,
`librispeech_consonant_bands.csv`, CC BY 4.0, copied into `tools/librispeech_templates.h`) and
writes `src/dsp/phoneme_levels.h`; CI runs `--check`.

1. **Spectra** of /f θ s ʃ/. The tract's response to flat noise is measured once per fricative
   (Welch spectrum, women's and men's tracts, the gesture on /ɑ/, /i/ and /u/). Since the EQ acts
   before the tract, every EQ setting's spectrum follows from that exactly; the seven gains are
   fitted (coordinate descent, a small penalty on large gains) to the third-octave templates,
   men's on the men's tract and women's on the women's at once. Bands 20 dB or more below the
   peak are ceilings: as much the recordings' floor as the fricative, so the model may be quieter
   there but not louder (a rumble under /s/ makes it sound like /h/). The templates stop at
   6.35 kHz (16 kHz audio); two bands at 8 and 10 kHz continue their slope (no rise), weighted
   0.3 [T].
2. **Voiced** /v ð z ʒ/: the noise's level against the voicing, fitted to their own templates
   (voicing low, frication high), with the voicing bands (to 500 Hz) raised 10 dB [T]: read speech
   half-devoices them (LibriSpeech's voiced fraction /z/ 0.38, /ʒ/ 0.62, /ð/ 0.67, /v/ 0.91), and
   singers keep them voiced. The voicing is averaged over five pitches across an octave, so
   harmonics fill the bands as they do in many speakers' speech.
3. **Levels** relative to the vowels, for every consonant, as in M3a.

Result (template error: RMS over the measured bands, after the best level offset):

| | EQ gains (dB, 0.4–7 kHz) | error women / men | peak Hz, model women / men | LibriSpeech |
|---|---|---|---|---|
| /f/ | +3.8 −2.7 −0.8 +2.9 −0.3 +5.1 +1.1 | 1.6 / 1.6 dB | broadband | broadband |
| /θ/ | +21.9 +0.7 +0.3 −1.8 −5.9 −15.7 −7.9 | 2.4 / 2.4 dB | broadband | broadband |
| /s/ | −1.2 −1.1 −4.1 +0.7 −3.6 −3.1 +2.5 | 2.4 / 1.0 dB | 4852 / 4441 | 6266 / 4578 |
| /ʃ/ | +0.0 −0.2 +8.8 −3.2 +3.1 +7.6 −5.8 | 2.8 / 2.0 dB | 2730 / 2648 | 3703 / 2609 |
| /v/ | /f/'s, noise +5.0 dB | 5.9 / 5.4 dB | centroid 1304 / 1512 | 1496 / 1536 |
| /ð/ | /θ/'s, noise +4.2 dB | 4.0 / 3.4 dB | centroid 2198 / 1626 | 1716 / 1525 |
| /z/ | /s/'s, noise +11.5 dB | 4.2 / 2.6 dB | 4852 / 4441 | 6000 / 4438 |
| /ʒ/ | /ʃ/'s, noise +3.2 dB | 4.3 / 4.3 dB | | |

(The voiced errors are against speech's templates; the sung-voicing target moves them away on
purpose.) (`vox_phonemes --check --table` prints the current values, with centroids.)

## Known limits

- **Women's sibilants are low.** One EQ serves every tract length, and the tract alone moves the
  /s/ peak only from 4.4 to 4.9 kHz between men's and women's lengths; LibriSpeech's women peak at
  6.3 kHz. A length-dependent EQ, or a constriction that shortens more than in proportion, would
  fix it if it's audible.
- How much voicing a sung /z/ or /v/ should keep (the 10 dB above speech) is a guess, to be
  judged by ear.
- The noise level doesn't yet depend on airflow (dynamics) or on how narrow the constriction is
  moment to moment; it follows the segment, with an 8 ms ramp.
- Affricates' closures, and stops, are the M3a stand-ins, and will stay so: the measured transitions
  replaced M3c's plosives. The fricative part of /tʃ dʒ/ is real.
