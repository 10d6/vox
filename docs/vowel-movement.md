# Vowel movement

A held vowel in Vox was a fixed tract shape. In real singing it isn't.

| Held notes of 0.7 s or more, consonants excluded | Real singers | Vox, off | Half | Full |
|---|---|---|---|---|
| F1, first to last quarter of the note (cents) | 146 | 4 | 41 | 131 |
| F2 | 179 | 3 | 67 | 138 |
| F3 | 118 | 3 | 58 | 124 |
| Spectrum's course over the note (dB rms, 200-4500 Hz) | 1.98 (middle 80 %: 1.05-3.38) | 0.14 | 1.00 | 2.05 |
| Slower wander around it (dB rms) | 0.64 | 0.12 | 0.40 | 0.78 |

Real singers: vocadito (Bittner et al. 2021, CC BY 4.0), medians over tracks: 13 for the resonances (notes
up to D4, LPC), 17 for the spectrum. Vox: the median of four vowels on two of the same melodies.

`vowel.move` adds a course across each note and a wander (0.35 s) to each of the first three
resonances, by widening the tract along cos((2n - 1) pi x / L), which moves resonance n and hardly the
others. The owner's ear: about 0.2 adds colour and stays natural, more transforms the vowels. 0.2 is the default.

## Settling

Most of the movement in real singing isn't random: it is the way out of the consonant.

| dB from the note's mid-vowel, after its start | 0.05 s | 0.1 s | 0.15 s | 0.2 s | 0.3 s |
|---|---|---|---|---|---|
| Real singers (vocadito) | 5.3 | 4.7 | 4.0 | 3.3 | 2.2 |
| Vox before | 3.0 | 1.8 | 0.8 | 0.6 | 0.5 |
| Vox, settling 200 ms and movement 0.2 | 6.3 | 2.6 | 2.4 | 2.0 | 1.7 |

`vowel.settle` (lyrics only): from the start of an onset unit's vowel, what is left of the measured way to
its last frame decays with this time constant, over the held vowel's spectrum, instead of at speech's pace.

- It shrinks with the time since the last syllable: full from 0.9 s, off at 0.45 s. Without that, quick
  lines lost words (0.55 s per syllable: 83 and 83 of 93 right became 79 and 72).
- As shipped, words right of 93 by two Whisper sizes, before and after: 0.35 s per syllable 81/76 and 78/73;
  0.55 s 81/83 and 82/79; 1 s 88/81 and 89/82.
- The vowel's start needs 900-3000 Hz as well as 200-1500 Hz to have arrived: m, n and l are loud low down,
  and "amazing" lost its m.
- Tried and dropped: a lean of the held vowel towards the syllable's ending. No change in words.
- Not done: singers also leave a vowel early (4.4 dB off 0.1 s before its end). A live note's end isn't known
  in advance; DAW look-ahead could do it.

## Limits

- **`vowel.move`'s direction is random.** In singing much of the movement leads from one consonant to the next, so
  the singers' figures include real articulation, and copying their size at random overshoots. On the hymn
  line, half keeps the words two recognisers heard without it; full loses some.
- **Colour was left alone.** 1-3 kHz against 300-1000 Hz: Vox -20.8 dB (four vowels), singers -21.0. A large
  neural singer was 6 dB brighter there on the hymn, which real singers don't support.
- Found by comparing Vox with SoulX-Singer; no number here comes from it.
