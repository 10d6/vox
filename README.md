# Vox

A singing voice, physically modelled and learned from real singers, built on
[synthkit](https://github.com/10d6/synthkit). It runs in the browser and as a
VST3 / AU plugin.

A glottal source (the LF model, shaped by Fant's Rd) drives a waveguide vocal
tract with a nasal branch. The vowel is a point on a vowel chart and the
singer's size is the tract's length, both blended from tube shapes fitted to
published vowel measurements. Or pick one of five singers, whose vowels follow rules learned from
recordings (VocalSet) and are played by Vox's own source; these sound the most natural. It slurs, scoops, falls
and sings runs, on keys below the playing range or by itself. It sings typed English lyrics, one syllable per note: the
held vowels are the tract's, and the consonants around them are measured from speech
and played through Vox's own voice. The research behind it is in
[10d6/instrument-research](https://github.com/10d6/instrument-research)
(`docs/voice/`).

| Read | For |
|---|---|
| [`PLAN.md`](PLAN.md) | milestones, decisions, what's next |
| [`docs/singer-tones.md`](docs/singer-tones.md) | the five singers: how their vowels were learned, what each control does to them |
| [`docs/choir.md`](docs/choir.md) | sections of up to 12 singers, and the SATB choirs |
| [`docs/mics.md`](docs/mics.md) | microphone placement and the stage |
| [`docs/techniques.md`](docs/techniques.md) | slurs, scoops, falls, runs, straight tone, and their keys |
| [`docs/lyrics.md`](docs/lyrics.md) | typing lyrics; how syllables follow the notes |
| [`docs/speech-edges.md`](docs/speech-edges.md) | how consonants are sung, scores, remaking the data |
| [`docs/lessons.md`](docs/lessons.md) | what worked, what didn't, how to test the voice, known faults |
| [`docs/parameters.md`](docs/parameters.md) | every parameter |
| [`dynamics`](docs/dynamics.md), [`resonance`](docs/resonance.md), [`ring`](docs/ring.md), [`transitions`](docs/transitions.md), [`voice-quality`](docs/voice-quality.md), [`effort`](docs/effort.md), [`vowel-movement`](docs/vowel-movement.md) | the voice model, part by part |
| [`docs/fricatives.md`](docs/fricatives.md), [`docs/intelligibility.md`](docs/intelligibility.md) | the fallback consonants; the review that led to measured ones |
| [`NOTICE.md`](NOTICE.md), [`LICENSING.md`](LICENSING.md) | credits; licensing |

## Playing it

- **In the browser:** every PR gets a preview link (posted on the PR), and
  `main` is at the repo's GitHub Pages site. This needs GitHub Pages turned
  on once: Settings → Pages → Deploy from a branch → `gh-pages` / root.
- **In your DAW:** each PR's CI run has a **plugin-windows**, **plugin-macos**
  and **plugin-linux** download (under *Checks → CI → Summary → Artifacts*).
  Unzip it and follow `INSTALL.md` inside. Tagging a version (`v0.2.0`)
  publishes them as a release.

## Building

```
git clone --recursive <this repo>
cmake -S . -B build && cmake --build build
./build/vox_render --check . --out renders     # every check; WAVs into renders/
./build/vox_formants --table                   # the vowels still match their targets
./build/vox_levels --check                     # the level table still matches the model
./build/vox_tuning --check                     # the tuning table still matches the tract
./build/vox_phonemes --check                   # the fallback consonants' levels and spectra
python3 tools/test_singing.py build/vox_render # endings, delay, vowels (needs numpy, scipy, soundfile)
python3 tools/test_clicks.py build/vox_render  # no clicks or bursts in random playing
python3 tools/test_techniques.py build/vox_render # scoops, falls, runs: the pitch
python3 tools/test_settings.py build/vox_render   # each setting works on the singers, or is greyed out
python3 tools/test_section.py build/vox_render    # the choir: size, level, width, who sings what
python3 tools/test_mics.py build/vox_render       # microphones and the stage
python3 tools/check_docs.py build/vox_render      # docs/parameters.md matches the build
```

`src/dsp/vowels.h` is generated: `python3 -I tools/make_vowels.py
<instrument-research checkout> src/dsp/vowels.h` (needs numpy and scipy).
`src/dsp/levels.h` is generated too: `./build/vox_levels --write src/dsp/levels.h`
(about 20 s), whenever the voice model's sound path changes; so is
`src/dsp/tuning.h` (`./build/vox_tuning --write src/dsp/tuning.h`), whenever the
tract or `src/dsp/shaping.h` changes, and `src/dsp/phoneme_levels.h` (`vox_phonemes --write`).
`src/dsp/singer_tones_data.h` (`tools/make_singer_tones.py`) and `src/dsp/speech_units_data.h` come from recordings: [`docs/singer-tones.md`](docs/singer-tones.md), [`docs/speech-edges.md`](docs/speech-edges.md).

The browser page and the plugins are built the same way as in synthkit: see
[`synthkit/API.md`](synthkit/API.md) §11–12.

## Layout

| | |
|---|---|
| `synth.json` | identity (name, IDs, plugin codes) and kit features |
| `src/` | the sound engine; `src/dsp/` the voice model and vowel data |
| `tools/` | generators for the tables, calibration, the singing tests, and the measuring tools (`measure_*`, `setting_overlap.py`, `make_clips.py`); `tools/intelligibility/` tests words with speech recognisers |
| `docs/` | see the table above |
| `presets/` | factory presets (`init.json` is what a new instance starts on); a subfolder is a category |
| `multis/` | the choirs: several parts, and which keys each one sings |
| `tests/` | render scenarios checked in CI |
| `ui/layout.json` | the panel layout (and `ui/custom.js` for custom widgets, `ui/style.css` for styles, or `ui/page.js` for a page of the synth's own: API.md §9a) |
| `synthkit/` | the kit, as a pinned submodule |
