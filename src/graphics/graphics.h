// graphics.dll's shared declarations (graphics.cpp: anti-aliasing, sharpening and the plugin's start;
// supersample.cpp: supersampling and the scene screenshot; bake.cpp: creation textures; borderless.c: the
// borderless window).
#pragma once

#include <string>

#include "ribosome_plugin.h"

namespace graphics {

extern const RibosomeApi* api;
// One line in ribosome.log, as "[graphics] ...".
void Log(const char* fmt, ...);
std::wstring Wide(const char* utf8);

// The plain view (Ctrl+Shift+X, a debug key, only with ribosome.ini [graphics] hotkeys=1): this frame is drawn as the game
// alone would, to compare. It changes only between frames.
bool PlainView();

// Supersampling: its device hooks, its Render scale choice and its screenshots. During ribosome_plugin_init;
// false when it could not register them.
bool StartSupersampling();
// A viewport in real pixels, past supersampling's scaling (for this plugin's own full-screen passes).
void SetViewportExactly(struct IDirect3DDevice9* dev, const struct _D3DVIEWPORT9& vp);

// Creation textures (bake.cpp): the size of the textures the game bakes creations into. During
// ribosome_plugin_init; false when its hook could not be placed.
bool StartBakeSize();

// Wireframe view (wireframe.cpp, Ctrl+Shift+W): its draw hooks and key. During ribosome_plugin_init, only with
// [graphics] hotkeys=1; false when they could not be added.
bool StartWireframe();

// The frame rate counter (fps.cpp): its render layer after the UI and its key. During ribosome_plugin_init; false
// when its layer could not be added.
bool StartFpsCounter();

// Frame-rate fixes: game code that moves or counts a fixed amount per frame, scaled to the game's own 33 ms frame
// so it behaves the same at any frame rate. fpsfix_camera.cpp: the tribe and civ camera's keyboard rotate and
// zoom, the editor's zoom and rotate buttons, the creature camera's automatic swing. fpsfix_sim.cpp: sprint
// recharge and the menus' spring effects. During ribosome_plugin_init; false when none could be applied.
bool StartCameraFixes();
bool StartSimFixes();

}  // namespace graphics

// A word graphics.dll shows the player, in the game's language: `key` from lang\<locale>\graphics.txt (through
// api->word), else `english`. UTF-8; it stays valid for the life of the process.
extern "C" const char* graphics_word(const char* key, const char* english);

// Borderless window (borderless.c): its Image quality row and its frame callback. During ribosome_plugin_init.
extern "C" int graphics_start_borderless(const RibosomeApi* api);
