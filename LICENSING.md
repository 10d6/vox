# Licensing notes

**No licence has been chosen for Vox yet.** This page records what the inputs
allow, so the choice can be made later without re-auditing everything.

## The most permissive licence currently possible

As of 30 December 2026 (nothing since 7 December made it stricter): **any licence for Vox's own code, including a
public-domain-equivalent one (0BSD, MIT-0, Unlicense) or MIT**, with four
conditions that no code licence can remove:

1. **Attribution for CC BY 4.0 data.** Numbers derived from VocalSet, EMVD,
   LibriSpeech, vocadito, Hi-Fi TTS or Rosen et al. (2024) must be credited wherever they
   ship (a NOTICE file, the README and the plugin's about text). This does not
   constrain the code's licence. Since M2a Vox ships VocalSet-derived numbers;
   the credit is in [`NOTICE.md`](NOTICE.md). Still to do before a release: the
   same credit in the plugin zips and the page's about text.
2. **Plugin binaries are under JUCE's terms too.** Under JUCE's AGPLv3 option
   the binaries would have to be AGPL; to keep the release permissive, the
   plugins need JUCE's non-AGPL licence (Starter or paid). The web build and
   the core contain no JUCE.
3. **The CMU Pronouncing Dictionary's notice (2-clause BSD).** Since M3a the page and
   plugins embed CMUdict. Its copyright notice, conditions and disclaimer must stay with the
   source (they are above the data in `ui/custom.js`) and be reproduced in the documentation of
   binary releases (`NOTICE.md`, to go into the plugin zips and the page's about text with the
   CC BY credits). Permissive; it doesn't restrict the choice of Vox's licence.
4. **synthkit must be licensed compatibly.** synthkit has no licence yet
   either (same owner). If Vox uses any `sk::wa` Web Audio block, Chromium's
   BSD notice ships too.

## Ledger

Every resource Vox uses or plans to use. Add a row in the same PR that
imports something.

| Resource | Used for | Licence | Constraint | Verified |
|---|---|---|---|---|
| synthkit (10d6/synthkit) | engine, page, plugins | none yet (owner's) | must be licensed before release | 2026-12-06 |
| JUCE (via synthkit `plugin/`) | VST3/AU/standalone | AGPLv3 or JUCE licence | use the non-AGPL licence for a permissive release | 2026-12-06 |
| `sk::wa` blocks (Chromium) | not used yet | BSD-3-Clause | keep notice if used | 2026-12-06 |
| `tools/voice_proto/voice_dsp.h` (instrument-research @ 0ef437f) | DSP core, in use as `src/dsp/voice_dsp.h` (M1) | MIT (owner's) | keep MIT notice, or relicense as owner | 2026-12-06 |
| `hillenbrand1995_rigid_areas.csv`, `hillenbrand1995_targets.csv` (instrument-research @ 0ef437f) | vowel shapes and formant targets, in use as `src/dsp/vowels.h` (M1) | CC0 (from published facts) | cite Hillenbrand et al. 1995 (courtesy) | 2026-12-06 |
| `story2008_*`, `story_hillenbrand1995_*` | MRI-seeded shapes (optional) | CC0 (facts) | cite Story 2008 (courtesy) | 2026-12-06 |
| `lf_rd_source_table.csv` | Rd per dB of dynamics (M2a, via the research's derivation) | CC0 (model) | none | 2026-12-06 |
| `vocalset_*` | in use (M2a): couplings to dynamics, vibrato defaults, level per octave; transitions (M2c) | CC BY 4.0 | credit "VocalSet (Wilkins et al., 2018)": done in `NOTICE.md` | 2026-12-06 |
| `rosen2024_*` | planned for breath pressure; nothing in Vox comes from it so far | CC BY 4.0 | credit "Rosen, Veillette & Nusbaum (2024)" | 2026-12-06 |
| `librispeech_*` | in use: consonant levels (M3a) and fricative spectra (M3b, templates copied into `tools/librispeech_templates.h`), both in `src/dsp/phoneme_levels.h`; formant checks | CC BY 4.0 | credit "LibriSpeech (Panayotov et al., 2015)": done in `NOTICE.md` | 2026-12-07 |
| VocalSet recordings (female1, female6, male1, male4, male11) | the singer tones, `src/dsp/singer_tones_data.h`; how slurs and note starts are shaped (`tools/measure_slurs.py`, `measure_starts.py`) | CC BY 4.0 | credit in NOTICE.md; fitted spectra, no audio | 2026-12-29 |
| `vocadito_*` | in use: the Scoop defaults and variation (`tools/measure_scoops.py`); the sizes of `vowel.move` and `voice.variation` | CC BY 4.0 | credit "vocadito (Bittner et al., 2021)": done in `NOTICE.md` | 2026-12-06 |
| `emvd_*`, `distortion_subharmonics_*` | grit and distortion (M5) | CC BY 4.0 | credit EMVD (Tailleur et al., 2024) and VocalSet | 2026-12-06 |
| CMUdict (cmusphinx/cmudict @ 7479086) | in use (M3a): lyric dictionary, embedded in `ui/custom.js` by `tools/make_dictionary.py` | BSD-2-Clause (CMU) | keep the notice with source and binaries: done in `ui/custom.js` and `NOTICE.md` | 2026-12-07 |
| Hi-Fi TTS, speaker 8051 (Bakhturina et al. 2021) | `src/dsp/speech_units_data.h`: spectra measured from the recordings | CC BY 4.0 | **attribution must travel with Vox and anything built from it**; accepted by the owner | 2026-12-22 |
| Hopkins, Graetzer & Seiffert (2026), Acta Acustica 10, 63, table B.3 | `src/dsp/stage.h`: a voice's level by direction, in octave bands | CC BY 4.0 | credit: done in `NOTICE.md`; adds no new condition (other CC BY data is used already) | 2027-01-01 |
| charsiu/en_w2v2_fc_10ms | build-time phone alignment only; downloaded, not in the repo | not audited | nothing of it ships | 2026-12-22 |
| SoulX-Singer | listening comparison only, in December 2026; not in the repo, and no number in Vox comes from it | weights Apache-2.0; songs it was trained on not disclosed; its evaluation set is CC BY-NC | use neither its output nor that set for anything shipped | 2026-12-29 |
| Kokoro, WORLD (pyworld), wav2vec2, Whisper | `tools/intelligibility/` (test speech and scoring) and, for WORLD, the measuring tools and `make_singer_tones.py`; downloaded, not in the repo | not audited for shipping | test only: ship no output or derived numbers | 2026-12-22 |

Not to be used for anything shipped: non-commercial sets (choir multitracks,
phonation-mode and CVT datasets, GTSinger and similar) and GPL code
(VocalTractLab). They may only validate locally, never supply numbers or code.

## Rule: flag changes

Raise it with the owner, in the PR description and the reply, whenever:
- a new resource would make the "most permissive" line above stricter
  (copyleft, non-commercial, no licence, or a new attribution duty);
- a resource in the ledger changes its licence or its terms can't be
  re-verified;
- the plugin or web build starts using a component not in the ledger.

Then update the line above and the ledger in the same PR.
