# Fricatives (M3b)

/f v θ ð s z ʃ ʒ/ are turbulence noise made at a narrowing of the tract and shaped mostly by the
cavity in front of it (research `docs/voice/phonemes.md` §4). In M3a they were stand-ins (breath
noise from the glottis); since M3b they are made as follows.

## The model

- **Gesture**: each fricative narrows the tract at its place (`src/dsp/phonemes.h`): /f v/ at the
  lips and teeth, /θ ð/ dental, /s z/ in a groove just behind the teeth (`kSibilant`, 1.0–1.8 cm
  from the lips), /ʃ ʒ/ postalveolar with the lips slightly rounded. Places scale with the tract
  length.
- **Source**: white noise through a seven-band EQ (a low shelf at 400 Hz, peaks at 0.8, 1.6, 2.5,
  3.5 and 5 kHz, and a high shelf at 7 kHz). It enters the waveguide as a pressure source at a
  junction just in front of the constriction (`fricCm`: at the lips for /f/, at the teeth for the
  others), so the front cavity adds the place's resonance, and the noise follows the tongue and
  lips as they move into and out of the vowel (`Tract::setFricationAt`, `Singer`).
- **Voiced fricatives** /v ð z ʒ/ use their voiceless partner's noise, plus voicing that is weak
  and low (the pulse shape 1.0 Rd breathier, `kVoicedFricativeRd`). Their noise pulses with the
  glottis (60 % dip while it is closed), as turbulence does when the flow is modulated.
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
   peak count 0.3 (they are as much the recordings' floor as the fricative). The templates stop at
   6.35 kHz (16 kHz audio); two bands at 8 and 10 kHz continue their slope (no rise), weighted
   0.3 [T].
2. **Voiced** /v ð z ʒ/: the noise's level against the voicing, fitted to their own templates
   (voicing low, frication high). The voicing is averaged over five pitches across an octave, so
   harmonics fill the bands as they do in many speakers' speech.
3. **Levels** relative to the vowels, for every consonant, as in M3a.

Result (template error: RMS over the measured bands, after the best level offset):

| | EQ gains (dB, 0.4–7 kHz) | error women / men | peak Hz, model women / men | LibriSpeech |
|---|---|---|---|---|
| /f/ | −7.5 −3.1 +2.1 +5.4 +2.2 +9.5 +8.4 | 1.4 / 1.5 dB | broadband | broadband |
| /θ/ | +10.9 +2.6 +3.4 +1.0 −3.4 −10.1 −0.1 | 2.3 / 2.3 dB | broadband | broadband |
| /s/ | −3.5 +2.4 +2.9 +3.0 −2.9 +0.2 +9.4 | 4.1 / 3.4 dB | 4852 / 4441 | 6266 / 4578 |
| /ʃ/ | +5.4 +5.2 +10.7 −4.4 +5.1 +10.2 −2.7 | 4.3 / 3.1 dB | 2730 / 2648 | 3703 / 2609 |
| /v/ | /f/'s, noise +8.2 dB | 5.7 / 5.4 dB | | |
| /ð/ | /θ/'s, noise +6.0 dB | 4.4 / 3.6 dB | | |
| /z/ | /s/'s, noise +17.2 dB | 4.3 / 3.3 dB | 4852 / 4441 | 6000 / 4438 |
| /ʒ/ | /ʃ/'s, noise +6.2 dB | 4.2 / 3.7 dB | | |

(`vox_phonemes --check --table` prints the current values, with centroids.)

## Known limits

- **Women's sibilants are low.** One EQ serves every tract length, and the tract alone moves the
  /s/ peak only from 4.4 to 4.9 kHz between men's and women's lengths; LibriSpeech's women peak at
  6.3 kHz. A length-dependent EQ, or a constriction that shortens more than in proportion, would
  fix it if it's audible.
- **Voiced /v ð/ are noisier than speech** (centroids near 3 kHz, LibriSpeech 1.5 kHz): the fit
  trades their low voicing band against the frication band. Sung voiced fricatives are usually
  more voiced than read speech, so if anything this should move further toward voicing; to be
  judged by ear.
- The noise level doesn't yet depend on airflow (dynamics) or on how narrow the constriction is
  moment to moment; it follows the segment, with an 8 ms ramp.
- Affricates' closures, and stops, are still the M3a stand-ins until M3c; the fricative part of
  /tʃ dʒ/ is now real.
