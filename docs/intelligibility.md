# Can you hear the words? (direction review, 22 December 2026)

After M3b the owner still couldn't hear most consonants. This page measures that, finds where
the words are lost, and proposes what to do instead of M3c as planned. **Status: the owner chose
this direction; step 1 passed the test (68 % / 87 %): [speech-edges.md](speech-edges.md).**

## Result

300 rhyme-test words sung on A3, six choices each, chance 17 % ([tools](../tools/intelligibility/)).

| | wav2vec2 | Whisper |
|---|---|---|
| Speech (Kokoro), spoken | 87 % | 90 % |
| The same speech turned into singing (WORLD: vowel held, pitch set) | 76 % | 86 % |
| **Vox's held vowel with the speech's movement around it** (0.9 s notes) | **72 %** | **84 %** |
| Its control: the same without Vox's vowel (0.9 s) | 70 % | – |
| Vox + scratch rules: closures, bursts, slower transitions, dark /l/ | 49 % | 54 % |
| **Vox today** (0.6 s; 37 % at 0.9 s) | **41 %** | **38 %** |

- **Settings don't fix it** (wav2vec2): consonant level +12 dB 41 %, consonants twice as long 48 %,
  no vibrato, variation, ring or tuning 41 %, a man's tract at A2 40 %, A4 34 %.
- **Finished consonants fail too:** the M3b fricatives score 41 %, so M3c's bursts alone won't
  close the gap.
- **The speech version survives singing:** 74–79 % at A2, A3 and A4, with a longer tract, and with a
  darker or brighter spectrum.

## Why

Vox holds one tract shape per phoneme and moves between them in 12–30 ms. In speech the formants
move for much of the syllable, and those movements carry much of a consonant's identity.
M3a/M3b calibrated each sound held still (its level and spectrum), which is not where the words are
lost. Vox's held vowel is fine: putting it into the speech version costs nothing.

## Proposal: speech for the movement, Vox for the tone

- **Keep** the source, pitch, vibrato, legato, dynamics, registers, vowels, ring/twang/tuning,
  the lyrics panel and the syllable scheduler.
- **Replace** the per-phoneme gestures in onsets and codas with a table of measured transitions:
  short sequences of spectral envelope and noisiness for each consonant-vowel, vowel-consonant and
  cluster, from one speaker, driven by Vox's source, crossfading to the tract for the held vowel.
- **Not** a neural singer: those work from a score, while a key press gives no look-ahead.

Steps, each with a pass mark on this test:

1. **Engine proof.** Vox's real source (not WORLD's) through measured transitions for about 60 words,
   in C++. Pass: ≥ 65 % (wav2vec2) and the owner prefers it by ear. Otherwise stop.
2. **Inventory.** All English transitions from one CC BY speaker (Hi-Fi TTS, chosen by the owner).
3. **Fit to the singer.** Formant scaling for tract length; brightness and Rd acting on
   transitions; high notes.
4. **Timing.** Consonants before the beat for sequenced playback (M3c's other half).

## Limits of this evidence

- Recognisers stand in for listeners and were trained on speech, which favours speech-like sound.
  The ranking matters, not the exact figures; the owner's ear decides.
- The hybrid was made offline with WORLD, which resynthesised Vox's vowel. Vox's own source driving
  the measured envelopes was tested afterwards, in step 1.
- The scratch rules were a short attempt, not the best rules can do. Rule-based speech has been made
  intelligible, with long hand-tuning.
- One speech voice. One voice's movements on other tract sizes were tested only by scaling.
- /l r w/ and nasals next to vowels need the transition to end where the tract's vowel starts, or
  the join will be audible.

## Data and licence

Kokoro was used for this test only; none of its output is in the repo or should ship until its
training data's terms are checked. For the inventory: Hi-Fi TTS (44.1 kHz, CC BY 4.0, at least 17 h
per speaker) adds an attribution duty like VocalSet's, and measured envelopes are an adaptation of the
recordings. The owner's own recording would add no conditions.

## Found on the way

synthkit frees a released voice after 50 ms of silence, so a final stop's closure (typically 35–60 ms,
longer when sung) can end the note before its burst. Any version of final stops must handle this.
