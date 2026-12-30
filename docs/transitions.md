# Onsets and legato transitions (M2c)

How notes start and how the voice moves between them. Sources are in 10d6/instrument-research
(control = `docs/voice/singer_technique_and_control.md`); tags as there: **[V]** measured or
checked, **[D]** derived, **[T]** a tuning choice to revisit by ear.

## Onsets (`onset.type`, `onset.velocity`)

This section is the Modelled voice's. The singers' starts, and what Onset does to them:
[`singer-tones.md`](singer-tones.md).

Notes that start from silence (one struck in the last note's fade keeps sounding, and Onset does nothing). Glottal (hard), balanced and aspirate onsets differ in when the
folds close against the rise of breath pressure; one control morphs between them (control §3 [D]).
The effective hardness is `onset.type` + 1.2 × `onset.velocity` × (velocity − 0.6), clamped to
±1, so a hard key strike gives a harder start.

| | Voicing | Source | Measured (A3, Init) |
|---|---|---|---|
| Hard (+1) | rises in 4 ms | Rd − 0.35, back over 60 ms (a pressed start) | first 60 ms ~1 dB above the sustained level |
| Balanced (0) | rises in 25 ms | — | reaches the sustained level within ~60 ms |
| Aspirate (−1) | waits 90 ms, then rises in 65 ms | Rd + 0.8, back over 150 ms (breathy) | breath alone for the first ~90 ms, ~7 dB under the note |

All values [T]. The breath lead-in is the breath noise of the open glottis (no extra noise is
added). The level is set for the Rd without the onset's offset, so a pressed start comes out a
little louder and a breathy one quieter, as they would. The kit's envelope attack is now 3 ms;
the onset shapes the start instead.

## Legato transitions (`legato.time`, `legato.overshoot`, `legato.prep`)

When a note starts while the voice is still sounding (Mono or Legato voicing, or a steal).
Measured in VocalSet (control §3.1 [V], 9,691 transitions from 20 singers):

- **Glide:** a second-order response with damping 0.73 (VocalSet's fit: 0.71–0.75 over singers),
  on an offset from the new note, so pitch bend still acts at once. `legato.time` is the 10–90 %
  time (96 ms median; fast passages 57–62, slow 115–117, breathy 122) and sets the natural
  frequency: ω = 2.25 / time. Quicker playing shortens it in proportion ([`techniques.md`](techniques.md)). The kit's own Glide
  would be a second slide on top, so it isn't on the page.
- **Overshoot:** VocalSet's overshoot is about constant in cents (13.6 for steps of 80–150 cents,
  14.6–16.3 for 150–600), while a linear glide's grows with the interval (3.5 % at ζ = 0.73). So a
  bump of (overshoot − 3.5 % of the interval, at least 0) is added in the direction of the step,
  peaking 80 ms after the glide reaches 90 % and decaying over ~100 ms [T for the shape].
- **Preparation:** a dip opposite to the step (VocalSet: 9.1 cents). Singers make it *before* the
  change; a keyboard can't anticipate, so the glide waits 15 ms while the pitch dips [T], and only
  after a note longer than 0.3 s. With `legato.prep` at 0 there is no wait; deeper
  dips wait longer (about 90 ms at 100 cents), and a scooped slur has none.
- **Vibrato:** dips to 35 % depth over 40 ms at the change and recovers over ~250 ms, so it
  doesn't blur the transition (control §3.1: reset or align vibrato at legato changes [D]).

**Checked by rendering** (Init, vibrato off, A3 up and down, 16 transitions averaged, pitch
tracked from the audio):

| Step | 10–90 % | Overshoot | Preparation |
|---|---|---|---|
| 100 cents | 85 ms | 13.2 ct | 6.3 ct |
| 200 cents | 93 ms | 14.6 ct | 7.8 ct |
| 500 cents | 95 ms | 18.0 ct | 7.9 ct |
| VocalSet median | 96 ms | 13.6–16.3 ct | 9.1 ct |

The tracker's 30 ms window smears the short dip, so the rendered preparation reads a little low.

(The table is from M2c. Since then the slide shortens in quick playing and the wait is shorter:
[`techniques.md`](techniques.md), which also has scoops, falls and runs.)

## Output (`out.gain`)

±24 dB after the voice. The dynamics control sets how hard the singer sings, which also sets the
level; soft-sung presets (Pop intimate, Nasal hum, the choir voices) use it to sit at a playing
level, as a close microphone would.
