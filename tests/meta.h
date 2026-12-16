#pragma once

#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "json.h"
#include "options.h"

/** A dump's meta.json, as dump.py writes it, read for the members the checks need. */
struct Meta {
    std::string json;

    explicit Meta(const std::string & dir) {
        std::ifstream f(dir + "/meta.json", std::ios::binary);
        if (!f) throw std::runtime_error("cannot open " + dir + "/meta.json");
        std::stringstream s;
        s << f.rdbuf();
        json = s.str();
    }

    bool has(const std::string & key) const { return json.find("\"" + key + "\":") != std::string::npos; }

    /** The top-level member `key`, a scalar, read through the flat-object parser. */
    irodori::JsonScalar scalar(const std::string & key) const {
        const size_t at = value_at(key);
        size_t end = at;
        if (json[at] == '"') {
            for (end = at + 1; json[end] != '"'; end += json[end] == '\\' ? 2 : 1) {}
            end++;
        } else {
            while (end < json.size() && json[end] != ',' && json[end] != '\n' && json[end] != '}') end++;
        }
        return irodori::parse_flat_object("{\"v\":" + json.substr(at, end - at) + "}").at("v");
    }

    std::string text(const std::string & key) const { return std::get<std::string>(scalar(key)); }
    double number(const std::string & key) const { return std::get<double>(scalar(key)); }

    /** The request options dump.py was given, under speech.cpp's names. */
    irodori::Values options() const {
        size_t at = value_at("options"), end = at;
        for (int depth = 0;; end++) {
            if (json[end] == '"') {
                for (end++; json[end] != '"'; end += json[end] == '\\' ? 2 : 1) {}
            } else if (json[end] == '{') {
                depth++;
            } else if (json[end] == '}' && --depth == 0) {
                break;
            }
        }
        return irodori::parse_flat_object(json.substr(at, end + 1 - at));
    }

    /** The length options of the dump, under speech.cpp's names, where they are not the defaults. */
    irodori::Values length() const {
        irodori::Values v;
        if (number("seconds") > 0) v["seconds"] = number("seconds");
        if (number("duration_scale") != 1) v["duration_scale"] = number("duration_scale");
        if (number("speed") != 1) v["speed"] = number("speed");
        return v;
    }

private:
    size_t value_at(const std::string & key) const {
        size_t at = json.find("\"" + key + "\":");
        if (at == std::string::npos) throw std::runtime_error("meta.json has no " + key);
        at = json.find(':', at) + 1;
        while (json[at] == ' ' || json[at] == '\n') at++;
        return at;
    }
};

inline double snr(const float * ours, const float * official, size_t n) {
    double signal = 0, noise = 0;
    for (size_t i = 0; i < n; i++) {
        const double e = (double) ours[i] - official[i];
        signal += (double) official[i] * official[i];
        noise += e * e;
    }
    return noise == 0 ? INFINITY : 10 * std::log10(signal / noise);
}
