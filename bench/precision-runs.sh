#!/usr/bin/env bash
# Times each precision on the 20 sentences and voice file of speechcpp-baseline.sh, which must have run first in $W:
# v5-Small-MF at 4 steps and v5-Small at 40 and 16, with 4 threads and under CPUQuota=150% with 2; f32 and bf16 on the
# F16 files, int8 on the Q8_0 files speech.cpp fetches by default. Then the CER of each precision and model on
# speech-bench's sentences ($PROMPTS, its prompts/speak-ja-JP.json), heard by qwen3-asr-1.7b. Running it again
# continues.
set -euo pipefail

W=${W:-$HOME/v5bench}
T=$(cd "$(dirname "$0")/.." && pwd)
R=$W/results-precision
PROMPTS=${PROMPTS:-$W/speak-ja-JP.json}
mkdir -p "$R"
cd "$W"
# speech.cpp's command, which hears the speech for the CER (bench/cer.py).
SPEECH=$W/speech.cpp/build/speech
export SPEECH
model() {  # precision, model name
  if [ "$1" = int8 ]; then "$T/build/irodori-cpu" pull "$2"; else "$T/build/irodori-cpu" pull "$2:f16"; fi
}
bench() {  # name, then the worker's command
  local name=$1; shift
  [ -s "$R/$name.jsonl" ] && return
  python3 "$T/bench/timed.py" "$R/$name" -- python3 "$T/bench/worker-bench.py" texts.txt -- "$@" > "$R/$name.txt"
}
quota() {  # name, then the worker's command, under CPUQuota=150%
  local name=$1; shift
  [ -s "$R/$name.jsonl" ] && return
  sudo systemctl reset-failed quota.scope 2>/dev/null || true
  sudo systemd-run --scope --quiet --unit=quota -p CPUQuota=150% --uid="$(id -u)" --gid="$(id -g)" env HOME="$HOME" \
    python3 "$T/bench/timed.py" "$R/$name" -- python3 "$T/bench/worker-bench.py" texts.txt -- "$@" > "$R/$name.txt"
}
for p in f32 bf16 int8; do
  MF=$(model $p irodori-tts-v5-mf)
  V5=$(model $p irodori-tts-v5)
  run() {  # the worker's command on a model file at this precision
    echo "$T/build/irodori-cpu" worker "$1" --precision "$p" --add-voice v=ref.voice.gguf
  }
  bench "$p-mf-t4-s4" $(run "$MF") --threads 4 --steps 4
  bench "$p-t4-s40" $(run "$V5") --threads 4 --steps 40
  bench "$p-t4-s16" $(run "$V5") --threads 4 --steps 16
  quota "$p-mf-q2-s4" $(run "$MF") --threads 2 --steps 4
  quota "$p-q2-s40" $(run "$V5") --threads 2 --steps 40
  quota "$p-q2-s16" $(run "$V5") --threads 2 --steps 16
  for m in mf v5; do
    [ -s "$R/cer-$p-$m.txt" ] && continue
    file=$MF; [ $m = v5 ] && file=$V5
    python3 "$T/bench/cer.py" "$PROMPTS" "$R/cer-$p-$m" -- $(run "$file") --threads 4 > "$R/cer-$p-$m.txt"
  done
done
{
  echo "irodori-cpu $(git -C "$T" rev-parse --short HEAD 2>/dev/null || cat "$T/COMMIT" 2>/dev/null || echo unknown), boot $(uptime -s)"
  for p in f32 bf16 int8; do
    for n in mf-t4-s4 t4-s40 t4-s16 mf-q2-s4 q2-s40 q2-s16; do
      echo "$p-$n: $(tail -1 "$R/$p-$n.jsonl" | python3 -c 'import json,sys; d=json.load(sys.stdin); print("rtfx", d["rtfx"])') | $(grep -v '^exit' "$R/$p-$n.txt" | tr '\n' ' ')"
    done
    for m in mf v5; do echo "$p cer $m: $(tail -1 "$R/cer-$p-$m.txt")"; done
  done
} | tee "$R/summary.txt"
