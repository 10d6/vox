# Lessons

What we learned in December 2026, for whoever works on the voice next: first turning Vox's lyrics from 41 % to 97 %
understood, then making it sound like a singer ([below](#sounding-like-a-singer)). Results are in [`speech-edges.md`](speech-edges.md) and
[`intelligibility.md`](intelligibility.md); this page is about method.

## The short version

1. **The owner's ear has been right every time.** Every fault he named was there and measurable. Look for the
   cause; don't argue from a render that looks fine.
2. **Reproduce it the way he plays.** Most faults were in playing styles the tests didn't cover.
3. **Measure before building.** Two PRs polished how loud and how bright each consonant was. One afternoon's
   rhyme test showed the words were being lost somewhere else.
4. **Ask what the test can't see.** A flattering number hid most of the faults below.

## About singing and speech

- **Consonants are movements.** Listeners recognise them from how the vowel moves in and out, more than from
  the hiss itself. Vox froze each vowel and stuck consonants on its ends: 41 % understood. The same held vowel
  with real speech's movement around it: 72 %, as good as speech turned into singing (70 %).
- **So borrow the movement, keep the tone.** Speech systems that work from a whole sentence can't be
  used live, but short recorded transitions can.
- **Speech is not a model for singing at the ends of words.** People swallow final stops, let the voice die in a
  final d ("found" ends as "fount"), and get quieter. Singers do the opposite. Taking the *most typical*
  recording gave swallowed endings: pick for what singing needs.
- **A held vowel is more exposed than a spoken one.** The schwa's textbook place is the middle of the vowel map,
  beside /er/; held, it is "err". A held /ey/ close to /i/ is "ee". Singers open both.
- **"Err" is a low third resonance** (about 2 kHz against 2.9). F1 and F2 alone don't show it.
- **Reference vowels carry an accent.** Hillenbrand's speakers are from Michigan: their "bat" is raised and their
  "hot" fronted. Check against the voice the consonants come from.
- **The consonant comes before the vowel, so live playing has a delay.** It can follow the playing pace, not go away.

## Faults, causes, and the check that now catches each

| Heard | Cause | Check |
|---|---|---|
| Endings missing in Legato, fine in Poly | a key lifted just *before* the next restarted the voice and dropped the ending; all tests had overlapping keys | `test_singing.py legato` |
| "I still don't hear the endings in the synth" | only 40 % of ordinary endings had a measured version: the tests used the words it was built for | `lines.py` (new sentences) |
| the same | a burst is one 5 ms frame, and the engine averaged between frames | `test_singing.py endings` |
| "k" far too loud, others too quiet | the level guard let go in the silence before a stop; and levels were matched on the speech, not on what Vox plays | `test_singing.py endings` |
| "the" sounds like "err" | the schwa's place on the map | `test_singing.py vowels` |
| "found" sounds like "fount" | the recording's d was whispered | `test_singing.py voiced` |
| "grace" sounds like "greece" | /ey/ too close; resonance tuning moved it further (536/2525 on the map, 466/2637 sung) | `test_singing.py vowels`, `vowel_words.py` |
| Clicks after letting go | a waiting note's fade-in ran out while it waited; a restruck voice jumped to a new envelope | `test_clicks.py` |
| Delay | endings and onsets at full length at any speed: 370 ms | `test_singing.py delay` |

Every one of these checks was run on the build that had the fault, and failed there. Do the same for new ones:
a test that has never failed proves nothing.

## Measuring

- **Speech recognisers are a good yardstick for words, used with care.**
  - Everyday sentences, transcribed freely (`lines.py`), followed what the owner heard best. Rhyme words
    (`vox_mrt.py`, `score.py`) say *which* consonants fail, but barely moved while sentences went from 39 % to
    84 %.
  - Always run a **control** through the same test: real speech, and the same speech turned into singing.
    Without it 41 % means nothing.
  - They guess real words. "Sount" is never heard, so they can't judge "sound" against it: measure the
    voicing instead. For vowels, use sets where every choice is a word ("wait, wet, wheat").
  - The frame-by-frame phone recogniser (charsiu) is a fine aligner but got 21 of 50 vowels right on real
    speech turned into singing. Don't judge vowels with it.
  - Differences under about 5 points are noise. Use two recognisers, and new sentences, not the ones tuned on.
- **Look at a spectrogram early** (`plot_words.py`), next to real speech. The frozen formants and missing
  gaps were obvious at once.
- **Measure what is played, not what is stored.** The table said −12 dB for a burst that came out at −27.
- **Measure resonances at a low note** (A2): at higher ones the harmonics are too far apart.
- **Test your instrument.** The first vowel grid had ripples counted as resonances (cut off too soon), and the
  first click detector flagged ordinary voice pulses. Both looked convincing.
- **Split a fault in half.** Vox's vowel in speech's movement, and speech's vowel as the control, showed in one run
  which half to fix.
- **Set the target before looking.** The 60 proof words and the 65 % pass mark were fixed first, and the
  source recordings avoid the test's words where they can.
- **A fault in the synth but not in renders:** `record_page.cjs` plays the real page and records it.
- **A change that shouldn't be heard:** `compare_renders.py` says whether it's bit for bit the same.

## Theories that were wrong

Worth knowing so they aren't tried again: consonant level alone (+12 dB changed nothing), consonant length
alone (48 %), synthkit cutting off final stops (none of 111 was cut), reverb hiding endings (the default has none),
and better rules without speech (49 to 54 % in a short try; good rule-based speech exists, after years of tuning).

## Sounding like a singer

The second half of December: the singer voices, slurs, techniques and settings.

**What worked**

- **Learn a rule from real singers, and play it with Vox's own source.** A vowel's spectrum as a function of pitch and
  loudness was "a huge improvement"; tuning the tract by hand hadn't come close.
- **Put the synth through the singer's own notes** (`measure_slurs.py`). "Slurs sound wrong" became four numbers, and each
  had a fix.
- **Little and correlated beats large and random.** The owner liked vowel movement at 0.2 and no higher.

**What didn't**

| Tried | Result |
|---|---|
| A large neural singer's (SoulX-Singer) pitch and loudness curves on Vox | worse than Vox alone, to the owner. The curves belong to that voice |
| Its lyrics as a target | on hold with the rest of the lyrics |
| A real singer's spectra replayed frame by frame | a wah-wah: they pulse with *her* vibrato, not Vox's |
| Vox's level and movement on real partials | less real than either |
| Slow settling of the vowel after a consonant | measurable, inaudible |
| Matching colour up to 4.5 kHz and calling it done | the owner heard the missing top at once. Look to 16 kHz |
| Dividing the source out by frequency | boomy low notes: it goes by harmonic number |
| Register as a tilt on the singers | a second Brightness (0.89 the same) |

**Faults, and what each one teaches**

| Heard or found | Cause | Check |
|---|---|---|
| "I can't hear the articulation settings" | he was right: silence for breath, soft starts over hard ones, settings with no path to the new voices. **A new kind of voice needs every setting tried on it** | `test_settings.py` |
| Clicky attacks, three times | (1) snapping back in the last note's fade, (2) the envelope multiplied in twice, (3) a blank first frame | `test_clicks.py` |
| A burst 10 dB over the note on a slur | a shape used before it was measured | `test_clicks.py` |

- **Look for the blank frame.** Three faults were something running on from a state nobody had set yet. When a layer
  switches on in mid-note, ask what each "previous" value holds.
- **A soft start hides faults.** They came out when the attack was made hard. Test at the extremes.
- **A setting that changes the sound isn't one that works.** Onset passed an "is it different?" test by going silent.
  Test for what the label promises.
- **A test that fails now and then has found something.** One click in 480 notes was the tip of a burst in every build.
- **Pitch trackers jump an octave** at soft starts. "14 semitones low" was 2. Leave those readings out.
- **Look at a clip's peak before sending it** (`make_clips.py` prints it). A render at three times its neighbours' level was a fault.
- **Measure overlap before adding a control** (`setting_overlap.py`).

## Known faults

- **"But" and "like" end weakly.** Their final t and k are loud enough in total, but the recording's puff of air
  is most of it: above 1.5 kHz, where a t is heard, "but" is 40 dB under the vowel. The picker sets levels on total
  power; it should use each consonant's own range. `test_singing.py` lists both as KNOWN; when they are fixed it
  prints FIXED?, and they should leave its `KNOWN` set.
- **Mixed-up endings:** b/d/g, m/n and v/f. Endings alone score 57 % on the rhyme test, onsets 83 %.
- **Slow lyrics in Poly** lost a little clarity to the shorter delay (97 to 88 % of words; Legato mode 96 %).

## Working notes

- **Read the whole output and the exit code.** A failing click test went to CI because only its last lines were looked at.
- **The macOS job is often cancelled while it waits for a machine.** That isn't a failure: rerun it
  (`gh api -X POST repos/10d6/vox/actions/runs/<id>/rerun-failed-jobs`), more than once if need be.
- **`--check` warns that one of its 25 random patches peaks over +12 dB.** New parameters change which patches it draws. It has
  been there since the scoop settings.
- **Changing the units:** `make_speech_units.py` keeps `units_raw.pkl`, so changes to its last steps rerun in seconds
  instead of six minutes. Finding and aligning the sentences takes 20 to 60 minutes.
- **CI failures that aren't yours:** look at the other synths and at synthkit's history first. The Windows job failed for
  two weeks on a missing `unzip` that synthkit had already dealt with; Vox only needed the newer kit.
- **Updating synthkit:** keep the old `vox_render`, update, then run `compare_renders.py`.
