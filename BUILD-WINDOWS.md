# Building the Windows x64 front ends

This source includes the two Windows targets exercised in the measurements in [README.windows.md](README.windows.md): `irodori-cpu-say.exe` and `irodori-cpu-worker.exe`. The worker uses the upstream JSON Lines protocol (version 4) over standard streams. The Windows worker launcher uses one lane and does not open a listening socket or install a service.

## Tested build toolchain

Clang 22.1.8 (`clang++`, GNU-style driver, MSVC ABI), Visual Studio 2022 Build Tools with the x64 C++ tools and Windows SDK, CMake and Ninja. The build uses the static MSVC runtime. Run the following from a Visual Studio x64 Developer PowerShell, in the source directory; put the local LLVM `clang++.exe` and Ninja on the command path for this session.

```powershell
cmake -S . -B build-win -G Ninja "-DCMAKE_CXX_COMPILER=clang++" "-DCMAKE_BUILD_TYPE=Release" "-DIRODORI_SAY_ONLY=ON" "-DCMAKE_CXX_FLAGS=-D_USE_MATH_DEFINES -DNOMINMAX" "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded"
cmake --build build-win -j 2
```

The historical option name `IRODORI_SAY_ONLY` selects the minimal front ends on Windows; it now builds both targets there. AVX2 kernels require AVX2, FMA, F16C and OS-enabled AVX state. This Windows port does not build AVX-512 or AVX-VNNI kernels. This procedure does not require WSL. Other toolchains and cross-builds were not validated for the reported Windows results.

## One-shot synthesis

Supply an existing compatible PDD GGUF. The measured local model is a 1,704,703,008-byte Q8_0 GGUF with SHA-256 `8653a348bd6757ffe993754422a358ce4efc863d7b125bb45053225b3071ccc6`. It is not shipped here. Windows input paths and arguments use UTF-8 internally; use an ASCII output path for the WAV.

```powershell
$Model = 'D:\models\Irodori-TTS-1.3B-PDD-4step-v5-Q8_0.gguf'
.\build-win\irodori-cpu-say.exe say $Model --voice none --seed 0 --precision int8 --steps 4 --low-memory --threads 2 --text 'ボブにゃん、テストだよ' -o out.wav
```

## Worker

```powershell
.\build-win\irodori-cpu-worker.exe worker $Model --threads 2 --precision int8 --low-memory
```

After the worker reports `ready`, give it a UTF-8 JSON line such as:

```json
{"type":"synthesize","id":"example","text":"ボブにゃん、テストだよ","voice":"none","steps":4,"seed":0}
```

It responds with base64 PCM `chunk` records and an `end` record with the effective seed. Close standard input to end the worker. Use the same local model and omit `--low-memory` for the standard-mode comparison. `--low-memory` permits stage allocations to be released and trims the Windows working set; trimming resident pages is not itself a measure of committed private memory. See [the benchmark notes](README.windows.md#windows-measurements) for timings and counters.

## Changes and provenance

This distribution retains the upstream [Apache 2.0 licence](LICENSE). The upstream baseline is `bd1a8bdd4e7283464ee7be38ef96c51d879716d3`. The port adds PDD four-step sampling with its cosine schedule and per-step output heads (no guidance), Windows file mapping and memory management, Windows CPU capability detection, and the Windows worker entry point. Model distribution and ethical conditions are separate; see [NOTICE.md](NOTICE.md).
