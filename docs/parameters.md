# Vox parameters

Parameter IDs are permanent once a version is released (`v*` tag); until then
they may still change. Patches store real units.

## Layout

Two layers, following the research's control design
(instrument-research `docs/voice/singer_technique_and_control.md`):

- **Physical layer** (M1, below): what the model needs, in its own units.
  Namespaces `tract.*`, `vowel.*`, `src.*`, `vib.*`.
- **Intent layer** (M2): what a singer thinks in: dynamics, brightness,
  breathiness, register, twang, grit, support. These move the physical
  values from their settings through the measured coupling rules (breath
  pressure with pitch, tilt with dynamics…), so the physical parameters
  become each patch's base values rather than being replaced. Planned IDs:
  `voice.dynamics`, `voice.bright`, `voice.register`, `voice.twang`,
  `voice.grit`, `voice.support`, `voice.diction`.

## Physical layer (M1)

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `tract.length` | Tract length | 12.5–19.5 cm | 14.6 | Glottis to lips. Blends the fitted shapes of children (13.6 cm), women (14.6) and men (17.1); beyond them the nearest group's shape is stretched. Takes effect from the next note started from silence: the tube's section count can't change while it sounds. |
| `tract.nasal` | Nasal | 0–2 cm² | 0 | Velum opening into the nasal branch. Modulatable. |
| `vowel.back` | Front–back | 0–1 | 0.612 (/ɑ/) | Vowel map x: 0 front (/i/), 1 back (/o/). Modulatable. |
| `vowel.close` | Open–close | 0–1 | 0 (/ɑ/) | Vowel map y: 0 open (/ɑ/), 1 close (/i/). Modulatable. |
| `vowel.glide` | Vowel glide | 5–300 ms | 40 | Time constant of the tract's move to a new shape. |
| `src.rd` | Pressed–breathy | 0.3–2.7 | 1.0 | Fant's Rd: the LF pulse shape. CC 74. Modulatable. |
| `src.breath` | Breath noise | 0–0.5 | 0.06 | Aspiration, gated by the glottal opening. Modulatable. |
| `src.rough` | Roughness | 0–1 | 0.2 | Jitter 0.2–2.2 % and shimmer 1–9 % per period (squared curve). Modulatable. |
| `vib.depth` | Vibrato depth | 0–150 ct | 35 | Peak deviation. CC 1 (the mod wheel) for now; M2 is likely to move the mod wheel to dynamics. Modulatable. |
| `vib.rate` | Vibrato rate | 3.5–8 Hz | 5.6 | Modulatable. |

Kit defaults changed: `env1.attack` 0.03 s, `env1.decay` 0.3 s,
`env1.sustain` 1, `env1.release` 0.18 s.

## The vowel map

| Vowel | Word | back | close |
|---|---|---|---|
| i | heed | 0.000 | 1.000 |
| ɪ | hid | 0.142 | 0.715 |
| e | hayed | 0.113 | 0.585 |
| ɛ | head | 0.271 | 0.318 |
| æ | had | 0.198 | 0.311 |
| ɑ | hod | 0.612 | 0.000 |
| ɔ | hawed | 0.875 | 0.180 |
| o | hoed | 1.000 | 0.529 |
| ʊ | hood | 0.776 | 0.603 |
| u | who'd | 0.908 | 0.871 |
| ʌ | hud | 0.722 | 0.248 |
| ɝ | heard | 0.557 | 0.588 |

Positions come from the men's mean log F1 and F2 (Hillenbrand et al. 1995),
normalised; `tools/make_vowels.py` writes them, with the shapes, into
`src/dsp/vowels.h`. Between vowels the tract blends the log areas of the
surrounding three (a Delaunay triangle); outside them it takes the nearest
edge of the map.
