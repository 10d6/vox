# Credits and notices

Vox uses numbers derived from these sources. Keep this file with any distribution of Vox (the
repository, the web page, plugin downloads), and see [`LICENSING.md`](LICENSING.md) for the full
ledger.

## Attribution required (CC BY 4.0)

- **VocalSet**: J. Wilkins, P. Seetharaman, A. Wahl, B. Pardo, "VocalSet: A Singing Voice
  Dataset," ISMIR 2018 (Zenodo 10.5281/zenodo.1442513), licensed CC BY 4.0
  (https://creativecommons.org/licenses/by/4.0/). Vox's couplings of pulse shape, vibrato extent
  and pitch to dynamics, its vibrato onset, rate and irregularity defaults, and its level-per-octave
  reference are derived from measurements of VocalSet made in 10d6/instrument-research
  (`data/voice_measurements/vocalset_*`, CC BY 4.0). No VocalSet audio is included.

## Cited, no licence terms attached (published facts, CC0 data)

- Vowel shapes are fitted to the formant means of J. Hillenbrand, L. A. Getty, M. J. Clark,
  K. Wheeler, "Acoustic characteristics of American English vowels," JASA 97 (1995).
- The glottal source follows G. Fant, J. Liljencrants, Q. Lin (1985) and G. Fant (1995) (the LF
  model and its Rd parameter).

## Code

- `src/dsp/voice_dsp.h` comes from 10d6/instrument-research (MIT licence, same owner).
