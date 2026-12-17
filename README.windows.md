# irodori-cpu for Windows

A Windows x64 port of [nyosegawa/irodori-cpu](https://github.com/nyosegawa/irodori-cpu),
with support for the Irodori-TTS PDD four-step model. It offers a one-shot
synthesiser and a persistent worker over standard input and output. No GPU,
server, model downloader or persistent service is required by the Windows
front ends.

## Windows measurements

A local Windows x64 AVX2 test used one 2.56-second utterance, no reference
voice, seed 0, int8, four steps, two threads and one worker lane. Each mode
ran in a separate worker process. Latencies are medians of three warm
requests per mode, excluding the first request.

| Worker metric | Standard | Low memory |
| --- | ---: | ---: |
| Private memory 1 s after ready | 735.7 MiB | 15.7 MiB |
| Private memory 1 s after synthesis, warm median | 779.5 MiB | 17.7 MiB |
| Peak working set over the worker lifetime | 1,720.6 MiB | 807.7 MiB |
| Time to first PCM, warm median | 1.413 s | 2.409 s |
| Time to completion, warm median | 2.235 s | 3.277 s |

Peak resident memory fell by about 53%. Decoded PCM was byte-identical
across all eight worker requests, including the two warm-ups. These are
workload-specific Windows measurements; private memory and working set are
distinct counters, and neither should be presented as the equivalent of
Linux RSS. The equality check compares the two Windows modes on this
fixture, not different operating systems or all voices.

## Muse VM measurement

On 17 December 2026 the PDD four-step model, quantised locally to a Q8_0
GGUF, was measured on the Muse VM with no GPU, two CPU threads,
`--low-memory` and int8. One utterance of 7.72 seconds of speech took
1.016 seconds in the sampling stage. The whole one-shot command, model
loading included, took about 7.7 seconds, so the one-second figure is the
sampling stage alone and not the end-to-end latency.

See [BUILD-WINDOWS.md](BUILD-WINDOWS.md) for the build and invocation. No
model weights are included. Use a compatible local PDD GGUF prepared
separately; a link to a model card is not a link to the measured GGUF.

## Platforms

Windows x64, Linux (x64 and arm64) and macOS (arm64) are supported. The
PDD four-step support and the low-memory mode are in the shared source, so
every platform has them; the Windows front ends are say-only and a resident
worker, whilst Linux and macOS build the full `irodori-cpu` command.

- Windows: [BUILD-WINDOWS.md](BUILD-WINDOWS.md)
- Linux: [BUILD-LINUX.md](BUILD-LINUX.md)
- macOS: [BUILD-MACOS.md](BUILD-MACOS.md)

GitHub Actions builds the Linux x64, Linux arm64 and macOS arm64 archives
on every push and runs the model-free checks on each. The Linux build was
also built and measured on the Muse VM on 17 December 2026 (above); its
output for the measured utterance was byte-identical to the earlier Linux
binary's. No Mac was at hand, so macOS synthesis is unmeasured and the CI
build is its verification.

## Licensing

The code retains the upstream Apache License 2.0; see [LICENSE](LICENSE).
The models are distributed separately under their own terms. The MIT terms
and accompanying ethical restrictions, including consent for voice
imitation and prohibitions on impersonation or misleading deepfakes, are
described in [NOTICE.md](NOTICE.md) and the respective model cards.
