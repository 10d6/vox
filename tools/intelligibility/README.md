# Are the words understood?

Tests of Vox's lyrics with speech recognisers, and the first half of making the speech units. Nothing here
ships. How to read the results, and what they can't tell: [`docs/lessons.md`](../../docs/lessons.md). Results:
[`docs/speech-edges.md`](../../docs/speech-edges.md).

```
pip install numpy scipy soundfile faster-whisper onnxruntime cmudict jiwer
./fetch.sh test                                  # 1.2 GB into models/
```

| Question | Run |
|---|---|
| Are ordinary lyrics understood? **Start here** | `python3 lines.py ../../build/vox_render [old vox_render]`, also with `--step 0.25` (fast) and `--mode 2` (Legato) |
| Which consonants fail? | `python3 vox_mrt.py out/now 57 0.6 ../../build/vox_render`, then `python3 score.py out/now` (`-w` adds Whisper, slowly) |
| Which vowel is heard? | `python3 vowel_words.py ../../build/vox_render` |

- **Rhyme test** (`mrt.py`): the Modified Rhyme Test's 300 words, 50 sets of six that differ in one consonant. The
  recogniser must choose among the six: chance is 17 %.
- **Compare builds, not single numbers:** keep the old `vox_render`. Under 5 points is noise.
- **Controls** (need `pyworld` and `kokoro-onnx`): `s2s.py af_heart 220 A3` makes speech and the same speech sung;
  `hybrid.py` puts Vox's held vowel (`out/vox_A3`) into it. These led to the measured transitions.
- **Speech units:** `align.py`, after `./fetch.sh units`; steps in
  [`docs/speech-edges.md`](../../docs/speech-edges.md#making-the-units).
