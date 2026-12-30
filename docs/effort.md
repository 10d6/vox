# Variation: the singer's effort

A singer's effort is never quite steady, and loudness, brightness and breath follow it together. Vox's
own wanders (the old `src.variation`, now part of the same control) are small and independent of each other.

Medians over held notes of 0.7 s or more. Harmonics tracked one by one up to 4.5 kHz:

| | Real singers (middle 80 %) | Init, off | Init, 1 |
|---|---|---|---|
| Loudness, slow wander (dB rms) | 1.05 (0.72-2.01) | 0.34 | 0.95 |
| How far the harmonics move together (mean correlation) | 0.47 (0.22-0.68) | 0.18 | 0.45 |
| Each harmonic, slow wander (dB rms) | 3.8 (3.0-5.5) | 0.93 | 1.7 |
| Each harmonic, fast (dB rms) | 2.1 (1.4-2.9) | 1.06 | 1.1 |

(Measured when effort had a control of its own. Off and 1 are with `vowel.move` at 0 and 0.2, its default.) Real singers: vocadito (Bittner et al. 2021,
CC BY 4.0).

`voice.variation` (it was `voice.effort`) moves the dynamics by two random wanders (1 dB rms at about 0.4 s, 0.5 dB at about 0.07 s), so
level, Rd and breath follow with their usual couplings, plus 0.05 Rd per dB. It runs on its own 5 ms clock, so
it is the same at every buffer size. At 0 nothing wanders.

`voice.variation` also brings Vox's own small wanders of pitch, loudness and Rd ([`voice-quality.md`](voice-quality.md)), at 0.4 of
their old scale when it is 1. The two were separate until 30 December 2026, and both made loudness and brightness waver.

Still open: single harmonics wander about twice as far in the recordings. Part of that is their rooms.
