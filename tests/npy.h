#pragma once

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

/** A little-endian float32 array in C order from a .npy file, as numpy.save writes it. */
struct Npy {
    std::vector<int64_t> shape;
    std::vector<float> data;
};

inline Npy read_npy(const std::string & path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    char magic[8];
    f.read(magic, 8);
    if (!f || std::memcmp(magic, "\x93NUMPY", 6) != 0) throw std::runtime_error(path + " is not a .npy file");
    uint32_t header_len = 0;
    if (magic[6] == 1) {
        uint16_t n;
        f.read(reinterpret_cast<char *>(&n), 2);
        header_len = n;
    } else {
        f.read(reinterpret_cast<char *>(&header_len), 4);
    }
    std::string header(header_len, '\0');
    f.read(header.data(), header_len);
    if (header.find("'descr': '<f4'") == std::string::npos) throw std::runtime_error(path + " is not little-endian float32");
    if (header.find("'fortran_order': False") == std::string::npos) throw std::runtime_error(path + " is in Fortran order");
    const size_t open = header.find('(', header.find("'shape'")), close = header.find(')', open);
    Npy a;
    std::string dims = header.substr(open + 1, close - open - 1);
    size_t at = 0;
    while (at < dims.size()) {
        const size_t comma = dims.find(',', at);
        const std::string d = dims.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        if (d.find_first_not_of(' ') != std::string::npos) a.shape.push_back(std::stoll(d));
        if (comma == std::string::npos) break;
        at = comma + 1;
    }
    int64_t n = 1;
    for (int64_t d : a.shape) n *= d;
    a.data.resize((size_t) n);
    f.read(reinterpret_cast<char *>(a.data.data()), n * 4);
    if (!f) throw std::runtime_error(path + " ends early");
    return a;
}

/** The integer array of a .npy file of little-endian int32 or int64 in C order. */
inline std::vector<int32_t> read_ids(const std::string & path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    const std::string b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (b.compare(0, 6, "\x93NUMPY") != 0) throw std::runtime_error(path + " is not a .npy file");
    const size_t header_len = b[6] == 1 ? (uint8_t) b[8] | (uint8_t) b[9] << 8 : *reinterpret_cast<const uint32_t *>(&b[8]);
    const size_t start = b[6] == 1 ? 10 : 12;
    const std::string header = b.substr(start, header_len);
    const bool i8 = header.find("'<i8'") != std::string::npos;
    if (!i8 && header.find("'<i4'") == std::string::npos) throw std::runtime_error(path + " is not int32 or int64");
    if (header.find("'fortran_order': False") == std::string::npos) throw std::runtime_error(path + " is in Fortran order");
    const size_t width = i8 ? 8 : 4, n = (b.size() - start - header_len) / width;
    std::vector<int32_t> ids(n);
    for (size_t i = 0; i < n; i++) {
        const char * p = &b[start + header_len + i * width];
        ids[i] = i8 ? (int32_t) *reinterpret_cast<const int64_t *>(p) : *reinterpret_cast<const int32_t *>(p);
    }
    return ids;
}
