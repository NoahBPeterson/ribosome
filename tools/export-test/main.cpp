// export-test: src/core/gltf.cpp outside the game, on files taken out of a package.
//   export-test [--skeleton bones.txt] model.gmdl [texture.raster [normal.raster]] out.glb
// Prints what the model holds and writes the .glb (and out.png, the texture, when one is given).
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../../src/core/gltf.h"

static bool Load(const char* path, std::vector<uint8_t>& out)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

static bool Save(const std::string& path, const std::vector<uint8_t>& data)
{
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    return bool(f);
}

int main(int argc, char** argv)
{
    ribosome::Skeleton skeleton;
    bool skeletal = false;
    if (argc > 2 && std::string(argv[1]) == "--skeleton") {
        std::vector<uint8_t> text;
        std::string why;
        if (!Load(argv[2], text) || !ribosome::ParseSkeleton(std::string(text.begin(), text.end()), skeleton, why)) {
            fprintf(stderr, "skeleton: %s\n", why.empty() ? "can't read it" : why.c_str());
            return 1;
        }
        skeletal = true;
        argv += 2;
        argc -= 2;
    }
    if (argc < 3 || argc > 5) {
        fprintf(stderr, "usage: export-test model.gmdl [texture.raster [normal.raster]] out.glb\n");
        return 2;
    }
    std::vector<uint8_t> gmdl, raster, normalRaster;
    if (!Load(argv[1], gmdl) || (argc >= 4 && !Load(argv[2], raster)) || (argc == 5 && !Load(argv[3], normalRaster))) {
        fprintf(stderr, "can't read the input\n");
        return 1;
    }
    std::string error;
    ribosome::ModelInfo info;
    if (!ribosome::ReadModelInfo(gmdl, info, error)) {
        fprintf(stderr, "model: %s\n", error.c_str());
        return 1;
    }
    printf("model: %u vertices, %u triangles, %u bones, %zu textures\n", info.vertices, info.triangles, info.bones,
           info.textures.size());
    for (const auto& t : info.textures)
        printf("  texture 0x%08x!0x%08x\n", t.group, t.instance);
    ribosome::Image image;
    const ribosome::Image* tex = nullptr;
    std::string out = argv[argc - 1];
    ribosome::Image normal;
    const ribosome::Image* bumps = nullptr;
    if (argc == 5) {
        if (!ribosome::DecodeRaster(normalRaster, normal, error)) {
            fprintf(stderr, "normal map: %s\n", error.c_str());
            return 1;
        }
        printf("normal map: %u x %u\n", normal.width, normal.height);
        bumps = &normal;
    }
    if (argc >= 4) {
        if (!ribosome::DecodeRaster(raster, image, error)) {
            fprintf(stderr, "texture: %s\n", error.c_str());
            return 1;
        }
        printf("texture: %u x %u\n", image.width, image.height);
        tex = &image;
        Save(out.substr(0, out.rfind('.')) + ".png", ribosome::EncodePng(image));
    }
    std::vector<uint8_t> glb;
    if (!ribosome::WriteGlb(gmdl, tex, bumps, "creation", glb, error, skeletal ? &skeleton : nullptr)) {
        fprintf(stderr, "glb: %s\n", error.c_str());
        return 1;
    }
    if (!Save(out, glb))
        return 1;
    printf("wrote %s (%zu bytes)\n", out.c_str(), glb.size());
    return 0;
}
