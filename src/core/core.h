// Ribosome core: shared declarations.
#pragma once

#include <cstddef>
#include <cstdint>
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

// ---- the running game (link-time addresses use image base 0x400000; the game loads elsewhere) ----
constexpr uintptr_t kImageBase = 0x400000;
constexpr uintptr_t kRendererGlobal = 0x015fd8c0;  // SP::Renderer()'s global, both 2024 executables
uintptr_t Live(uintptr_t linkTimeAddress);          // where that address is in this process
bool ReadMem(uintptr_t addr, void* out, size_t n);  // false instead of a crash on unreadable memory
uint32_t Renderer();                                // the SP::cRenderer, or 0 before it exists

// Diagnostic: log SP::cRenderer's layer table whenever it changes (reads memory only).
void StartLayerWatch(const GameBuild& build);

// FXAA on the 3D scene, as render layer 29 (before the UI, layer 30); Ctrl+Shift+A cycles it.
void StartAntiAliasing(const GameBuild& build);

}  // namespace ribosome
