# Vox — notes for Claude

Vox is a synth built on synthkit (the `synthkit/` submodule, pinned).
The owner plays it and gives feedback; Claude writes the code and opens PRs.
The owner tests via the PR's GitHub Pages preview, and installs the plugin zips
from CI at milestones.

## Ground rules

1. **`synthkit/API.md` is the contract.** Work in this repo needs only that
   page plus this repo. Don't read synthkit's source to build the synth; if
   the page is missing something, note it and fix the doc in a synthkit PR.
2. **Don't edit `synthkit/` here.** Kit changes go to the synthkit repo; this
   repo then moves the submodule to the new commit in its own PR.
3. **Real-time safety** (API.md §4a): no allocation, locks, I/O or exceptions
   in `start`, `release`, `render`, `processGlobal`, `processEvents`, `tune`,
   `allocateVoice`. Allocate in `prepare`. No `throw`/`catch` anywhere.
4. **Stable identifiers.** Parameter IDs, `synth.json` `id`, `pluginCode`,
   `vendorCode` and `bundleId` never change once released. Patches store real
   units.
5. **Verify by rendering** before every PR: `--check`, `tools/test_singing.py` and
   `tools/test_clicks.py`, `test_techniques.py` and `test_settings.py` pass (read all of
   their output, and the exit codes), and look at the renders when the change is
   audible. When the owner reports a fault, believe it, reproduce it the way he
   plays (gaps, overlaps, voice mode, the live page), and add a check that fails
   on the faulty build. **Read [`docs/lessons.md`](docs/lessons.md) before working
   on lyrics, judging the voice or adding a voice or a setting**: how to measure it, theories already ruled
   out, known faults.
6. Escape hatches and custom state (API.md §4, §5a) are the way to do unusual
   things. A feature moves into the kit when a second synth needs it.
7. **Porting a browser sketch?** Use the Web Audio blocks (`sk::wa`, API.md
   §8a), which match the browser's nodes sample for sample, and compare the
   port's renders with the sketch's. Input from the page that isn't a
   parameter is a message (§9b); a look of the synth's own is `ui/page.js`
   (§9a), with `ui/style.css` for styling either page.

8. **Follow [`PLAN.md`](PLAN.md)** (milestones and decisions) and keep it
   current. The research lives in 10d6/instrument-research (`docs/voice/`,
   `data/voice_measurements/`, `tools/voice_proto/`).
9. **Licensing ([`LICENSING.md`](LICENSING.md)).** No licence is chosen yet.
   Any PR that imports code, data or a dictionary adds it to the ledger. Flag it
   to the owner (PR description and reply) whenever a resource's terms would
   make the "most permissive possible" licence stricter, or a ledger entry's
   licence changes. Never ship numbers or code from non-commercial or GPL
   sources.

10. **Generated tables.** `src/dsp/vowels.h` (tools/make_vowels.py),
    `src/dsp/levels.h` (`vox_levels --write`), `src/dsp/tuning.h`
    (`vox_tuning --write`) and `src/dsp/phoneme_levels.h` (`vox_phonemes
    --write`) are generated. Any change to the sound path of
    `src/dsp/voice_dsp.h` or the vowel data means re-running `vox_levels
    --write src/dsp/levels.h`; any change to the tract or to `src/dsp/shaping.h`
    means re-running `vox_tuning --write src/dsp/tuning.h`; any change to the
    singer, the tract or `src/dsp/phonemes.h` (even to how randomness is drawn)
    means re-running `vox_phonemes --write src/dsp/phoneme_levels.h` (consonant
    levels and fricative spectra). `src/dsp/speech_units_data.h`
    (tools/make_speech_units.py) comes from recordings and has the glottal source
    divided out: a new source spectrum means remaking it (docs/speech-edges.md). CI's `--check` steps fail otherwise. (`shaping.h` includes `tuning.h`: if it's missing,
    restore it from git before building the tool.)

11. **One control for each job** (docs/parameters.md). Before adding a setting, see whether one does it already
    (`tools/setting_overlap.py`, the mod matrix). On every voice a setting must do what its label says or be greyed out
    (`enabledWhen`), and `docs/parameters.md` must list it (`tools/check_docs.py`).

