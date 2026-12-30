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

## Tried and taken out: settling

Real singers take about 0.3 s to settle into a vowel after its consonant (4.7 dB from the note's mid-vowel at
0.1 s, 2.2 at 0.3 s); Vox takes 0.1 s (1.8, 0.5). Stretching the way out of the measured speech transitions
closed part of the gap, but the owner couldn't hear it, it cost a third more CPU and it blurred quick words.

## Limits

- **`vowel.move`'s direction is random.** In singing much of the movement leads from one consonant to the next, so
  the singers' figures include real articulation, and copying their size at random overshoots. On the hymn
  line, half keeps the words two recognisers heard without it; full loses some.
- **Colour was left alone.** 1-3 kHz against 300-1000 Hz: Vox -20.8 dB (four vowels), singers -21.0. A large
  neural singer was 6 dB brighter there on the hymn, which real singers don't support.
- Found by comparing Vox with SoulX-Singer; no number here comes from it.
