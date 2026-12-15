// The flora editor's package, built on the player's machine from the game's own packages (nothing of Maxis's is
// shipped with Ribosome): models for the editor's parts, cut from the plants Maxis baked or made here; their textures;
// a start plant of each size; the editor's setup and paint themes with skin effects that exist; the galaxy screen's
// Create menu with a button for each size; the Sporepedia's lists of creations with plants in them. tools/flora/*.py is the same build in Python, where it was worked out (tools/flora/README.md).
#pragma once

#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace flora {

// Bumped when the build's output changes, so a package built by an older Ribosome is built again.
constexpr int kBuildVersion = 4;

// open(name) opens one of the game's packages ("PatchData.package", "Spore_Game.package", "Spore_Graphics.package",
// "Spore_Content.package") for reading; the build closes it. It also asks for Galactic Adventures'
// "Spore_EP1_Data.package", which may be missing (null). log gets a line per step.
using OpenFn = std::function<FILE*(const char* name)>;
using LogFn = std::function<void(const std::string& line)>;

// The package's bytes, or empty when the game's packages lack something the build needs (log says what).
std::vector<uint8_t> Build(const OpenFn& open, const LogFn& log);

}  // namespace flora
