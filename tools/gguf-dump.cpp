// Lists a GGUF file's keys and tensors.
//
// usage: gguf-dump <file.gguf> [tensor name prefix]

#include <cstdio>
#include <string>

#include "gguf.h"

using namespace irodori;

namespace {

std::string show(const Value & v) {
    if (const auto * u = std::get_if<uint64_t>(&v)) return std::to_string(*u);
    if (const auto * i = std::get_if<int64_t>(&v)) return std::to_string(*i);
    if (const auto * d = std::get_if<double>(&v)) return std::to_string(*d);
    if (const auto * b = std::get_if<bool>(&v)) return *b ? "true" : "false";
    if (const auto * s = std::get_if<std::string>(&v)) return s->size() > 80 ? s->substr(0, 80) + "..." : *s;
    if (const auto * a = std::get_if<std::vector<int64_t>>(&v)) {
        std::string s = "[";
        for (size_t i = 0; i < a->size() && i < 16; i++) s += (i ? ", " : "") + std::to_string((*a)[i]);
        return s + (a->size() > 16 ? ", ... (" + std::to_string(a->size()) + ")]" : "]");
    }
    if (const auto * a = std::get_if<std::vector<double>>(&v)) return "[" + std::to_string(a->size()) + " numbers]";
    if (const auto * a = std::get_if<std::vector<std::string>>(&v)) return "[" + std::to_string(a->size()) + " strings]";
    return "?";
}

const char * type_name(DType t) {
    switch (t) {
        case DType::F32: return "F32";
        case DType::F16: return "F16";
        case DType::BF16: return "BF16";
        case DType::Q8_0: return "Q8_0";
    }
    return "?";
}

}  // namespace

int main(int argc, char ** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <file.gguf> [tensor name prefix]\n", argv[0]);
        return 2;
    }
    try {
        const Gguf f(argv[1]);
        const std::string prefix = argc > 2 ? argv[2] : "";
        if (prefix.empty()) {
            for (const auto & [k, v] : f.values()) std::printf("%s = %s\n", k.c_str(), show(v).c_str());
        }
        for (const auto & [name, t] : f.tensors()) {
            if (name.compare(0, prefix.size(), prefix) != 0) continue;
            std::string shape;
            for (size_t i = 0; i < t.ne.size(); i++) shape += (i ? ", " : "") + std::to_string(t.ne[i]);
            std::printf("%-56s %-4s [%s]\n", name.c_str(), type_name(t.type), shape.c_str());
        }
        return 0;
    } catch (const std::exception & e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
}
