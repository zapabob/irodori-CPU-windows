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
#include <cstdlib>
#if !defined(_WIN32)
#include <sys/wait.h>
#endif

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
    "  --version\n"
    "usage: irodori-cpu-say listen MODEL.gguf INPUT.wav [--speech-exe PATH] [--threads N]\n"
    "  Transcribe with Haas-ja via an external speech.cpp (MIT) executable, CPU only.\n"
    "  MODEL is a speech.cpp-layout Haas GGUF; no weights are bundled. The\n"
    "  executable defaults to $IRODORI_SPEECH_EXE, else speech(.exe) on PATH.\n";


// Haas-ja STT is delegated to speech.cpp (MIT, nyosegawa/speech.cpp) as an
// external process: this binary bundles no ASR code or weights, it only
// invokes `speech asr --device cpu` and relays its stdout/exit code.
std::string quote_arg(const std::string & a) {
    std::string q = "\"";
    for (char c : a) { if (c == '"') q += '\\'; q += c; }
    return q + "\"";
}
int run_listen(const std::vector<std::string> & args) {
    if (args.size() < 4) { std::fputs(kUsage, stderr); return 2; }
    const std::string model = args[2], wav = args[3];
    const char * env = std::getenv("IRODORI_SPEECH_EXE");
#if defined(_WIN32)
    std::string exe = env ? env : "speech.exe";
#else
    std::string exe = env ? env : "speech";
#endif
    std::string threads = "12";
    for (size_t i = 4; i < args.size(); i++) {
        if (args[i] == "--speech-exe" && i + 1 < args.size()) exe = args[++i];
        else if (args[i] == "--threads" && i + 1 < args.size()) threads = args[++i];
        else throw std::runtime_error("unknown argument " + args[i]);
    }
    const std::string cmd = quote_arg(exe) + " asr --device cpu --threads " + threads +
                            " " + quote_arg(model) + " " + quote_arg(wav);
#if defined(_WIN32)
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) throw std::runtime_error("CreatePipe failed");
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{}; si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = wr; si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    const int wn = MultiByteToWideChar(CP_UTF8, 0, cmd.c_str(), -1, nullptr, 0);
    std::wstring wcmd(wn, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, cmd.c_str(), -1, wcmd.data(), wn);
    if (!CreateProcessW(nullptr, wcmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &si, &pi)) {
        CloseHandle(rd); CloseHandle(wr);
        throw std::runtime_error("cannot start speech.cpp executable: " + exe);
    }
    CloseHandle(wr);
    char buf[4096]; DWORD n = 0;
    while (ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n) std::fwrite(buf, 1, n, stdout);
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return (int) code;
#else
    FILE * f = popen(cmd.c_str(), "r");
    if (!f) throw std::runtime_error("cannot start speech.cpp executable: " + exe);
    char buf[4096]; size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) std::fwrite(buf, 1, n, stdout);
    const int rc = pclose(f);
    return rc == -1 ? 1 : (WIFEXITED(rc) ? WEXITSTATUS(rc) : 1);
#endif
}

int run(const std::vector<std::string> & args) {
    if (args.size() >= 2 && (args[1] == "--version" || args[1] == "version")) {
        std::printf("irodori-cpu-say (say-only, PDD)\n");
        return 0;
    }
    if (args.size() >= 2 && args[1] == "listen") return run_listen(args);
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
