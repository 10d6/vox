# Vox development plan

Vox is a physically modelled singing voice on synthkit. The research behind it
is in [10d6/instrument-research](https://github.com/10d6/instrument-research)
(`docs/voice/`, `data/voice_measurements/`, `tools/voice_proto/`). This page is
the working plan; update it when a milestone lands or a decision changes.

## Decisions (December 2026)

| Topic | Decision |
|---|---|
| Identity | name "Vox", id `vox`, plugin code `Voxs`, vendor `Tend` (permanent) |
| Architecture | the research's v1: LF/Rd glottal source + Kelly–Lochbaum tract with a nasal branch, at 2× oversampling, starting from `tools/voice_proto/voice_dsp.h` |
| Controllers | keyboard: velocity, mod wheel, aftertouch, and the page's on-screen wheels and knobs. No MPE or breath controller for now; a CC 2 breath mapping is cheap to add but not a priority. MPE needs a synthkit change and waits until someone plays MPE |
| UI | synthkit's standard page. A custom page (vowel map, singer figure) is a later decision |
| Order after M2 | words (M3) or choir (M4): decided after M2 |
| Licence | none chosen yet; see [`LICENSING.md`](LICENSING.md) for the most permissive option the inputs allow today |

## Milestones

Each milestone is one or more PRs with a Pages preview and renders; plugin zips
go to the owner at each milestone.

### M1: "It sings" (port of the prototype) — done, PR #2
- Move `voice_dsp.h` into `src/dsp/`; generate the vowel tables from the
  research repo's CC0 area functions (`hillenbrand1995_rigid_areas.csv`) with a
  script in `tools/`, recording the source commit.
- Design the parameter IDs for the long run before any release: intent
  controls on top, the physical layer (Rd, breath, velum, tract length…)
  underneath. IDs never change once released.
- Upgrades over the prototype: a continuous vowel position (morph between
  shapes, not a menu), continuous tract length so voice type is a range,
  smoothing on every control.
- Tests: render scenarios, `--check`, `stress.py`, browser-vs-native, and a
  formant regression test against Hillenbrand's targets (the method of the
  research repo's `voice_proto_check.py`) so DSP changes can't move the vowels.
- Budget: one voice ≥ 200× real time natively, solo + 4 voices ≥ 4× in the
  browser (research plan §2.1).
- Result: vowel map (back/close, an XY pad), continuous tract length (applied
  per note), an Rd shape table; same speed as the prototype; formants within
  1.5–2.6 % median of Hillenbrand's means. Parameters in
  [`docs/parameters.md`](docs/parameters.md).
- Left for later: tract length changing mid-note (needs a fractional-delay end
  section, research KB §11); /u/'s F1 sits 12–14 % low (no wall losses, KB
  §8.3); loudness varies with pitch and vowel until M2's dynamics.

### M2: An expressive solo singer
Three PRs: **M2a** dynamics, source and vibrato (PR #3, [`docs/dynamics.md`](docs/dynamics.md)); **M2b** brightness, ring, twang, resonance tuning (PR #4, [`docs/resonance.md`](docs/resonance.md)); **M2c** legato, onsets, presets (PR #5, [`docs/transitions.md`](docs/transitions.md)).

- Intent controls (research `singer_technique_and_control.md` §2): dynamics,
  vowel, brightness, breathiness, register, twang, vibrato, support; grit as a
  placeholder.
- Measured couplings: breath pressure doubling per octave; messa di voce
  asymmetry (decrescendo ≈ 0.82 of the crescendo time); ≈ +1 ct/dB pitch drift.
- Register M1/M2 by pitch and voice type; ring and twang as tract controls;
  resonance tuning (sopranos R1:f0, belt R1:2f0).
- Vibrato with measured rate, extent, onset delay and irregularity.
- Legato from VocalSet transitions (overshoot, glide time); onsets hard /
  balanced / aspirate.
- Keyboard mapping: velocity → initial dynamics and onset hardness; mod wheel
  → dynamics; aftertouch → vibrato depth.
- First-wave presets: opera soprano, baritone, MT belt, MT legit, pop
  intimate, choir voice, child (unvalidated).

### Ring fix (after M2) — PR #6
- The glottal end now reflects 0.97 while the folds are closed and less while they open (it was
  a constant 0.75), which lets the epilarynx ring; ring's source side doubled; opera presets
  sing with more support. Soprano and belt now meet VocalSet's singing power ratios; baritone
  and bass within 3–5 dB. Details: [`docs/ring.md`](docs/ring.md).
- Still open: back rounded vowels have little singer's formant; piriform side branches (they
  barely help ring and would need the vowel shapes refitted); fuller source–tract interaction.

