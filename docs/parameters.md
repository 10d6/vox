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
  become each patch's base values rather than being replaced. Still planned:
  `voice.grit`. (Diction became `lyric.diction`.)

## Intent layer (M2a)

Details and sources: [`dynamics.md`](dynamics.md).

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `voice.singer` | Singer | Modelled, Female 1-2, Male 1-3 | Modelled | Whose vowels: the simulated tract's, or a real singer's learned tone ([singer-tones.md](singer-tones.md)). |
| `voice.dynamics` | Dynamics | −24–0 dB | −8 | dB below full voice. Sets the level, and with it Rd, breath noise, vibrato extent and a little pitch drift. CC 1 (mod wheel). Modulatable. |
| `voice.variation` | Variation | 0–2 | 1 | Loudness, brightness, breath and pitch wander by themselves; at 1 loudness as in real held notes, pitch a little less ([effort.md](effort.md), [voice-quality.md](voice-quality.md)). Modulatable. |
| `voice.velDyn` | Velocity → dynamics | 0–24 dB | 10 | How much the softest key strike takes off the dynamics. |
| `voice.pitchLevel` | Level per octave | 0–12 dB | 6 | Louder up the singer's range (±1.5 octaves from its middle: by tract length on Modelled, fixed for each singer). |
| `voice.register` | Register | Auto, Chest, Head | Auto | Modelled only. Auto: by pitch for the tract length, per note, with hysteresis in legato. |
| `voice.support` | Support | 0–1 | 0.8 | Pitch steadiness against dynamics: 0.7 ct/dB of drift at 0.8, 2.3 at 0. Modulatable. |

## Intent layer (M2b): resonance

Details and sources: [`resonance.md`](resonance.md).

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `voice.bright` | Brightness | −1–1 | 0 | Dark (rounded lips, softer source) to bright (ring, spread lips, pressed). Modulatable. |
| `voice.ring` | Ring | 0–1 | 0.2 | The singer's formant: narrow epilarynx, wide pharynx. Grows 0.02 per dB above mf. Modulatable. |
| `voice.twang` | Twang | 0–1 | 0 | Aryepiglottic narrowing: bright, cutting, F1/F2 up. Modelled only. Modulatable. |
| `voice.tuning` | Resonance tuning | Off, Classical, Belt | Classical | Modelled only. Classical: R1 just above f0 once f0 nears it. Belt: R1 on 2 f0 (300–750 Hz). |
| `voice.tuneAmt` | Tuning strength | 0–1 | 0.8 | How far R1 moves toward the rule's target (in log frequency). Modelled only. Modulatable. |

## Articulation and output (M2c)

Details and sources: [`transitions.md`](transitions.md).

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `onset.type` | Onset | −1–1 | 0 | Breathy (−1) … soft (0) … hard (+1). Modelled: notes from silence. The singers: any note that isn't slurred. |
| `onset.velocity` | Velocity → onset | 0–1 | 0.5 | Adds 1.2 × this × (velocity − 0.6) to the onset. |
| `legato.time` | Transition time | 30–300 ms | 96 | 10–90 % time of a slow legato pitch change (VocalSet median); in quick playing slides are shorter, in proportion to it. |
| `legato.overshoot` | Overshoot | 0–150 ct | 15 | Peak swing past the new note. |
| `legato.prep` | Preparation | 0–100 ct | 9 | Dip the other way before the glide (which waits 15 ms for it, after notes over 0.3 s). |
| `out.gain` | Output | −24–24 dB | 0 | Level after the voice. |

## Section

Details: [`choir.md`](choir.md). Not on Modelled.

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `choir.size` | Singers | 1–12 | 1 | People on each note. |
| `choir.tuning` | Pitch spread | 0–40 ct | 10 | Standard deviation of their pitch errors. |
| `choir.timing` | Timing spread | 0–80 ms | 25 | Standard deviation of how late they are, behind the leader. |
| `choir.voices` | Different voices | 0–1 | 0.5 | How much their mouths and tones differ. |
| `choir.width` | Width | 0–1 | 0.7 | Across the stereo; with the mics on, 1 is 5 m. |

## Mics

