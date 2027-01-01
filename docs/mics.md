# Microphones, the stage and a voice's own reverb

A pair of microphones in front of the singers, and a place on stage for each section. Code: `src/dsp/stage.h`. After
String Model's mic placement (its `docs/MODEL.md`, *Output*), with a stage added, because a choir is spread out.

## Using it

- **Mics** is a switch. Off (the default), Vox sounds exactly as it did before there were any.
- **Distance needs a room.** The voice falls with distance and the room doesn't: that balance is most of what depth is. Use
  the kit's shared Room (*FX*, in the bar at the top) or the voice's own Reverb. Without either, distance only changes tone
  and width.
- **In a choir, link the mic controls** and leave *Left-right* and *Back* to each voice: one pair of mics, four places.
  The multis *Choir: Conductor* (1.8 m), *Hall seat* (8 m) and *Nave* (14 m, Cathedral) are set up so.
- *Width* (Section) is in metres with the mics on: 1 is a section 5 m wide. Leave a voice's *Pan* in the middle.

## A voice's own reverb

*Reverb* (off by default) is the kit's `dsp::Reverb` for one voice: Amount, Space, Decay, Pre-delay, Damping.

- **Beside the Room, not through it.** With the shared Room on as well, both are heard, and the Room hears the voice without its
  reverb. The kit's guide suggests a synth rests its own room while the shared one is on; here that would make the switch do
  nothing in every choir. To have only the voice's own, press *Own FX* on it or turn its *Send* down.
- **With Mics on** it behaves like the Room: it hears the singers from all round, and distance moves the balance.
- 25 % is as loud as the Room at its usual level (-6 dB); measured within 1 dB for each space.
- Cost: about 3 MB a voice whether on or not (the kit makes every space ready at the start), and no processor time while off.

## What is modelled

| | How |
|---|---|
| **Tone by direction** | a voice's measured level round the head, in octaves from 250 Hz to 16 kHz, as a bank of bells: bright in front, 6 to 10 dB duller beside, 15 to 20 behind |
| **Distance** | 1/r for every mouth and every section, so near mics pick out whoever is close |
| **Level** | turned back up as an engineer would, by the front row's distance: loudness stays within about 2 dB and the balance moves. Sections further back stay quieter |
| **Stereo** | a near-coincident pair (two cardioids, 110 degrees and 17 cm apart): places become angles, so near is wide and far is narrow |
| **Time** | further back is later (3 ms a metre); the gap before the room's first reflections closes as the mics move away |
| **The room** | hears the singers averaged all round, which is duller than in front (5 dB from 4 kHz up) |
| **Air** | 0.1 dB a metre at 8 kHz |

At 3 m the room is as loud against the voice as with the mics off. The direction data is **speech, averaged over
twelve people** (Hopkins, Graetzer & Seiffert 2026, CC BY 4.0, credited in `NOTICE.md`). Opera singers are reported to beam more than
the standard talking dummy, but without numbers to use. Places between measured directions are interpolated.

Not modelled: the floor's reflection, singers shading each other, the close-mic bass boost (small beyond 0.4 m), other mic types.
The delay of the mics themselves is left out, so far mics don't play late.

The mics cost under 1 % of a core for each part, nothing while it's silent or off.

`tools/test_mics.py` (in CI) checks all of this from renders; `--room` measures the constants in `kRoomPower`.
