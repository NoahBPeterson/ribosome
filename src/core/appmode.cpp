// The game's app modes and its movies.
//
// SP::cApp holds the app modes (the galaxy screen, each editor, space, cinematics, ...) and switches between them
// in SwitchMode(int index). Each switch is logged as "app mode: <name> (0x<id>)": test drives wait on those lines
// (drive.cpp), and a mode Ribosome doesn't know yet shows its id, to be named in kModes.
//
// Opening movies: with ribosome.ini [startup] intro=0, the movies the game plays before the first app mode
// (the logos) and the galaxy screen's opening movie (cGalaxyGameEntryImpl::PlayOpeningMovie) are skipped.
// PlayMovie reports a movie it doesn't play as one it couldn't start, which the game already handles.
//
// Hooks (thiscall; the shipped code's ret sizes):
//   cApp::SwitchMode(int index)                         void, ret 4
//   cMovieSystem::PlayMovie(const ResourceKey*, void*)   bool, ret 8   (cIMovieSystem vtable +0x10)
//   cGalaxyGameEntryImpl::PlayOpeningMovie()             void, ret     (this unused)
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
    {0, nullptr},
};

using SwitchModeFn = void(__fastcall*)(void* app, void* edx, int index);
using PlayMovieFn = bool(__fastcall*)(void* self, void* edx, const unsigned* key, void* options);
using PlayOpeningFn = void(__fastcall*)(void* self, void* edx);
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
}

bool __fastcall PlayMovie(void* self, void* edx, const unsigned* key, void* options)
{
    unsigned k[3] = {};
    if (key)
        ReadMem(reinterpret_cast<uintptr_t>(key), k, sizeof k);
    if (g_skipIntro && InterlockedCompareExchange(&g_switches, 0, 0) == 0) {
        Log("movie: skipped 0x%08x!0x%08x.0x%08x (ribosome.ini [startup] intro=0)", k[2], k[0], k[1]);
        return false;
    }
    Log("movie: playing 0x%08x!0x%08x.0x%08x", k[2], k[0], k[1]);
    return g_playMovie(self, edx, key, options);
}

void __fastcall PlayOpeningMovie(void* self, void* edx)
{
    if (g_skipIntro) {
        Log("movie: the galaxy screen's opening movie skipped (ribosome.ini [startup] intro=0)");
        return;
    }
    g_playOpening(self, edx);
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
    HookFunction("ribosome (app modes)", "SP::cApp::SwitchMode", nullptr, reinterpret_cast<void*>(&SwitchMode),
                 reinterpret_cast<void**>(&g_switchMode));
    HookFunction("ribosome (movies)", "SP::cMovieSystem::PlayMovie", nullptr, reinterpret_cast<void*>(&PlayMovie),
                 reinterpret_cast<void**>(&g_playMovie));
    HookFunction("ribosome (movies)", "SP::cGalaxyGameEntryImpl::PlayOpeningMovie", nullptr,
                 reinterpret_cast<void*>(&PlayOpeningMovie), reinterpret_cast<void**>(&g_playOpening));
    Log("movies: opening movies %s (ribosome.ini [startup] intro)", g_skipIntro ? "skipped" : "played");
}

}  // namespace ribosome
