// Reading and checking a mod's manifest (mod.luau). Portable: used by the game DLL and by ribosome-check.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace ribosome {

// A mod's option, from the manifest's `options` (types/ribosome.d.luau: RibosomeToggle, RibosomeChoice).
struct Option {
    std::string kind;  // "toggle" or "choice"
    std::string id, label, description;
    std::vector<std::string> choices;  // "choice" only
    bool defaultOn = false;            // "toggle"
    std::string defaultChoice;         // "choice"
};

struct Manifest {
    std::string id, name, version, description, ribosome;
    std::vector<std::string> authors, permissions;
    std::map<std::string, std::string> dependencies;  // id -> oldest version that works
    std::vector<std::string> loadAfter, loadBefore;  // ids: soft ordering, fine when not installed
    std::vector<std::string> claims;                 // what the mod takes over entirely ("combat.damage")
    std::vector<Option> options;
};

// An option's value: a toggle's on/off or a choice's text.
struct OptionValue {
    bool isToggle = false;
    bool on = false;
    std::string choice;
    bool operator==(const OptionValue& o) const { return isToggle == o.isToggle && on == o.on && choice == o.choice; }
};
OptionValue DefaultValue(const Option& o);

// The player's settings for one mod, from settings.luau.
struct ModSettings {
    bool enabled = true;
    std::map<std::string, OptionValue> values;  // option id -> value; options not listed have their default
    std::map<std::string, std::string> keys;    // hotkeys: the key the mod binds -> the key the player wants
};

// Reads settings.luau (types/ribosome.d.luau: RibosomeSettings). `installed` maps mod ids to their manifests, to
// check option names and values. A wrong entry is left out (so its default applies) and reported in `errors`;
// entries for mods that aren't installed are kept as they are. Returns true when there is nothing wrong.
bool ReadSettings(const std::string& file, const std::string& source,
                  const std::map<std::string, const Manifest*>& installed, std::map<std::string, ModSettings>& out,
                  std::vector<std::string>& errors);
// settings.luau's text for these settings: every installed mod with every option, then the other entries.
std::string WriteSettings(const std::map<std::string, ModSettings>& settings,
                          const std::map<std::string, const Manifest*>& installed);

// Evaluates mod.luau's source in an empty sandbox and checks the table it returns against the manifest's fields
// (generated from types/ribosome.d.luau) and their formats. `file` names the file in messages, which read
// "<file>:<line>: <what is wrong>". Returns true when there is nothing wrong.
bool ReadManifest(const std::string& file, const std::string& source, const char* ribosomeVersion, Manifest& out,
                  std::vector<std::string>& errors);

// Which mods load, and in what order. mods[i] is a clean manifest, names[i] its folder (for messages), off[i] true
// when the player turned it off. A mod doesn't load when it is off, when a dependency is missing, too old, off,
// failed or in a cycle with it, or when it claims something another mod that would load also claims. The rest
// load with each mod after its dependencies and as loadAfter / loadBefore ask (rules that form a cycle are set
// aside, with a message), and otherwise in order of id. Returns the indices in load order; `messages` says why
// each mod that doesn't load doesn't (but not for mods that are off), and which ordering rules were set aside.
std::vector<size_t> PlanLoad(const std::vector<const Manifest*>& mods, const std::vector<std::string>& names,
                             const std::vector<bool>& off, std::vector<std::string>& messages);

// "1.2.0" or "1.2" -> true and the numbers (a missing patch is 0). `parts` is how many numbers are allowed:
// 3 means exactly major.minor.patch, 0 means two or three.
bool ParseVersion(const std::string& text, int parts, int out[3]);
// have >= need, both as ParseVersion accepts with parts = 0.
bool VersionAtLeast(const std::string& have, const std::string& need);

}  // namespace ribosome