### Voice quality (after M2) — PR #7
- From the owner's listening notes: breath noise was a hiss above 4 kHz (now breath-band and
  pulsing with the voice), and the pitch flutter was three fixed sines (now slow random wander
  of pitch, loudness and Rd, on `src.variation`). Details: [`docs/voice-quality.md`](docs/voice-quality.md).
- The attack waits for M3's consonants. Still open from the model review: source–tract
  interaction ("level 2"), to try as a separate experiment alongside M3 with before/after
  renders; an A/B page against VocalSet clips when serious tweaking needs the owner's ear.

### Vowels first (owner's decision, 29 December 2026) — PR #14
- **The focus is performance and the sound of the vowels, with a few consonants.** Full speech is on hold: the
  lyrics stay as they are, no more work on them for now.
- `vowel.start`: M, N, L, W, Y, D or B before the vowel, with lyrics off. The vowel controls are greyed out
  while lyrics are on, where they do nothing.
- `voice.effort` ([`docs/effort.md`](docs/effort.md)) and `vowel.move` ([`docs/vowel-movement.md`](docs/vowel-movement.md)),
  sized on real singers (vocadito).
- Tried and dropped: copying singers' pitch and loudness curves (worse to the owner), slow vowel settling (inaudible).

### Singer tones — for the owner to judge
- `voice.singer`: held vowels with a tone learned from real singers (VocalSet), which the owner preferred to the
  modelled tract. [`docs/singer-tones.md`](docs/singer-tones.md).

### M3: Words (chosen next after M2)
Split in three PRs; details in [`docs/lyrics.md`](docs/lyrics.md).
- **M3a — lyrics and the voiced phonemes** (PR #8): the Lyrics panel (CMUdict, 2-clause BSD,
  embedded; letter-to-sound fallback; maximal-onset syllables; `[phonemes]` and `_`), the lyric
  in custom state, syllables per note (chords share one, melismas in "Detached notes" mode,
  restart with the transport), onset/nucleus/coda timing with diphthong glides at release and
  codas after it (the voice applies its own envelope), vowels, diphthongs, /m n ŋ l r w j h/,
  consonant levels calibrated to LibriSpeech (`phoneme_levels.h`). Stops, fricatives and
  affricates are placed and timed but are stand-ins.
- **M3b — fricatives** (PR #9): frication noise entering the tube in front of the constriction,
  its EQ fitted to the LibriSpeech band templates (`vox_phonemes`); voiced fricatives with weak, low
  voicing; /r/'s lips set for LibriSpeech's F1–F2. Details and known limits (women's /s/ peak low,
  /v ð/ noisy): [`docs/fricatives.md`](docs/fricatives.md).
- **Speech transitions (decided 22 December 2026, replaces M3c's plosives):** measured speech around Vox's own
  held vowel ([`docs/intelligibility.md`](docs/intelligibility.md), [`docs/speech-edges.md`](docs/speech-edges.md)). Steps 1 and 2
  (the live engine, the full inventory) are done, and consonants follow the playing pace; next confusable endings, then consonants before the beat.
- **M3c — plosives**: closure pressure and burst; anticipation (consonants before the beat) where
  the notes are known in advance (sequenced playback).
- Alongside: the source–tract interaction experiment, with before/after renders.

### M4: Choir
- Per-singer variation (research `choir.md`): pitch scatter, formant smear,
  independent vibrato, onset scatter, voice quality.
- Several singers per note inside one synth voice; SATB as a Multi.
- A light-choir mode and WASM SIMD for the browser; the "how many full
  singers" listening test sets the cost.

### M5: Styles and more phonemes
- Wave 2 gestures: scoops, falls, runs, blue notes, register flips.
- Wave 3: aperiodic grit, period doubling (kargyraa), sygyt.
- Self-oscillating folds stay an offline research track.

## Throughout
- Kit gaps go to synthkit as PRs (doc or code), then the submodule moves.
- vox becomes the home of the voice DSP; the research prototype's README will
  point here.
- Every imported resource goes in `LICENSING.md`'s ledger in the same PR.
