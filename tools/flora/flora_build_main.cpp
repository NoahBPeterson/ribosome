// flora-build: the flora editor's package from a Spore Data folder, outside the game, to compare with mkpkg.py's.
//   c++ -std=c++17 -O2 -Isrc/flora src/flora/flora_build.cpp tools/flora/flora_build_main.cpp -o build/flora-build
//   build/flora-build "<Spore>/Data" out.package
#include <cstdio>
#include <string>

#include "flora_build.h"

int main(int argc, char** argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: flora-build <Spore's Data folder> <out.package>\n");
        return 2;
    }
    std::string data = argv[1];
    auto pkg = flora::Build([&](const char* name) { return fopen((data + "/" + name).c_str(), "rb"); },
                            [](const std::string& line) { printf("%s\n", line.c_str()); });
    if (pkg.empty())
        return 1;
    FILE* f = fopen(argv[2], "wb");
    if (!f || fwrite(pkg.data(), 1, pkg.size(), f) != pkg.size())
        return 1;
    fclose(f);
    printf("%zu bytes\n", pkg.size());
    return 0;
}
