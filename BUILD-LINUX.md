# Linux build

The Linux build is the full `irodori-cpu` command: `say`, `worker`, `serve`,
`options`, `pull`, `voice` and `update`. It carries the same PDD four-step
support and low-memory mode as the Windows build.

## Requirements

- A C++17 compiler (GCC 11 or later, or Clang), CMake 3.20 or later, and
  the usual build tools. On Debian or Ubuntu: `sudo apt install build-essential cmake`.
- x86_64 or arm64. On x86_64 the kernel sets are chosen by the CPU at start:
  AMX, AVX-512 (with VNNI and BF16 where present), AVX-VNNI, AVX2, or the
  plain kernels. On arm64: SME, i8mm, dotprod, NEON, or plain.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
# -> build/irodori-cpu
```

For a binary that needs no libstdc++ or libgcc beside it (as the release
archives are built), add `-DIRODORI_STATIC_RUNTIME=ON`. It still needs the
glibc it was built against, or later.

A say-only binary, as on Windows, is available with `-DIRODORI_SAY_ONLY=ON`
and is called `irodori-cpu-say`.

## Run

No model weights are included. Obtain the PDD model from
[dena-ai/Irodori-TTS-v5-Small-PDD-4step](https://huggingface.co/dena-ai/Irodori-TTS-v5-Small-PDD-4step)
and convert it to GGUF as described in [README.windows.md](README.windows.md),
or use the MF and v5-Small files that `irodori-cpu pull` fetches.

```sh
./build/irodori-cpu say Irodori-TTS-1.3B-PDD-4step-v5-Q8_0.gguf \
  --voice none --seed 0 --precision int8 --steps 4 --low-memory --threads 2 \
  --text "テストだよ" -o out.wav
```

## Measurement (Muse VM, 17 December 2026)

Built from this source on the Muse VM (Ubuntu 24.04, GCC 13.3, CMake 3.28)
and run with the PDD Q8_0 GGUF, two threads, `--low-memory`, int8. Its output for the
measured utterance was byte-identical to the earlier Linux binary's, and
`kernels-check` passed. The figures from that run are recorded in
[README.windows.md](README.windows.md#claude-vm-measurement).

Licensing and the models' ethical restrictions are set out in
[NOTICE.md](NOTICE.md). Kindly read the model cards before use.
