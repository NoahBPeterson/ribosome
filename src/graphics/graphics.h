// graphics.dll's shared declarations (graphics.cpp: anti-aliasing, sharpening and the plugin's start;
// supersample.cpp: supersampling and the scene screenshot).
#pragma once

#include <string>

#include "ribosome_plugin.h"

namespace graphics {

extern const RibosomeApi* api;
// One line in ribosome.log, as "[graphics] ...".
void Log(const char* fmt, ...);
std::wstring Wide(const char* utf8);

// Supersampling: its device hooks, its Render scale choice and its screenshots. During ribosome_plugin_init;
// false when it could not register them.
bool StartSupersampling();

}  // namespace graphics
