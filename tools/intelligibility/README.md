# Intelligibility test

A closed-set rhyme test (the Modified Rhyme Test's 300 words: 50 sets of six that differ in one
consonant), scored by two speech recognisers that must choose among the six. Chance is 17 %.
Findings: [`docs/intelligibility.md`](../../docs/intelligibility.md). Nothing here ships.

```
pip install soundfile scipy pyworld kokoro-onnx onnxruntime faster-whisper cmudict
# models/: kokoro-v1.0.onnx + voices-v1.0.bin (kokoro-onnx releases), wav2vec2/{model.onnx,vocab.json}
# (Xenova/wav2vec2-base-960h), whisper-base.en/ (Systran/faster-whisper-base.en)
python3 vox_mrt.py out/vox_A3 57 0.6 ../../build/vox_render [param=value ...]   # note, seconds
python3 s2s.py af_heart 220 A3      # out/speech_A3 (spoken), out/sung_A3 (the speech, sung)
python3 hybrid.py                   # out/sung_h9, out/hybrid_h9
python3 score.py [-w] out/vox_A3 out/sung_A3
```