## Working with the owner

- He judges by ear, on the PR's preview and on clips. Send short mp3s (`tools/make_clips.py`) with numbered names, before
  and after, and ask a few concrete questions about them.
- Plain words, what changed for the player first. Say what was set by ear and what was measured, and own mistakes.
- He merges. When a PR builds on one that is still open, say which to merge first.
- Settle small choices yourself and say what you chose.

## Fresh workspace

A new session starts without the toolchains. Install them first (Ubuntu; the
same script CI uses):

```
git submodule update --init
synthkit/tools/ci/deps.sh native && synthkit/tools/ci/deps.sh web && synthkit/tools/ci/deps.sh plugin
```

Playwright/Chromium for the browser test: usually preinstalled (try
`NODE_PATH=$(npm root -g)`), else `npm install --no-save playwright@1.48.2 &&
npx playwright install --with-deps chromium`. synthkit's CLAUDE.md has more
(pluginval, a local JUCE checkout).

## Commands

```
cmake -S . -B build -G Ninja && cmake --build build
./build/vox_render --check . --out build/renders
./build/vox_render tests/chord.json --out x.wav
./build/vox_render --params
python3 tools/test_singing.py build/vox_render   # word endings, delay, vowels: the faults the owner has heard
python3 tools/test_clicks.py build/vox_render    # clicks in random playing
python3 tools/test_techniques.py build/vox_render   # scoop, fall, run, straight tone: the pitch, from renders
python3 tools/test_settings.py build/vox_render   # every voice setting on the singers: does something, or is greyed out
python3 tools/test_section.py build/vox_render   # the choir: sections and the SATB multis
python3 tools/test_mics.py build/vox_render   # microphones and the stage
python3 tools/check_docs.py build/vox_render   # docs/parameters.md against the build
python3 tools/compare_renders.py <old vox_render> build/vox_render   # is the sound bit-identical? (kit updates, refactors)
python3 tools/plot_words.py out.png "L AO1 S T" build/vox_render      # spectrograms, several builds side by side
python3 synthkit/tools/stress.py build/vox_render 300   # random playing: every note must stop (API.md §10; effects' mix at 0)

# measuring and listening (the first three need pyworld; the datasets' addresses are in each file)
python3 tools/measure_slurs.py VocalSet/FULL build/vox_render   # singers' slurs and Vox's on the same notes
python3 tools/measure_starts.py VocalSet/FULL                   # how singers' notes start
python3 tools/setting_overlap.py build/vox_render               # do two settings do the same job?
python3 tools/measure_scoops.py vocadito                        # singers' scoops and falls
python3 tools/make_clips.py "Onset.mp3" apart build/vox_render onset.type=-1 onset.type=1   # a clip for the owner

# browser page (API.md §11)
cmake -S . -B build-web -G Ninja -DCMAKE_TOOLCHAIN_FILE=synthkit/cmake/wasm32-wasi.cmake && cmake --build build-web
node synthkit/web/test/browser-test.cjs build-web/web/vox.html build-web/test tests/chord.json
node synthkit/web/test/bench-web.cjs build-web/web/vox.html tests/chord.json   # browser speed
node tools/record_page.cjs build-web/web/vox.html out.wav "kept light boat" legato   # key presses on the live page, recorded

# plugins (API.md §12)
cmake -S . -B build-plugin -G Ninja -DSYNTHKIT_PLUGIN=ON -DSYNTHKIT_WEB_UI_DIR=$PWD/build-web/web && cmake --build build-plugin
```

## Are the words understood?

`tools/intelligibility/` scores Vox with speech recognisers (README there; 1.2 GB of
models, so not in CI). Run `lines.py` with the old and new builds after any
change to lyrics, at a slow and a fast `--step`.

## CI

Every PR: native checks, the browser page (Chromium test + browser-vs-native
comparison), a Pages preview linked on the PR, and plugin builds for Windows,
macOS and Linux (plugin check, pluginval, auval) with a zip per OS. A `v*` tag
publishes a release. The steps live in `synthkit/tools/ci/`.
