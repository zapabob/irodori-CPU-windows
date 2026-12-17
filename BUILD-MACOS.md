# macOS build

The macOS build is the full `irodori-cpu` command: `say`, `worker`, `serve`,
`options`, `pull`, `voice` and `update`. It carries the same PDD four-step
support and low-memory mode as the Windows build.

## Requirements

- Xcode Command Line Tools (`xcode-select --install`) and CMake 3.20 or
  later (`brew install cmake`).
- Apple silicon (arm64) is the tested target. The kernel sets are chosen by
  the CPU at start: SME (M4 and later, where the compiler knows SME2), i8mm
  (M2 and later), dotprod (M1), NEON, or the plain kernels. Intel Macs build
  through the x86_64 kernel sets but are not covered by CI.

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build -j
# -> build/irodori-cpu
```

The deployment target above is what CI uses, so the binary runs on macOS 11
and later and needs no library but the system's libc++ and libSystem.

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

## Verification status

There is no Mac at hand for a local measurement, so no macOS speed or
memory figure is claimed here. The GitHub Actions workflow
(`.github/workflows/build.yml`) builds the macOS arm64 archive on a
macos-15 runner on every push, runs `kernels-check`, `signature-check` and
`update-check`, and checks that the binary needs macOS 11.0 and no library
but the system's. Treat a green run of that workflow as the macOS build
verification; synthesis on a real Mac remains unmeasured.

Licensing and the models' ethical restrictions are set out in
[NOTICE.md](NOTICE.md). Kindly read the model cards before use.
