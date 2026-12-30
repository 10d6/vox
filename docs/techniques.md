# Slurs and techniques

How the voice moves between notes in quick playing, and four things a singer does on purpose: scoop,
fall, run, straight tone. Tags as in [`transitions.md`](transitions.md): **[V]** measured, **[T]** set by ear.

## Slurs that keep up

Five VocalSet singers' slow and fast scales and arpeggios were measured, and Vox was made to sing the same notes
(`tools/measure_slurs.py`).

| | Singers | Vox before | Vox now |
|---|---|---|---|
| Fast runs: how much of each step is reached, worst tenth of notes | – | 0.11 | 0.85 |
| Key to half-way, fast runs | – | – | 35 ms |
| Key to half-way, slow slurs | – | 100 ms | 80 ms |
| Level just after a slow slur | dips 0.5 to 1.2 dB | up 1 dB going up | dips 0.5 (up) to 1.8 (down) dB |
| Pitch speed in fast runs' slides, semitones/s | 48 | 33 | 42 |

- **The slide follows the playing:** 0.45 of the time since the last note, at least 35 ms and at most
  96, all scaled by `legato.time` / 96 [T, against V: fast passages have a median 0.105 s between notes].
- **The dip before a slide** (`legato.prep`) waits 15 ms, not 40, and only after a note longer than 0.3 s.
- **A small sag** of 1.6 dB after the change, gone in 0.22 s [V for the size].
- **Level per octave** follows the pitch as sung, so it no longer jumps ahead of the slide.

## The keys

Held, below the playing range (`keyswitches` in `synth.json`); they make no sound. Each technique can also
be set to every note in the Scoop and Falls and runs panels, except the straight tone (use `vib.depth` at 0).

| Key | Does |
|---|---|
| C1 (24) | **Scoop**: the note starts below and slides up. In a slur it dips under the new note first |
| D1 (26) | **Fall**: on key-up the pitch drops away as the note dies |
| E1 (28) | **Run**: a slur goes through the scale's notes on the way; with none between, a turn |
| F1 (29) | **Straight tone**: no vibrato while held |

- **Scoop:** 200 cents over 160 ms by default. In vocadito (40 songs, 165 entries; `tools/measure_scoops.py`) 21 % of entries start more than
  80 cents low; the depth's quartiles are 98, 132 and 180 cents, and the time's 64, 116 and 154 ms [V]. The default
  is at the deep end so that asking for one is heard [T].
  - *Which notes* (`scoop.when`): the held key, every start, phrase starts (after 0.3 s with no key down [T]; a chord
    counts as one start), or hard notes (from velocity `scoop.above`, slurred or not). C1 works in all of them.
  - *From where* (`scoop.from`): a set depth, or the next note down in `run.key` and `run.scale`.
  - *How*: `scoop.shape` leaves the low note early or late; Velocity can be sent to `scoop.depth`
    in the mod matrix; `scoop.vary` at 1 spreads depth and time as widely as vocadito's quartiles do [V].
  - A gap under 80 ms counts as a slur: the scoop dips under the note before, or a leap up would hide it [T]. A scooped slur has no Preparation dip.
- **Fall:** 500 cents over 350 ms, faded 60 dB in 1.25 times that (1.8 lingered) [T]. Vocadito has one clear fall in 224 note ends, so nothing to measure.
- **Run:** needs Mono or Legato voicing. `run.key` and `run.scale` give the notes (24 at most), `run.speed` the pace;
  the steps vary by 7 % in length and the last is held 1.3 times as long [T]. A new key takes over from wherever the
  run has got to. It is one voice sliding, the same way as a slur played by hand.

## A click out of a fade

Found while testing these. A note struck while the last one was still dying away (Mono, Legato, or a steal) carried
the old level over but multiplied the envelope in twice, so a sound at a tenth dropped to a hundredth in one sample:
a tick at about −40 dB, too quiet for the click test there was. `tools/test_clicks.py` now measures it.

## Checks

`tools/test_techniques.py` reads the pitch from renders; `tools/test_clicks.py` plays the singers at random with the
technique keys going up and down; `tests/techniques.json` is one of each.
