// Ribosome core: shared declarations.
#pragma once

#include <string>

namespace ribosome {

constexpr const char* kVersion = "0.1.0";

// Folder of ribosome.dll (the game's <bin>\ribosome\), with a trailing backslash.
std::wstring HomeDir();

// Log file: <home>\ribosome.log. Thread-safe; every line gets a timestamp.
void LogOpen();
void Log(const char* fmt, ...);

// The game executable this process is running, identified by the SHA-256 of its file.
struct GameBuild {
    const char* game;    // "Spore" or "Galactic Adventures"; "unknown" if not recognised
    const char* store;   // "Steam", "GOG"; "unknown" if not recognised
    const char* id;      // short stable name used in address tables, e.g. "spore-2024-steam"
    std::string sha256;  // lowercase hex of the executable file
};
GameBuild DetectBuild();

// Runs every <home>\scripts\*.luau once, in name order, each in its own sandboxed thread.
void RunScripts(const GameBuild& build);

std::string Utf8(const std::wstring& w);

// Diagnostic: log SP::cRenderer's layer table whenever it changes (reads memory only).
void StartLayerWatch(const GameBuild& build);

}  // namespace ribosome
