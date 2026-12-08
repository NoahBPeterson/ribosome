// A creation's baked model and texture, as Spore stores them, to glTF 2.0 binary (.glb). Plain C++ with no game or
// Windows dependencies (gltf.cpp), so it is tested on its own (tools/export-test) and used in the game by
// creations.cpp.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ribosome {

// A raster (type 0x2f4e681c) decoded to 8-bit RGBA, top row first.
struct Image {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;
};
// Decodes the first mip level of a raster: DXT1, DXT3, DXT5 or A8R8G8B8. False (and `error`) otherwise.
bool DecodeRaster(const std::vector<uint8_t>& raster, Image& out, std::string& error);
// A PNG file of the image (8-bit RGBA, no filtering, zlib's stored blocks: larger than a compressed PNG, any
// reader opens it).
std::vector<uint8_t> EncodePng(const Image& image);

// A texture key a model's material names (instance and group; the type is a raster's).
struct TextureKey {
    uint32_t instance = 0, group = 0;
};
// What a model (GMDL, type 0x00e6bce5) holds that the export uses.
struct ModelInfo {
    uint32_t vertices = 0, triangles = 0, bones = 0;
    std::vector<TextureKey> textures;  // from its materials, in order
};
bool ReadModelInfo(const std::vector<uint8_t>& gmdl, ModelInfo& out, std::string& error);

// A creation's textures, by the group of their key: the baked color, and the baked normal map (tangent space,
// X along +u and Y along +v, DirectX's way; its alpha is the specular strength: the baked creatures' shader,
// setupSHBakedCreaturesNMap in Spore_Graphics.package, multiplies specular strength and gloss by it).
constexpr uint32_t kGroupColorTexture = 0x40622900, kGroupNormalTexture = 0x40622901;

// The .glb of a model: positions, normals, texture coordinates and indices; the bone indices and weights as a skin
// whose skeleton is estimated from the weights (the model has none: gltf.cpp, Rig); the texture, when given, as its
// base color (its alpha is Spore's tint mask: where the skin's markings are; glTF's default opaque mode ignores it);
// the normal map, when given, as its normal texture (green flipped to glTF's +Y up) whose alpha, Spore's specular
// strength, is also the KHR_materials_specular texture.
// Spore's Z-up coordinates become glTF's Y-up. False (and `error`) when the model can't be read.
// A creature's real skeleton: each bone's parent (-1 for a root) and its joint with the parent in Spore's model
// space (NaN where unknown: a root's). Solved from the bone matrices the game draws the creature with (Ribosome's
// [debug] bone_capture; tools/rig/solve.py); as text, one bone a line: "index parent x y z".
struct Skeleton {
    std::vector<int> parent;
    std::vector<std::array<float, 3>> head;
};
bool ParseSkeleton(const std::string& text, Skeleton& out, std::string& error);

bool WriteGlb(const std::vector<uint8_t>& gmdl, const Image* texture, const Image* normal, const std::string& name,
              std::vector<uint8_t>& glb, std::string& error, const Skeleton* skeleton = nullptr);

}  // namespace ribosome
