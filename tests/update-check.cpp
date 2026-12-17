// Checks what `update` does with a release, on fake releases signed by a throwaway key (tests/make-signature-data.py)
// and fetched through curl from file:// URLs: a good one replaces the installed version and its link; one whose
// signature, list, archive or binary does not hold is refused, and leaves the installed version, the link and the
// folder exactly as they were.
//
// usage: update-check tests/data/signature

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

#include "release.h"
#include "signature.h"

using namespace irodori;
namespace fs = std::filesystem;

namespace {

int failed = 0;

void check(bool ok, const std::string & what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) failed++;
}

std::string read(const fs::path & path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void write(const fs::path & path, const std::string & text) {
    std::ofstream(path, std::ios::binary) << text;
}

// These tiny upstream tar.gz fixtures contain only a shell script that prints a version.
// Keep their exact bytes so the checked-in signed manifests still match, without
// distributing separate binary archives. Source: nyosegawa/irodori-cpu at bd1a8bd.
constexpr unsigned char release_091[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x38, 0xd2, 0x1e, 0x6b, 0x02, 0xff, 0xed, 0xd2,
    0xc1, 0x0a, 0x82, 0x40, 0x10, 0x80, 0xe1, 0x39, 0xfb, 0x14, 0x9b, 0x9d,
    0xd7, 0x5d, 0x6d, 0x37, 0xe9, 0x71, 0xca, 0x02, 0x17, 0x42, 0x43, 0x5d,
    0xf0, 0xf1, 0x13, 0x4f, 0x62, 0xd0, 0x29, 0x23, 0xe8, 0xff, 0x2e, 0x33,
    0xb0, 0x87, 0x3d, 0xfc, 0x13, 0xba, 0xf6, 0xda, 0x76, 0x41, 0x57, 0x8f,
    0xa8, 0x6d, 0x76, 0xca, 0x72, 0x7d, 0x0f, 0x4d, 0x1c, 0xf5, 0x78, 0x74,
    0x46, 0x3e, 0xc4, 0x4e, 0x4a, 0xef, 0xe7, 0x39, 0x59, 0xcf, 0xd7, 0x3d,
    0x2f, 0x5c, 0x61, 0x45, 0x79, 0xf9, 0x82, 0xd8, 0x0f, 0xe7, 0x6e, 0xfa,
    0x5e, 0xfe, 0x53, 0x78, 0xd3, 0x7f, 0xf1, 0xb6, 0x6d, 0x7f, 0x77, 0x58,
    0xf5, 0x77, 0xbe, 0x2c, 0x45, 0x59, 0xfa, 0x6f, 0x6e, 0xbf, 0x33, 0x97,
    0xd0, 0x98, 0xbe, 0x4e, 0x6e, 0x55, 0xdd, 0xaa, 0x74, 0xd1, 0x5c, 0xcd,
    0xf7, 0x90, 0x26, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xe0, 0x37, 0x3d, 0x01, 0xa6, 0xf9, 0xec, 0xe1,
    0x00, 0x28, 0x00, 0x00,
};

constexpr unsigned char release_092[] = {
    0x1f, 0x8b, 0x08, 0x00, 0x38, 0xd2, 0x1e, 0x6b, 0x02, 0xff, 0xed, 0xd2,
    0xc1, 0x0a, 0x82, 0x30, 0x00, 0x87, 0xf1, 0x9d, 0x7d, 0x8a, 0x65, 0xe7,
    0xe9, 0x5c, 0xd3, 0xe8, 0x71, 0xca, 0x02, 0x07, 0xe1, 0x62, 0x3a, 0xf0,
    0xf1, 0x5b, 0x9d, 0xc4, 0xa0, 0x53, 0x46, 0xd0, 0xf7, 0xbb, 0xfc, 0x07,
    0x3b, 0xec, 0xf0, 0xcd, 0x05, 0x7f, 0xf6, 0xc1, 0xa9, 0xf6, 0x16, 0x95,
    0x2e, 0x0e, 0x85, 0x51, 0x57, 0xd7, 0xc7, 0x49, 0x4d, 0x8d, 0x2d, 0xc5,
    0x87, 0xe8, 0x64, 0x5f, 0xd7, 0xcf, 0x4d, 0x96, 0xfb, 0x7a, 0xae, 0x8c,
    0x35, 0x95, 0x90, 0xb5, 0xf8, 0x82, 0x38, 0x8c, 0xc7, 0x90, 0x9e, 0x17,
    0xff, 0xc9, 0xbd, 0xe9, 0x3f, 0xbb, 0x5b, 0xb7, 0xbf, 0xdd, 0x2d, 0xfa,
    0xdb, 0x26, 0x8d, 0xd4, 0xf4, 0x5f, 0xdd, 0x76, 0x53, 0x9e, 0x5c, 0x5f,
    0x0e, 0x5d, 0x76, 0x69, 0x3b, 0x2f, 0xf3, 0x59, 0x73, 0xf9, 0xf8, 0x0f,
    0x3a, 0xcf, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x80, 0xdf, 0x74, 0x07, 0x55, 0x69, 0x7d, 0xbc, 0x00,
    0x28, 0x00, 0x00,
};

template <size_t N>
void write_fixture(const fs::path & served, const std::string & version, const unsigned char (&bytes)[N]) {
    const fs::path path = served / ("v" + version) / ("irodori-cpu-" + version + "-linux-x64.tar.gz");
    std::ofstream file(path, std::ios::binary);
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.write(reinterpret_cast<const char *>(bytes), static_cast<std::streamsize>(N));
    file.close();
}

fs::path temporary() {
    std::string pattern = (fs::temp_directory_path() / "update-check.XXXXXX").string();
    if (!mkdtemp(pattern.data())) throw std::runtime_error("cannot make a temporary folder");
    return pattern;
}

// A home with release 0.9.0 installed as install.sh installs it, and a copy of the fake releases to serve.
struct Case {
    fs::path dir, root, bin, served;

    explicit Case(const fs::path & data) : dir(temporary()), root(dir / "share"), bin(dir / "bin"), served(dir / "served") {
        fs::create_directories(root / "0.9.0");
        fs::create_directories(bin);
        write(root / "0.9.0" / "irodori-cpu", "#!/bin/sh\necho \"irodori-cpu 0.9.0\"\n");
        fs::permissions(root / "0.9.0" / "irodori-cpu", fs::perms::owner_all);
        fs::create_symlink(root / "0.9.0" / "irodori-cpu", bin / "irodori-cpu");
        fs::copy(data / "release", served, fs::copy_options::recursive);
        write_fixture(served, "0.9.1", release_091);
        write_fixture(served, "0.9.2", release_092);
    }
    ~Case() {
        std::error_code e;
        fs::remove_all(dir, e);
    }

    // The installed versions, the link and anything else left in the folders.
    std::string state() const {
        std::vector<std::string> names;
        for (const fs::path & p : {root, bin}) {
            for (const auto & entry : fs::recursive_directory_iterator(p)) names.push_back(entry.path().string());
        }
        std::sort(names.begin(), names.end());
        std::string out = fs::read_symlink(bin / "irodori-cpu").string();
        for (const std::string & n : names) out += "\n" + n;
        return out;
    }
};

ReleaseSource source(const Case & c, const std::vector<SigningKey> & keys) {
    // The fake releases are Linux x64's whatever the host, which only names the archive.
    return ReleaseSource{"file://" + c.served.string(), "=file", keys, "linux-x64"};
}

void refused(const fs::path & data, const std::vector<SigningKey> & keys, const std::string & version, const std::string & what,
             const std::function<void(const Case &)> & change = nullptr) {
    Case c(data);
    if (change) change(c);
    const std::string before = c.state();
    try {
        install_release(source(c, keys), version, c.root, c.bin);
        check(false, what + ": installed");
    } catch (const std::runtime_error & e) {
        check(c.state() == before, what + ": refused, nothing changed (" + e.what() + ")");
    }
}

}  // namespace

