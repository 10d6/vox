#!/usr/bin/env bash
# Downloads what the tools here need into ./models and ./hf (never committed).
#   ./fetch.sh test    recognisers and Kokoro: about 1.2 GB
#   ./fetch.sh units   the aligner and 1.9 GB of Hi-Fi TTS speaker 8051, for making the speech units
# Everything comes from Hugging Face and GitHub releases: openslr.org, the dataset's own home, isn't
# reachable from every workspace.
set -euo pipefail
cd "$(dirname "$0")"
HF=https://huggingface.co
get() { mkdir -p "$(dirname "$2")"; [ -s "$2" ] || curl -fsSL -o "$2" "$1"; }
case "${1:-}" in
  test)
    for f in kokoro-v1.0.onnx voices-v1.0.bin; do
      get "https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0/$f" "models/$f"; done
    get $HF/Xenova/wav2vec2-base-960h/resolve/main/onnx/model.onnx models/wav2vec2/model.onnx
    get $HF/Xenova/wav2vec2-base-960h/resolve/main/vocab.json models/wav2vec2/vocab.json
    for m in small.en base.en; do for f in config.json model.bin tokenizer.json vocabulary.txt; do
      get "$HF/Systran/faster-whisper-$m/resolve/main/$f" "models/whisper-$m/$f"; done; done ;;
  units)
    for f in config.json pytorch_model.bin; do get "$HF/charsiu/en_w2v2_fc_10ms/resolve/main/$f" "models/charsiu/$f"; done
    # speaker 8051 is in these files of the train.other split (the names carry a hash, so look them up)
    list=$(curl -fsSL "$HF/api/datasets/MikhailT/hifi-tts/tree/main/data" | grep -o 'data/train.other-[^"]*parquet')
    for n in 40 42 44 46; do get "$HF/datasets/MikhailT/hifi-tts/resolve/main/$(grep "other-000$n" <<< "$list")" "hf/s$n.parquet"; done ;;
  *) sed -n 2,7p "$0"; exit 1 ;;
esac
