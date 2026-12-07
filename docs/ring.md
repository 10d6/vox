# Ring and the glottis (after M2)

The singer's formant in Vox: what was wrong after M2b, what fixed most of it, and what's left.
Sources are in 10d6/instrument-research (KB = `docs/voice/voice_physical_modeling_kb.md`); tags
as there: **[V]** measured or checked, **[D]** derived, **[T]** a tuning choice.

## The problem

Building the opera presets in M2c showed that Ring raised 2.5–3.5 kHz *energy* but hardly the
singer's-formant *peak* that VocalSet measures: the singing power ratio (SPR), the strongest
peak in 2–4 kHz minus the strongest in 0–2 kHz. The opera presets sat at −18 to −24 dB on /ɑ/
against VocalSet's classical median of −13.7 [V, KB §9].

## What it was

The singer's formant comes from the epilarynx: a ~2.5–3 cm tube between the vocal folds and the
aryepiglottic folds, narrow inside a wide pharynx, ringing as its own quarter-wave resonator near
3 kHz (KB §3.2 [V: Sundberg; Titze & Jin]). That resonator is closed at the glottis, and in Vox
the glottal end reflected a constant 0.75: as if the folds were half open all the time, which
damped it.

Measured on the tract alone (5 vowels × women and men, peak-based SPR, ring 0 → 1):

| Glottal end | Ring adds | F1/F2 moved |
|---|---|---|
| 0.75 (M2) | +0.7 dB | — |
| 0.90 | +2.5 dB | 0.4 % |
| 0.97 | +5.3 dB | 0.5 % |
| 0.97 + piriform side branch (1.8 cm, 1.5 cm², at 2.5 cm) | +5.5 dB | 5.8 % |

The piriform sinuses (option (a)'s other half) add almost nothing to ring; they shape the
4–5 kHz trough and shift F1–F4, so adding them would mean refitting the vowel shapes. Left out
for now.

## The fix

- **Glottal reflection follows the folds**, per internal sample: 0.97 while closed, 0.55 at full
  opening, along a smooth opening estimate from the LF source (16x²(1−x)² over the open and
  return phases) [T]. Real folds close for much of each cycle in modal and pressed voice; the
  open phase's lower reflection also widens F1's bandwidth there, as it should (KB §4).
- **Breathy voices don't close fully:** the closed value drops by up to 0.12 as Rd goes from 1.2
  to 2.7 [T]. With no voicing (an aspirate lead-in) the glottis stays open.
- **Ring's source side doubled:** ring now lowers Rd by 0.3 (was 0.15). Epilarynx narrowing
  strengthens source–tract interaction, sharpening closure (KB §3.2, §4 [V: VX18]); this is the
  research's "level 1" stand-in for that interaction [D].
- **Opera presets** sing with a little more support (dynamics −4 to −5, Rd 0.5–0.6, ring 0.7–0.9).
- `levels.h` and `tuning.h` regenerated (the model's level moved up to 2.25 dB); the formant test
  is unchanged or better (men's median error 1.5 → 1.2 %).

## Result

SPR of the synth's output (steady notes in each preset's range, vibrato off):

| Preset | /ɑ/ | /i/ | /u/ | /o/ |
|---|---|---|---|---|
| Opera soprano | −13.3 | −8.2 | −33.1 | −37.3 |
| Opera baritone | −16.2 | −9.8 | −35.5 | −39.3 |
| Opera bass | −19.0 | −20.4 | −40.3 | −40.5 |
| MT belt | −11.2 | −0.4 | −23.6 | −29.3 |
| MT legit | −19.5 | −17.6 | −43.9 | −39.4 |
| Choir soprano | −22.7 | −21.5 | −46.8 | −42.9 |

VocalSet medians: classical (vibrato) −13.7, belt −11.2, straight −19.3, breathy −28 [V]. The
soprano and the belt now land on them; baritone and bass are within 3–5 dB.

## Still open

- **Back rounded vowels** (/u/, /o/) have almost no singer's formant (−33 to −47 dB): the rounded
  lips' small opening takes the 3 kHz region down in this tract. Classical singers keep the
  cluster across vowels, so something is missing: likely the 3-D and loss effects a 1-D tube
  lacks, or stronger source–tract interaction (research KB §4, §8.1 "level 2").
- **High formants above ~5 kHz** ring a little sharply when breath noise excites them (losses
  don't grow with frequency). This was already so before the fix.
- Ring and twang's larynx height (tract length can't change mid-note).