Details: [`mics.md`](mics.md). In the Mics panel; the last two are labelled Left–right and Back there.

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `mic.on` | Mics | off/on | off | Off: no microphones, as before. |
| `mic.distance` | Mic distance | 0.4–20 m | 3 | To the front row. The balance with the Room moves, the loudness hardly. |
| `mic.elevation` | Mic elevation | 0–90 ° | 15 | 90: straight above. |
| `mic.angle` | Mic angle | −180–180 ° | 0 | 0 in front, 90 on the singers' left, 180 behind. |
| `stage.side` | Stands left–right | −6–6 m | 0 | Where these singers stand, seen from the front. |
| `stage.back` | Stands back | 0–10 m | 0 | Behind the front row. |

## Reverb

This voice's own, beside a multi's shared Room: [`mics.md`](mics.md).

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `reverb.on` | Reverb | off/on | off | |
| `reverb.mix` | Reverb amount | 0–100 % | 30 | 25 is as loud as the Room at its usual level. Modulatable. |
| `reverb.space` | Reverb space | Room, Chamber, Hall, Cathedral, Plate | Hall | |
| `reverb.decay` | Reverb decay | 0.25–4 × | 1 | Against the space's own length. |
| `reverb.predelay` | Reverb pre-delay | 0–200 ms | 15 | |
| `reverb.damping` | Reverb damping | 0–100 % | 50 | More is darker. |

## Techniques

Details and sources: [`techniques.md`](techniques.md). Held keys: C1 scoop, D1 fall, E1 run, F1 straight tone.

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `scoop.when` | Scoop | Held key, Every start, Phrase starts, Hard notes | Held key | Phrase starts: after 0.3 s of rest. |
| `scoop.above` | Hard from | 1–127 | 100 | The velocity from which a note is hard, for Hard notes. |
| `scoop.from` | Scoop from | Set depth, Scale note | Set depth | Scale note: the next one down in `run.key`, `run.scale`. |
| `scoop.depth` | Scoop depth | 50–700 ct | 200 | How far below the note it starts. Modulatable. |
| `scoop.time` | Scoop time | 50–500 ms | 160 | Modulatable. |
| `scoop.shape` | Scoop shape | −1–1 | 0 | Leaves the low note early (−1) or late (+1). Modulatable. |
| `scoop.vary` | Scoop variation | 0–1 | 0.3 | 1: as varied as 40 recorded songs. |
| `fall.when` | Fall | Held key, Every end | Held key | |
| `fall.depth` | Fall depth | 100–1200 ct | 500 | |
| `fall.time` | Fall time | 100–1000 ms | 350 | The note dies away with it. |
| `run.when` | Run | Held key, Every slur | Held key | Mono or Legato voicing. |
| `run.key` | Key | C … B | C | |
| `run.scale` | Scale | Major, Minor, Major pentatonic, Minor pentatonic, Blues, Chromatic | Major pentatonic | |
| `run.speed` | Run speed | 4–14 /s | 9 | Notes a second. |

## Lyrics

How the lyric is typed and sung: [`lyrics.md`](lyrics.md).

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `lyric.on` | Lyrics | off/on | off | Sing the lyric, one syllable per note. Off: the Vowel controls choose the vowel. Typing a lyric switches it on. |
| `lyric.advance` | Next syllable on | Every note, Detached notes | Every note | Detached notes: a note played while another is held keeps the syllable (melisma). |
| `lyric.consonants` | Consonant length | 0.5–3 × | 1 | Scales every consonant's length, before the playing pace shortens it ([`lyrics.md`](lyrics.md), Pace). |
| `lyric.diction` | Consonant level | −6…+12 dB | 0 dB | The noisy consonants (fricatives, stops, affricates, /h/) above their measured balance; word endings are already lifted for singing ([`speech-edges.md`](speech-edges.md)). |
| `lyric.restart` | Restart on play | off/on | on | Back to the first syllable when the host's transport starts. |

