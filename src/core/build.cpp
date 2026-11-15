// Identify the running game executable by the SHA-256 of its file.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>

#include <cstdio>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

struct Known {
    const char* sha256;
    const char* game;
    const char* store;
    const char* id;
};

// The 2024 PC release (both executables built 2024-09-30/10-01). Galactic Adventures' 2024 build
// keeps the March 2017 Steam build's addresses.
const Known kKnown[] = {
    {"f9716458cdc232a507686dcb490e75680c514e31a5b1f33601b0dfcd05baf75d", "Spore", "Steam", "spore-2024"},
    {"25d42a7a5c4d438fb155233230f57d29e2849bfdff5c889a5d0847f0469d914e", "Spore", "GOG", "spore-2024"},
    {"3010a413f9a4a05ee9c4de24756c1c94c7fb218f70cad29bcf5bc0b4abfa2466", "Galactic Adventures", "Steam", "ga-2024"},
    {"dc04aee5a3debc3f1ad4c1a937460e99a29b9bd3bc285008be83615dd5e59a37", "Galactic Adventures", "GOG", "ga-2024"},
};

std::string Sha256File(const wchar_t* path)
{
    FILE* f = _wfopen(path, L"rb");
    if (!f)
        return {};
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE h = nullptr;
    std::string hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
        BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        std::vector<unsigned char> buf(1 << 20);
        size_t n;
        while ((n = fread(buf.data(), 1, buf.size(), f)) > 0)
            BCryptHashData(h, buf.data(), (ULONG)n, 0);
        unsigned char digest[32];
        if (BCryptFinishHash(h, digest, sizeof digest, 0) == 0) {
            static const char* d = "0123456789abcdef";
            for (unsigned char c : digest) {
                hex += d[c >> 4];
                hex += d[c & 15];
            }
        }
    }
    if (h)
        BCryptDestroyHash(h);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    fclose(f);
    return hex;
}

}  // namespace

GameBuild DetectBuild()
{
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    GameBuild b{"unknown", "unknown", "unknown", Sha256File(exe)};
    for (const Known& k : kKnown)
        if (b.sha256 == k.sha256) {
            b.game = k.game;
            b.store = k.store;
            b.id = k.id;
        }
    return b;
}

}  // namespace ribosome
