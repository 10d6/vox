# Dynamics, level and the source couplings (M2a)

How Vox decides how loud a note is, and what else changes with loudness. Sources are in
10d6/instrument-research; tags as there: **[V]** measured or checked, **[D]** derived,
**[T]** a tuning choice to revisit by ear.

## Level

The raw model's level depends on pitch, Rd, the vowel and the tract length: 25 dB from the
lowest to the loudest settings, so a baritone at C3 sat about 6 dB under a soprano at G4 in M1.
Vox now sets each voice's gain so its level follows the dynamics control instead.

1. **Calibration** (`tools/calibrate_levels.cpp`, `vox_levels`). Renders the raw model over
   31 pitches (55–1760 Hz) × 9 Rd × 12 vowels × 3 tract groups and fits
   `level = M(f0, group, vowel) + B(Rd)`. M is smoothed along pitch (Gaussian, σ = 1/6 octave)
   so it follows the trends, not the ripple of single harmonics landing on formants. The fit is
   `src/dsp/levels.h`; CI checks it against a fresh measurement (`vox_levels --check`, 0.5 dB),
   so a model change that moves the level fails until the table is regenerated.
2. **Target**, RMS in dBFS:
   `−22 + dynamics + pitchLevel × octaves from the range centre`, the octaves clamped to ±1.5
   and the whole capped at −12.
   - *Range centre* by tract length [T]: child (13.6 cm) C5, woman (14.6) A4, man (17.1) G3,
     bass (18.5) D3, log-interpolated between. A singer's tone keeps its own (14.6 cm or 17.5 cm) whatever the
     tract length is set to: there the length is a colour, and it moved the level by up to 20 dB.
   - *Level per octave*, default 6 dB [T]. Measured: 8.8 dB/octave for men, 15.9 for women
     across VocalSet's messe di voce [V], 8–9 dB per octave in the literature [V]. 6 keeps chords
     playable; raise it for realism.
3. **Gain** = target − the calibrated raw level, ramped across each control block. Half of each
   vowel's own level difference is left in (open vowels louder than close ones) [T].

**Result** (steady notes, no vibrato or noise, level-per-octave 0): over each voice size's range,
the mean level per vowel is within about ±2 dB of the target at pp, mf and ff. Single notes
deviate further, up to +9 dB, where a harmonic sits on a formant (a woman's /i/ near A4). That is
the resonance a real voice has too; M2b's resonance tuning works with it.

## Couplings to dynamics

`dyn` = the dynamics control (−24…0 dB below full voice), less `Velocity → dynamics` × (1 −
velocity). With `below = −dyn`:

| What | Rule | Source |
|---|---|---|
| Glottal pulse | Rd = `src.rd` + 0.05 × below | [D] research control §2.2: matches VocalSet's −0.50 dB/dB of H1–H2 and the alpha ratio through the LF model's Rd table |
| Breath noise | × (1 + 0.03 × below) | [T] |
| Vibrato extent | × max(0.3, 1 − 0.0144 × below) | [V] VocalSet: 104 ct p-p at the peak, 77 at the quietest bin (18 dB) |
| Pitch | + k × (dyn + 4) cents, k = 0.3 + 2 × (1 − support) | [V] VocalSet: about +1 ct/dB on a crescendo; quiet start −13 ct. Support 0.8 gives 0.7 ct/dB; 0 gives an untrained 2.3 ct/dB [T] |
| Range of the control | 24 dB | [V] one messa di voce spans 18 dB (IQR 17–20); 24 leaves room for pp below it [T] |

Not yet: the singer's-formant band growing faster than the overall level (SPR +0.99 dB/dB [V])
goes to M2b's brightness and ring controls; the messa's faster decrescendo is the player's
gesture on the mod wheel, not modelled.

## Register

Modelled only: a singer's tone has her own register at each pitch ([`singer-tones.md`](singer-tones.md)).

`voice.register`: Auto, Chest (M1), Head (M2). Head adds 0.3 to Rd and 50 % to the breath noise
(research KB §10 [D/T]); the level is compensated like any Rd change, so head voice is softer in
timbre, not in level.

Auto picks per note by pitch against a break that depends on tract length [T]: child C5, woman
F4, man G4, bass F♯4. Within a legato line the register holds until the pitch is 1.5 semitones
past the break, then crossfades over 40 ms. The break's small pitch jump is not modelled.

## Vibrato

- **Onset:** depth rises from 0 with a smoothstep over `vib.onset` at each new note (not legato
  notes). VocalSet's first 0.3 s average 0.65 of the note's extent [V]; the default 0.2 s gives
  about that.
- **Irregularity:** rate wanders up to ±8 % and depth ±25 % (at 1), as two ~1.5 Hz random walks.
  VocalSet's regularity index is 0.4–0.8 by voice type [V]; default 0.3 [T].
- Defaults moved toward VocalSet: 5.3 Hz (medians 4.8–5.3 by voice type [V]), 40 ct peak.

## Keyboard

- Velocity → dynamics (default 10 dB of range), so a harder strike is louder *and* brighter.
  The kit's envelope velocity is off.
- Mod wheel (CC 1) → dynamics: hold a note and draw a messa di voce.
- Aftertouch → vibrato depth (Init's mod route, +60 ct at full pressure).
- CC 74 → Pressed–relaxed.

## Credits

The measured couplings above come from the instrument-research repository's analysis of
**VocalSet** (Wilkins, Seetharaman, Wahl & Pardo, ISMIR 2018; CC BY 4.0). See
[`../NOTICE.md`](../NOTICE.md).