## Physical layer (M1)

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `tract.length` | Tract length | 12.5–19.5 cm | 14.6 | Glottis to lips. Blends the fitted shapes of children (13.6 cm), women (14.6) and men (17.1); beyond them the nearest group's shape is stretched. Takes effect from the next note started from silence: the tube's section count can't change while it sounds. |
| `tract.nasal` | Nasal | 0–2 cm² | 0 | Velum opening into the nasal branch. Modelled only. Modulatable. |
| `vowel.back` | Front–back | 0–1 | 0.612 (/ɑ/) | Vowel map x: 0 front (/i/), 1 back (/o/). Modulatable. |
| `vowel.close` | Open–close | 0–1 | 0 (/ɑ/) | Vowel map y: 0 open (/ɑ/), 1 close (/i/). Modulatable. |
| `vowel.glide` | Vowel glide | 5–300 ms | 40 | Time constant of the move to a new vowel. |
| `vowel.start` | Starts with | Vowel, M, N, L, W, Y, D, B | Vowel | Lyrics off: the consonant before the vowel; a slurred note keeps the vowel. |
| `vowel.move` | Vowel movement | 0–1 | 0.2 | Slow drift of the first three resonances while a vowel is held ([vowel-movement.md](vowel-movement.md)). |
| `src.rd` | Pressed–relaxed | 0.3–2.7 | 0.8 | Fant's Rd at full voice; softer dynamics (+0.05 per dB) and head voice (+0.3) add to it. CC 74. Modulatable. |
| `src.breath` | Breath | 0–0.5 | 0.05 | Aspiration at full voice: breath-band noise (0.3–3.5 kHz) following the glottal opening, shaped by the tract; rises 3 % per dB softer. Modulatable. |
| `src.rough` | Roughness | 0–1 | 0.2 | Jitter 0.2–2.2 % and shimmer 1–9 % per period (squared curve). Modulatable. |
| `vib.depth` | Vibrato depth | 0–150 ct | 40 | Peak deviation at full voice (narrower when softer). Init routes aftertouch to it. Modulatable. |
| `vib.rate` | Vibrato rate | 3.5–8 Hz | 5.3 | Modulatable. |
| `vib.onset` | Vibrato delay | 0–1.5 s | 0.2 | Time to full depth at each new (non-legato) note. |
| `vib.irregular` | Vibrato irregularity | 0–1 | 0.3 | Random wander of rate (±8 %) and depth (±25 %). Modulatable. |

Kit defaults changed: `env1.attack` 0.003 s (the onset shapes the start), `env1.decay` 0.3 s,
`env1.sustain` 1, `env1.release` 0.18 s, `env1.velocity` 0 (velocity acts
through dynamics). Since M3a the voice applies the envelope itself (`ampEnv` off in
`synth.json`) so the final consonants of a syllable sound after the key is released; the release
is then a fade of 60 dB over `env1.release`, starting after them.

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

These are the map's points, which the Vowel panel uses. Lyrics put four phonemes elsewhere, for the ear's sake
([`lyrics.md`](lyrics.md)): AA (0.76, 0.12), AE (0.32, 0.04), EY's start (0.14, 0.32), and the schwa AH0 at /ʌ/.

## One control for each job

Settings were compared by what they change (rendered at both ends on Modelled, Female 1 and Male 2).

| Competed | Now |
|---|---|
| Effort variation and Variation: both made level and brightness wander | One `voice.variation`. At 1: the effort wander as measured, and 0.4 of the old Variation |
| Register on a singer's tone and Brightness: the same change of tone (similarity 0.89 and 0.84 when it had an effect there) | Register is for Modelled |
| The kit's Glide and Transition time: two slides, one on the other | Glide is off the page, and set to 0 in older patches |
| Velocity → scoop, Hard notes and the mod matrix | The first is gone: route Velocity to Scoop depth |
| The envelope's attack and velocity, Onset and Velocity → dynamics | The envelope's are under Advanced |
| Preparation in a scooped slur: two dips | The scoop replaces it |
| Output and Volume | Output (a preset's own level) is under Advanced |

Patches from version 1 are converted as they load (`migratePatch`).

Left alone, though they still overlap (`tools/setting_overlap.py`; 1 is the same change of tone, −1 the opposite):

- **Brightness and Ring on Modelled, 0.89:** Brightness includes some Ring by design. On the singers, 0.1.
- **Brightness and Breath on Male 2, −0.97** (Female 1, −0.50): more breath fills in over the same highs that Brightness
  moves, so to a spectrum they are opposites. One is air and the other tone, so both stay.
- **Dynamics and Pressed–relaxed, 0.83 on Modelled:** singing louder presses the source. Dynamics also sets the level.

`tools/check_docs.py` (in CI) keeps this page's names and ranges the same as the build's.
