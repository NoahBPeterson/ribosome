// The game's app modes and its movies.
//
// SP::cApp holds the app modes (the galaxy screen, each editor, space, cinematics, ...) and switches between them
// in SwitchMode(int index). Each switch is logged as "app mode: <name> (0x<id>)": test drives wait on those lines
// (drive.cpp), and a mode Ribosome doesn't know yet shows its id, to be named in kModes.
//
// The opening movie: with ribosome.ini [startup] intro=0, the movie the galaxy screen plays when the game starts
// (cGalaxyGameEntryImpl::PlayOpeningMovie: the Spore and Galactic Adventures titles) is stopped as soon as it
// starts. Stopped, not left out: the galaxy screen shows its menu only when the movie's end message comes, and
// StopMovie sends it (0x049731ad), as when the player skips the movie.
//
// Hooks (thiscall; the shipped code's ret sizes):
//   cApp::SwitchMode(int index)                         void, ret 4
//   cMovieSystem::PlayMovie(const ResourceKey*, void*)   bool, ret 8   (cIMovieSystem vtable +0x10)
//   cGalaxyGameEntryImpl::PlayOpeningMovie()             void, ret     (this unused)
//   cMovieSystem::StopMovie()                            bool, ret     (called, not hooked)
// Fields, from the shipped SwitchMode / AppModeName / SetAppMode: cApp +0x14 the modes (24-byte entries,
// +0 the mode, +4 its id), +0x28 the current index.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <cstdio>

#include "core.h"

namespace ribosome {

namespace {

constexpr uintptr_t kModesBegin = 0x14, kCurrent = 0x28, kEntrySize = 24, kEntryId = 4;

struct ModeName {
    unsigned id;
    const char* name;
};
// Named as they are seen in the game; the rest are logged by id.
const ModeName kModes[] = {
    {0x02ccd1d2u, "galaxy"},         // the galaxy screen with the saved games, first after start
    {0x01654c08u, "loading"},        // briefly, between the galaxy and a game (seen 2026-11-27)
    {0x01654c01u, "game"},           // a saved game, creature stage (seen 2026-11-27)
    {0x8916f92du, "new game"},       // base Spore: after picking a planet for a new game, before the cell stage
    {0x01654c00u, "cell"},           // base Spore: the cell stage (seen 2026-11-28)
    {0x00dbdba1u, "editor"},         // the editors: after mating in the cell stage (2026-11-28), the creature
                                     // editor from a new game's Sporepedia (2026-12-06)
};

using SwitchModeFn = void(__fastcall*)(void* app, void* edx, int index);
using PlayMovieFn = bool(__fastcall*)(void* self, void* edx, const unsigned* key, void* options);
using PlayOpeningFn = void(__fastcall*)(void* self, void* edx);
using StopMovieFn = bool(__fastcall*)(void* self, void* edx);
uintptr_t g_stopMovie = 0;
bool g_inOpening = false;  // inside PlayOpeningMovie (the game's main thread)
SwitchModeFn g_switchMode = nullptr;
PlayMovieFn g_playMovie = nullptr;
PlayOpeningFn g_playOpening = nullptr;

volatile LONG g_mode = 0;
volatile LONG g_switches = 0;
bool g_skipIntro = false;

unsigned ModeId(void* app, int index)
{
    uintptr_t begin = 0;
    unsigned id = 0;
    if (index >= 0 && ReadMem(reinterpret_cast<uintptr_t>(app) + kModesBegin, &begin, sizeof begin) && begin)
        ReadMem(begin + index * kEntrySize + kEntryId, &id, sizeof id);
    return id;
}

void __fastcall SwitchMode(void* app, void* edx, int index)
{
    int before = -1;
    ReadMem(reinterpret_cast<uintptr_t>(app) + kCurrent, &before, sizeof before);
    g_switchMode(app, edx, index);
    if (index == before)
        return;
    unsigned id = ModeId(app, index);
    InterlockedExchange(&g_mode, (LONG)id);
    InterlockedIncrement(&g_switches);
    Log("app mode: %s (0x%08x, index %d)", AppModeName(id).c_str(), id, index);
    if (InterlockedCompareExchange(&g_switches, 0, 0) == 1)
        LogRegistryFix();  // the game has read its install keys by now
}

bool __fastcall PlayMovie(void* self, void* edx, const unsigned* key, void* options)
{
    unsigned k[3] = {};
    if (key)
        ReadMem(reinterpret_cast<uintptr_t>(key), k, sizeof k);
    bool ok = g_playMovie(self, edx, key, options);
    if (ok && g_inOpening && g_skipIntro && g_stopMovie) {
        reinterpret_cast<StopMovieFn>(Live(g_stopMovie))(self, nullptr);
        Log("movie: 0x%08x!0x%08x.0x%08x, the opening movie, stopped (ribosome.ini [startup] intro=0)", k[2], k[0], k[1]);
    } else {
        Log("movie: %s 0x%08x!0x%08x.0x%08x", ok ? "playing" : "couldn't start", k[2], k[0], k[1]);
    }
    return ok;
}

void __fastcall PlayOpeningMovie(void* self, void* edx)
{
    g_inOpening = true;
    g_playOpening(self, edx);
    g_inOpening = false;
}

}  // namespace

unsigned CurrentAppMode()
{
    return (unsigned)InterlockedCompareExchange(&g_mode, 0, 0);
}

int AppModeSwitches()
{
    return (int)InterlockedCompareExchange(&g_switches, 0, 0);
}

std::string AppModeName(unsigned id)
{
    for (const ModeName& m : kModes)
        if (m.name && m.id == id)
            return m.name;
    char hex[16];
    snprintf(hex, sizeof hex, "0x%08x", id);
    return hex;
}

void StartAppModes(const GameBuild&)
{
    g_skipIntro = IniInt(L"startup", L"intro", 1) == 0;
    g_stopMovie = FindFunction("SP::cMovieSystem::StopMovie");
    if (g_stopMovie && !VerifyFunction("SP::cMovieSystem::StopMovie", g_stopMovie))
        g_stopMovie = 0;
    HookFunction("ribosome (app modes)", "SP::cApp::SwitchMode", nullptr, reinterpret_cast<void*>(&SwitchMode),
                 reinterpret_cast<void**>(&g_switchMode));
    HookFunction("ribosome (movies)", "SP::cMovieSystem::PlayMovie", nullptr, reinterpret_cast<void*>(&PlayMovie),
                 reinterpret_cast<void**>(&g_playMovie));
    HookFunction("ribosome (movies)", "SP::cGalaxyGameEntryImpl::PlayOpeningMovie", nullptr,
                 reinterpret_cast<void*>(&PlayOpeningMovie), reinterpret_cast<void**>(&g_playOpening));
    Log("movies: opening movies %s (ribosome.ini [startup] intro)", g_skipIntro ? "skipped" : "played");
}

}  // namespace ribosome
