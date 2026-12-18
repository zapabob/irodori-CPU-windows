# NOTICE

This repository is a Windows x64 port of [nyosegawa/irodori-cpu](https://github.com/nyosegawa/irodori-cpu)
(Apache License 2.0, see LICENSE), with support for the PDD 4-step distilled
model and a low-memory mode. Changes from upstream are described in
BUILD-WINDOWS.md.

## Model licenses and ethical restrictions

No model weights are included in this repository. The models this program
runs are distributed separately under their own licenses:

- [dena-ai/Irodori-TTS-v5-Small-PDD-4step](https://huggingface.co/dena-ai/Irodori-TTS-v5-Small-PDD-4step)
  — MIT License. A PDD-distilled version of Aratako/Irodori-TTS-v5-Small.
- [Aratako/Irodori-TTS-v5-Small](https://huggingface.co/Aratako/Irodori-TTS-v5-Small)
  — MIT License.
- [Aratako/Semantic-DACVAE-Japanese-32dim](https://huggingface.co/Aratako/Semantic-DACVAE-Japanese-32dim)
  — MIT License; fine-tuned from Meta's facebook/dacvae-watermarked
  (Apache License 2.0).
- [sbintuitions/modernbert-ja-310m](https://huggingface.co/sbintuitions/modernbert-ja-310m)
  — MIT License (source of the text/caption encoder).

The Irodori-TTS models carry ethical restrictions in addition to the MIT
License. In particular:

- Do not clone or impersonate the voice of any individual without their
  explicit consent.
- Do not generate deepfakes or synthetic speech intended to mislead others
  or spread misinformation.

Read the model cards before use.

## Haas-ja speech recognition (`listen`)

The `listen` subcommand bundles no ASR code and no model weights. It invokes
an external [speech.cpp](https://github.com/nyosegawa/speech.cpp) executable
(MIT License, Copyright (c) 2026 Sakasegawa; ggml, which speech.cpp links,
is also MIT) as `speech asr --device cpu`, with a speech.cpp-layout Haas-ja
GGUF supplied by the user. Haas-ja models (third-intelligence) are
Apache License 2.0 and are distributed separately by their authors.
The Irodori-TTS ethical restrictions above are unchanged.
