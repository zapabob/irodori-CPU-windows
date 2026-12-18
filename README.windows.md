# irodori-cpu for Windows

A Windows x64 port of [nyosegawa/irodori-cpu](https://github.com/nyosegawa/irodori-cpu),
with support for the PDD four-step distilled model and a low-memory mode.

## What this is

irodori-cpu runs the Japanese text-to-speech model Irodori-TTS on an ordinary
CPU, without a GPU. This fork carries that work to Windows, and adds two
things of its own:

- Support for [dena-ai/Irodori-TTS-v5-Small-PDD-4step](https://huggingface.co/dena-ai/Irodori-TTS-v5-Small-PDD-4step),
  which produces speech in four sampling steps.
- A low-memory mode (`--low-memory`) which keeps the resident worker small.
  Measured on Windows: peak physical memory fell from about 1,720 MiB to
  about 808 MiB, and the idle worker from 735.7 MiB to 15.7 MiB, with
  byte-identical output.

Build instructions are in [BUILD-WINDOWS.md](BUILD-WINDOWS.md). No model
weights are included in this repository; obtain them from the model pages
listed in [NOTICE.md](NOTICE.md).

## Licensing

The code is licensed under the Apache License 2.0, as upstream; see
[LICENSE](LICENSE). The models are distributed separately under the MIT
License and carry ethical restrictions — in particular, one must not clone
or impersonate any individual's voice without explicit consent, nor produce
deepfakes or synthetic speech intended to mislead. The full particulars are
set out in [NOTICE.md](NOTICE.md). Kindly read the model cards before use.

## Haas-ja STT (`listen`, external speech.cpp)

`irodori-cpu-say listen MODEL.gguf INPUT.wav [--speech-exe PATH] [--threads N]`
transcribes Japanese speech on the CPU by invoking an external speech.cpp
executable (`speech asr --device cpu`); MODEL is a speech.cpp-layout Haas-ja
GGUF. No ASR code or weights are bundled (speech.cpp/ggml: MIT,
Haas-ja: Apache-2.0; see NOTICE.md). The executable defaults to
`$IRODORI_SPEECH_EXE`, else `speech.exe` on PATH. This is an interface-only
integration: a native FastConformer port inside this binary is not included.
