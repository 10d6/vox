# Vox

A physically modelled singing voice, built on
[synthkit](https://github.com/10d6/synthkit). It runs in the browser and as a
VST3 / AU plugin.

A glottal source (the LF model, shaped by Fant's Rd) drives a waveguide vocal
tract with a nasal branch. The vowel is a point on a vowel chart and the
singer's size is the tract's length, both blended from tube shapes fitted to
published vowel measurements. The research behind it is in
[10d6/instrument-research](https://github.com/10d6/instrument-research)
(`docs/voice/`). Plans: [`PLAN.md`](PLAN.md); parameters:
[`docs/parameters.md`](docs/parameters.md), [`docs/dynamics.md`](docs/dynamics.md) and
[`docs/resonance.md`](docs/resonance.md);
credits: [`NOTICE.md`](NOTICE.md); licensing: [`LICENSING.md`](LICENSING.md).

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
```

`src/dsp/vowels.h` is generated: `python3 -I tools/make_vowels.py
<instrument-research checkout> src/dsp/vowels.h` (needs numpy and scipy).
`src/dsp/levels.h` is generated too: `./build/vox_levels --write src/dsp/levels.h`
(about 20 s), whenever the voice model's sound path changes; so is
`src/dsp/tuning.h` (`./build/vox_tuning --write src/dsp/tuning.h`), whenever the
tract or `src/dsp/shaping.h` changes.

The browser page and the plugins are built the same way as in synthkit: see
[`synthkit/API.md`](synthkit/API.md) §11–12.

## Layout

| | |
|---|---|
| `synth.json` | identity (name, IDs, plugin codes) and kit features |
| `src/` | the sound engine; `src/dsp/` the voice model and vowel data |
| `tools/` | the vowel table generator and the formant check |
| `docs/` | parameter reference |
| `presets/` | factory presets (`init.json` is what a new instance starts on); a subfolder is a category |
| `tests/` | render scenarios checked in CI |
| `ui/layout.json` | the panel layout (and `ui/custom.js` for custom widgets, `ui/style.css` for styles, or `ui/page.js` for a page of the synth's own: API.md §9a) |
| `synthkit/` | the kit, as a pinned submodule |
