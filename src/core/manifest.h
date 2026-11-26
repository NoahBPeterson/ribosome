// Reading and checking a mod's manifest (mod.luau). Portable: used by the game DLL and by ribosome-check.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace ribosome {

struct Manifest {
    std::string id, name, version, description, ribosome;
    std::vector<std::string> authors, permissions;
    std::map<std::string, std::string> dependencies;  // id -> oldest version that works
};

// Evaluates mod.luau's source in an empty sandbox and checks the table it returns against the manifest's fields
// (generated from types/ribosome.d.luau) and their formats. `file` names the file in messages, which read
// "<file>:<line>: <what is wrong>". Returns true when there is nothing wrong.
bool ReadManifest(const std::string& file, const std::string& source, const char* ribosomeVersion, Manifest& out,
                  std::vector<std::string>& errors);

// "1.2.0" or "1.2" -> true and the numbers (a missing patch is 0). `parts` is how many numbers are allowed:
// 3 means exactly major.minor.patch, 0 means two or three.
bool ParseVersion(const std::string& text, int parts, int out[3]);
// have >= need, both as ParseVersion accepts with parts = 0.
bool VersionAtLeast(const std::string& have, const std::string& need);

}  // namespace ribosome