int main(int argc, char ** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: update-check tests/data/signature\n");
        return 2;
    }
    const fs::path data = fs::absolute(argv[1]);
    try {
        const std::vector<SigningKey> keys = parse_signing_keys(read(data / "keys.pub"));
        {
            Case c(data);
            const std::string signer = install_release(source(c, keys), "0.9.1", c.root, c.bin);
            check(signer == "test-a", "0.9.1 is signed by test-a");
            check(fs::read_symlink(c.bin / "irodori-cpu") == c.root / "0.9.1" / "irodori-cpu", "the link names 0.9.1");
            check(!fs::exists(c.root / "0.9.0"), "0.9.0 is removed");
            std::vector<std::string> left;
            for (const auto & entry : fs::directory_iterator(c.root)) left.push_back(entry.path().filename().string());
            for (const auto & entry : fs::directory_iterator(c.bin)) left.push_back(entry.path().filename().string());
            std::sort(left.begin(), left.end());
            check(left == std::vector<std::string>{"0.9.1", "irodori-cpu"}, "nothing but 0.9.1 and the link is left");
        }
        const std::string archive = "irodori-cpu-0.9.1-linux-x64.tar.gz";
        refused(data, keys, "0.9.2", "a binary that reports another version");
        refused(data, keys, "0.9.9", "a release that is not there");
        refused(data, keys, "0.9.1/../0.9.1", "a version with a path in it");
        refused(data, {keys[1]}, "0.9.1", "a release signed by a key not trusted");
        refused(data, {}, "0.9.1", "a build without keys");
        refused(data, keys, "0.9.1", "a missing signature", [](const Case & c) { fs::remove(c.served / "v0.9.1" / "SHA256SUMS.sig"); });
        refused(data, keys, "0.9.1", "another release's signature", [](const Case & c) {
            fs::copy_file(c.served / "v0.9.2" / "SHA256SUMS.sig", c.served / "v0.9.1" / "SHA256SUMS.sig", fs::copy_options::overwrite_existing);
        });
        refused(data, keys, "0.9.1", "a changed list", [](const Case & c) {
            const fs::path sums = c.served / "v0.9.1" / "SHA256SUMS";
            std::string text = read(sums);
            text[0] = text[0] == '0' ? '1' : '0';
            write(sums, text);
        });
        refused(data, keys, "0.9.1", "a changed archive", [&](const Case & c) {
            std::string bytes = read(c.served / "v0.9.1" / archive);
            bytes[bytes.size() / 2] ^= 1;
            write(c.served / "v0.9.1" / archive, bytes);
        });
        refused(data, keys, "0.9.3", "0.9.1's signed files served as 0.9.3", [&](const Case & c) {
            fs::copy(c.served / "v0.9.1", c.served / "v0.9.3");
            fs::rename(c.served / "v0.9.3" / archive, c.served / "v0.9.3" / "irodori-cpu-0.9.3-linux-x64.tar.gz");
        });
    } catch (const std::exception & e) {
        check(false, e.what());
    }
    std::printf(failed ? "%d checks failed\n" : "all checks passed\n", failed);
    return failed ? 1 : 0;
}
