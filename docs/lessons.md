# Lessons: how the words were made to work

What we learned in December 2026 turning Vox's lyrics from 41 % to 97 % understood, for whoever works
on the voice next. Results are in [`speech-edges.md`](speech-edges.md) and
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

## Known faults

- **"But" and "like" end weakly.** Their final t and k are loud enough in total, but the recording's puff of air
  is most of it: above 1.5 kHz, where a t is heard, "but" is 40 dB under the vowel. The picker sets levels on total
  power; it should use each consonant's own range. `test_singing.py` lists both as KNOWN; when they are fixed it
  prints FIXED?, and they should leave its `KNOWN` set.
- **Mixed-up endings:** b/d/g, m/n and v/f. Endings alone score 57 % on the rhyme test, onsets 83 %.
- **Slow lyrics in Poly** lost a little clarity to the shorter delay (97 to 88 % of words; Legato mode 96 %).

## Working notes

- **Changing the units:** `make_speech_units.py` keeps `units_raw.pkl`, so changes to its last steps rerun in seconds
  instead of six minutes. Finding and aligning the sentences takes 20 to 60 minutes.
- **CI failures that aren't yours:** look at the other synths and at synthkit's history first. The Windows job failed for
  two weeks on a missing `unzip` that synthkit had already dealt with; Vox only needed the newer kit.
- **Updating synthkit:** keep the old `vox_render`, update, then run `compare_renders.py`.
