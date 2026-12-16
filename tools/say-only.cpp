// Minimal say-only front end (1216-PDD-WIN): no serve/worker/pull/update/voice,
// so no sockets, subprocesses, flock or model downloading are linked in.
// MODEL must be a local .gguf path. On Windows wmain keeps --text and paths
// in UTF-8 internally regardless of the console code page.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "error.h"
#include "gguf.h"
#include "options.h"
#include "parallel.h"
#include "speaking.h"
#include "synthesizer.h"
#include "wav.h"

namespace {

const char * kUsage =
    "usage: irodori-cpu-say say MODEL.gguf --text TEXT -o OUT.wav [options]\n"
    "  --voice FILE|none        voice .gguf (default: none, the default voice)\n"
    "  --original-audio FILE    preceding WAVE to continue (with --original-text)\n"
    "  --low-memory             build each stage when it runs and free it after\n"
    "  --threads N              worker threads (bench condition: 2)\n"
    "  --precision P            f32|bf16|int8[,PART=P]... (default int8)\n"
    "  --seed N and the model's other request options as --name value\n"
    "  --version\n";

int run(const std::vector<std::string> & args) {
    if (args.size() >= 2 && (args[1] == "--version" || args[1] == "version")) {
        std::printf("irodori-cpu-say (say-only, PDD)\n");
        return 0;
    }
    if (args.size() < 3 || args[1] != "say") {
        std::fputs(kUsage, args.size() >= 2 && (args[1] == "--help" || args[1] == "-h") ? stdout : stderr);
        return args.size() >= 2 && (args[1] == "--help" || args[1] == "-h") ? 0 : 2;
    }
    const std::string model_path = args[2];
    std::string text, out, voice, original_audio;
    bool low_memory = false;
    int threads_arg = 0;
    irodori::Precisions precision{irodori::Precision::Int8, irodori::Precision::Int8, irodori::Precision::F32};
    std::vector<std::pair<std::string, std::string>> flags;
    for (size_t i = 3; i < args.size(); i++) {
        std::string a = args[i], inline_value;
        bool has_inline = false;
        if (const size_t eq = a.find('='); a.rfind("--", 0) == 0 && eq != std::string::npos) {
            inline_value = a.substr(eq + 1);
            a = a.substr(0, eq);
            has_inline = true;
        }
        auto value = [&]() -> std::string {
            if (has_inline) return inline_value;
            if (i + 1 >= args.size()) throw std::runtime_error(a + " needs a value");
            return args[++i];
        };
        if (a == "--text") text = value();
        else if (a == "-o") out = value();
        else if (a == "--voice") voice = value();
        else if (a == "--original-audio") original_audio = value();
        else if (a == "--threads") threads_arg = std::stoi(value());
        else if (a == "--precision") precision = irodori::parse_precisions(value());
        else if (a == "--low-memory") {
            if (has_inline) throw std::runtime_error("--low-memory takes no value");
            low_memory = true;
        } else if (a.rfind("--", 0) == 0) {
            std::string name = a.substr(2);
            std::replace(name.begin(), name.end(), '-', '_');
            const bool next_is_value = has_inline || (i + 1 < args.size() && args[i + 1].rfind("--", 0) != 0);
            flags.push_back({name, next_is_value ? value() : ""});
        } else {
            throw std::runtime_error("unknown argument " + a);
        }
    }
    if (text.empty() || out.empty()) throw std::runtime_error("say needs --text and -o");
    if (low_memory) irodori::configure_low_memory_allocator();
    if (threads_arg > 0) irodori::set_threads(threads_arg);
    const char * why = nullptr;
    const irodori::Kernels kernels = irodori::select_kernels(precision, &why);
    std::fprintf(stderr, "kernels: %s (%s), %s, %d threads (%s)%s\n", kernels.name, why,
                 irodori::precisions_name(precision).c_str(), irodori::threads(), irodori::threads_reason().c_str(),
                 low_memory ? ", low-memory" : "");
    const irodori::Gguf model(model_path);
    irodori::Synthesizer synth(model, kernels, precision, low_memory);
    const irodori::Options options(model, synth);
    irodori::Values values;
    for (const auto & [name, flag_text] : flags) {
        if (!options.known(name)) throw std::runtime_error("no option --" + name);
        const irodori::JsonScalar v =
            flag_text.empty() && options.boolean(name) ? irodori::JsonScalar(true) : options.parse(name, flag_text);
        options.check(name, v);
        values[name] = v;
    }
    const bool none = voice.empty() || voice == "none";
    const irodori::Voice loaded = none ? irodori::Voice{} : synth.load_voice(voice);
    synth.release_speaker_encoder();
    irodori::Request r = options.request(text, values, 0);
    if (!original_audio.empty()) {
        const irodori::Wav wav = irodori::read_wav(original_audio);
        auto preceding = std::make_shared<irodori::Preceding>();
        preceding->samples = wav.mono();
        preceding->sample_rate = wav.sample_rate;
        r.preceding = std::move(preceding);
    }
    std::vector<float> samples;
    const irodori::Spoken spoken = irodori::speak_text(
        synth, r, text, loaded, none, irodori::Split::Refused,
        [&](const float * s, int64_t n) { samples.insert(samples.end(), s, s + n); });
    const irodori::Synthesizer::Result & result = spoken.totals;
    irodori::write_wav(out, samples, synth.sample_rate());
    const double seconds = (double) samples.size() / synth.sample_rate();
    const double total = result.text_seconds + result.sampling_seconds + result.codec_seconds;
    std::fprintf(stderr, "%.2f s of speech, %d frames, %lld tokens: text %.3f s, sampling %.3f s, codec %.3f s, RTFx %.2f\n",
                 seconds, result.frames, (long long) result.tokens, result.text_seconds, result.sampling_seconds,
                 result.codec_seconds, seconds / total);
    return 0;
}

int guarded(const std::vector<std::string> & args) {
    try {
        return run(args);
    } catch (const std::exception & e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}

}  // namespace

#if defined(_WIN32)
int wmain(int argc, wchar_t ** argv) {
    std::vector<std::string> args;
    for (int i = 0; i < argc; i++) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, nullptr, 0, nullptr, nullptr);
        std::string s(n > 0 ? (size_t) n - 1 : 0, '\0');
        if (n > 1) WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, s.data(), n, nullptr, nullptr);
        args.push_back(std::move(s));
    }
    return guarded(args);
}
#else
int main(int argc, char ** argv) {
    return guarded(std::vector<std::string>(argv, argv + argc));
}
#endif
