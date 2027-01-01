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
  (`data/voice_measurements/vocalset_*`, CC BY 4.0). The tones of the singers
  in `src/dsp/singer_tones_data.h` are fitted to recordings of its singers female1, female6, male1, male4 and male11,
  and how those singers slur and start notes shaped Vox's. No VocalSet audio is included.

- **LibriSpeech**: V. Panayotov, G. Chen, D. Povey, S. Khudanpur, "LibriSpeech: an ASR corpus
  based on public domain audio books," ICASSP 2015 (OpenSLR 12), licensed CC BY 4.0. The levels of
  Vox's consonants relative to its vowels and the spectra of its fricatives
  (`src/dsp/phoneme_levels.h`, `tools/librispeech_templates.h`) are derived from measurements of
  LibriSpeech made in 10d6/instrument-research
  (`data/voice_measurements/librispeech_*`, CC BY 4.0). No LibriSpeech audio is included.

- **vocadito**: R. Bittner, K. Pasalo, J. Bosch, G. Meseguer-Brocal, D. Rubinstein, "vocadito: A dataset of solo vocals with
  f0, note, and lyric annotations," 2021 (https://zenodo.org/records/5578807), licensed CC BY 4.0. How far held vowels' resonances
  move and how far their loudness and harmonics waver set the sizes of Vox's Vowel movement and Variation controls; how deep and
  long singers' scoops are guided the Scoop defaults. Measured and adapted; no vocadito audio is included.

## Cited, no licence terms attached (published facts, CC0 data)

- Vowel shapes are fitted to the formant means of J. Hillenbrand, L. A. Getty, M. J. Clark,
  K. Wheeler, "Acoustic characteristics of American English vowels," JASA 97 (1995).
- The glottal source follows G. Fant, J. Liljencrants, Q. Lin (1985) and G. Fant (1995) (the LF
  model and its Rd parameter).

## Code

- `src/dsp/voice_dsp.h` comes from 10d6/instrument-research (MIT licence, same owner).

## The CMU Pronouncing Dictionary

The lyrics editor embeds the CMU Pronouncing Dictionary (https://github.com/cmusphinx/cmudict),
re-encoded in `ui/custom.js`. Its licence:

```
Copyright (C) 1993-2015 Carnegie Mellon University. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
   The contents of this file are deemed to be source code.

2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in
   the documentation and/or other materials provided with the
   distribution.

This work was supported in part by funding from the Defense Advanced
Research Projects Agency, the Office of Naval Research and the National
Science Foundation of the United States of America, and by member
companies of the Carnegie Mellon Sphinx Speech Consortium. We acknowledge
the contributions of many volunteers to the expansion and improvement of
this dictionary.

THIS SOFTWARE IS PROVIDED BY CARNEGIE MELLON UNIVERSITY ``AS IS'' AND
ANY EXPRESSED OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL CARNEGIE MELLON UNIVERSITY
NOR ITS EMPLOYEES BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## Hi-Fi Multi-Speaker English TTS Dataset

`src/dsp/speech_units_data.h` holds spectra measured from recordings of speaker 8051 in the Hi-Fi
Multi-Speaker English TTS Dataset (E. Bakhturina, V. Lavrukhin, B. Ginsburg, Y. Zhang, 2021,
arXiv:2104.01497, http://www.openslr.org/109), licensed under the Creative Commons Attribution 4.0
International licence (https://creativecommons.org/licenses/by/4.0/). Changed: the recordings were cut
into speech transitions, analysed into band spectra and selected. No endorsement is implied.

## Voice directivity

The levels by direction in `src/dsp/stage.h` are from table B.3 of C. Hopkins, S. Graetzer and G. Seiffert, "Sound power of
speech between 63 Hz and 20 kHz at a normal vocal effort level", Acta Acustica 2026, 10, 63
(https://doi.org/10.1051/aacus/2026053), licensed under the Creative Commons Attribution 4.0 International licence
(https://creativecommons.org/licenses/by/4.0/). Changed: octave bands only, some directions interpolated. No endorsement is
implied.
