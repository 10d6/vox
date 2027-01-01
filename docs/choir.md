# Choir

A **section** is several people singing one note: *Singers* in the Section panel, 1 to 12, on any of the learned singers.
A **choir** is a multi with a section per part (`multis/`). Code: `src/dsp/section.h`. Research: instrument-research
`docs/voice/choir.md`.

## Playing one

| Multi | What plays what |
|---|---|
| Choir: SATB, Choir: Cathedral, Quartet | Sopranos take the highest key (from C4), basses the lowest (up to B3), altos and tenors what's between, split at B♭3. 8, 12 and 1 singers a part |
| Choir: Conductor, Hall seat, Nave | the same, standing on a stage in front of microphones ([`mics.md`](mics.md)) |
| Choir: Women, Choir: Men | the top (or bottom) key to one section, the rest to the other |
| Choir: Chords | no sharing out: men below, women above, crossfading around C4. For pads and for more than four notes |

- Sopranos and basses are in Legato, so a melody or bass line slurs when its keys overlap.
- The multis wait 20 ms after a chord's first key before sharing it out, so a hand that isn't quite together doesn't send the
  sopranos through every note on the way.
- **Linked**: the vowel, its start consonant, Dynamics and Voice Mode move every part together. Any other control on the list can be
  added. In the SATB choirs the altos and tenors don't follow Voice Mode (open dots): they stay in Poly, because they get every
  note between the outer two and Legato would drop all but one. Click their dots to link them.
- A lone note from C4 up is the sopranos', below it the basses'.

## How a section is made

The voice sings as it always does and leads. The others follow what it did a moment ago (pitch, level, source and
spectrum), each at a delay of their own, so slurs, scoops, falls, start consonants and endings all come along, a
little ragged. Each has their own:

| | Size | From |
|---|---|---|
| pitch error, new each note | *Pitch spread*, standard deviation | choirs measure 16-30 ct overall; listeners prefer less |
| slow drift, flutter | half of it; 3 ct | set by judgement |
| lateness, new each note | even over 0 to 3.5 × *Timing spread* | tens of ms in ensembles |
| vibrato | own phase, ±0.4 Hz, depth ±35 % | research table |
| level, source | ±1.5 dB, Rd ±0.15 | research table |

**Four mouths.** A singer's source is cheap, and the mouth (a filter and its design) is most of the cost. Filters are linear, so
the others share four mouths, each at its own place in the stereo. With *Different voices* up, each is another
learned singer of the same sex, and another size (5 % standard deviation at 0.5). Up to 5 singers, everyone has their own
mouth. People stop counting voices at about four (research §5), which is why four should do. The owner finds 12
singers sometimes worth it over 8, depending on the settings.

The leader makes the breath noise and the noisy consonants for all, so an s stays one s.

Loudness is the same at every size. At one singer the sound is bit for bit what it was.

## Cost

Times real time, four held notes, in the cloud workspace (slower than most computers):

| Singers a note | Native | Browser |
|---|---|---|
| 1 | 15 | 6.9 |
| 8 | 5.7 | about 2.3 |
| 12 | 5.3 | about 2.2 |

Going from 5 to 12 singers costs little; the mouths are paid for by then. Each note of a section costs about three solo voices, so
*Choir: Chords* with ten fingers down is the heavy case. Made on the way: the filters compute four samples at once
(identical output), which made solo voices about 20 % faster too.

## Limits

- **Not on Modelled** (greyed out): its held vowel is a running tube, which can't be shared.
- **A lyric is per part.** Linking doesn't cover it, so words have to be typed into each section.
- No real choir recording was used: every open one is non-commercial.
- Women's tones were learned from C4 up and men's from B2; below that, altos and basses use the lowest one learned.

`tools/test_section.py` (in CI) checks size, level, width, spread and who sings what; `tools/test_clicks.py` plays sections too.
