#!/usr/bin/env bash
# Times Irodori-TTS v5-Small-MF (F16) at its 4 steps on the CPU on 20 fixed sentences with speech.cpp 3df264c (0.16.0)
# built for this CPU (-march=native), through its worker, one sentence after another (bench/worker-bench.py), in the
# voice of a reference recording. Everything goes under $W, which survives a VM replacement; running the script again
# continues from what is already there. muse-worker.sh then times irodori-cpu on the same sentences and voice.
set -euo pipefail

W=${W:-/home/hatch/workspace/irodori-cpu-bench}
COMMIT=3df264c
MODEL=irodori-tts-v5-mf:f16
BENCH=$(cd "$(dirname "$0")" && pwd)
R=$W/results
mkdir -p "$W" "$R"
cd "$W"

{
  echo "date: $(date -Is)"
  echo "boot: $(uptime -s)"
  echo "kernel: $(uname -r)"
  echo "nproc: $(nproc)"
  lscpu
  echo "flags: $(grep -m1 '^flags' /proc/cpuinfo)"
  head -5 /proc/meminfo
  echo "gcc: $(c++ --version 2>/dev/null | head -1 || echo none)"
  echo "cmake: $(cmake --version 2>/dev/null | head -1 || echo none)"
} > "$R/env.txt"

for tool in git cmake c++ make python3; do
  command -v "$tool" >/dev/null || { echo "missing: $tool" | tee "$R/error.txt"; exit 1; }
done

if [ ! -d speech.cpp/.git ]; then
  git clone -q https://github.com/nyosegawa/speech.cpp.git
fi
cd speech.cpp
git fetch -q origin
git checkout -q "$COMMIT"
git submodule update --init --depth 1
cmake -B build -DCMAKE_BUILD_TYPE=Release -DGGML_NATIVE=ON -DGGML_OPENMP=OFF > "$R/cmake.txt" 2>&1
cmake --build build -j4 --target speech-cli > "$R/build.txt" 2>&1
echo "speech.cpp: $(git rev-parse --short HEAD), ggml: $(git submodule status ggml)" >> "$R/env.txt"

./build/speech pull "$MODEL" > /dev/null 2> "$R/pull.txt"
if [ ! -f ref.wav ]; then
  ./build/speech tts "$MODEL" --voice none --device cpu --seed 3 -o ref.wav \
    "こんにちは。今日は、新しい声のための参照の音声を録音しています。少しゆっくり、はっきりと話してみますね。" > "$R/ref.txt" 2>&1
fi
echo "ref.wav sha256: $(sha256sum ref.wav | cut -d' ' -f1)" >> "$R/env.txt"
cd "$W"
[ -f ref.voice.gguf ] || speech.cpp/build/speech voice "$MODEL" speech.cpp/ref.wav ref.voice.gguf > "$R/voice.txt" 2>&1

# Twenty fixed sentences of news, stories and talk, written by an LLM and under CC0 1.0.
cat > "$W/texts.txt" <<'EOF'
市内の動物病院によりますと、夏場は暑さで体調を崩して運ばれるペットが増えるため、散歩は早朝か、暗くなってからの涼しい時間に行い、こまめに水を飲ませてほしいということです。
雪山のふもとの村では、春が来るまで、だれも山に入らない決まりだった。
スーパーの冷凍食品売り場で、手軽な一人分の商品の売り上げが伸びています。
ある研究所が、月の砂を使ってレンガを作る実験に成功したと発表しました。
来週の図書委員会は、午後4時から図書室で行います。
父は、休みの日になると、居間のテーブルいっぱいに大きな地図を広げて、まだ一度も訪れたことのない遠くの町への日帰り旅行の計画を、楽しそうに一人で立てています。
洗濯ネットは、目の細かいものを選ぶと、ボタンや飾りが引っかかりにくい。
夕立のあと、校庭の水たまりに青い空が映っていた。
今年の新茶は香りがよく、出来も上々だということです。
夜の時間帯にスマートフォンを長く使う子どもが増えているとして、市の教育委員会は、家庭で使う時間のルールを話し合ってもらうためのパンフレットを、市内のすべての小学校に配りました。
地下鉄の車両は、夜のうちに地上の車庫まで運ばれて、点検を受けることもある。
次の休みは、絶対に、家でのんびりするんだ。
「ほら、もうすぐ港が見えるよ」と、船長は少年の肩をたたいた。
母さん、レタスの苗、もう少しすきまをあけて植えたほうがいいよ。
県内のガソリンの平均価格が、3週続けて値上がりしました。
ある日、町いちばんの時計職人のもとに、針の動かない古い懐中時計が持ち込まれました。
段ボールは、ひもで十字にしばって、資源ごみの日に出す。
昼休み、図書室で外国の絵本を開いてみたら、文字は読めないのに、絵だけでなんとなく話が分かった。
金魚鉢の水が、少し濁ってきた。
祭りの笛がやんだ。
EOF

if [ ! -s "$R/speech-worker.jsonl" ]; then
  python3 "$BENCH/timed.py" "$R/speech-worker" -- python3 "$BENCH/worker-bench.py" texts.txt -- \
    speech.cpp/build/speech worker "$MODEL" --device cpu --add-voice v=ref.voice.gguf > "$R/speech-worker.txt"
fi
{ tail -1 "$R/speech-worker.jsonl"; cat "$R/speech-worker.txt"; } | tee "$R/summary.txt"
echo done
