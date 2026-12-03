/* hello-native: an example native plugin. It uses the basic parts of the C interface once each: the log, a
   function looked up by name, a hook (on SP::cApp::SwitchMode, the app mode switches), the frame and reset
   callbacks, and two script functions, which examples/plugin-test calls:
       plugins["hello-native"].add(2, 3)  --> 5
       plugins["hello-native"].stats()    --> "312 frames, 2 mode switches, 0 resets"
   Build it with Ribosome (the hello_native target); put hello-native.dll in the game's ribosome\plugins\.
   The rendering services (render layers, device hooks, settings, keys, options-screen choices, screenshots)
   are used by the graphics plugin, src/graphics/. */
#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

#include "ribosome_plugin.h"

static const RibosomeApi* api;
static unsigned frames, switches, resets;

typedef void(__fastcall* SwitchModeFn)(void* app, void* edx, int index);
static SwitchModeFn original_switch_mode;

static void say(const char* fmt, ...)
{
    char line[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof line, fmt, args);
    va_end(args);
    api->log(api->plugin, line);
}

static void __fastcall switch_mode(void* app, void* edx, int index)
{
    original_switch_mode(app, edx, index);
    ++switches;
    say("app mode switch %u (index %d)", switches, index);
}

static void on_frame(void* user, void* device)
{
    (void)user;
    if (++frames == 1)
        say("first frame, device %p", device);
}

static void on_reset(void* user, void* device, int before)
{
    (void)user;
    if (!before)
        say("device %p reset (%u so far)", device, ++resets);
}

static int add(void* user, const RibosomeValue* args, int count, RibosomeValue* result, char* error, size_t size)
{
    (void)user;
    if (count != 2 || args[0].type != RIBOSOME_NUMBER || args[1].type != RIBOSOME_NUMBER) {
        snprintf(error, size, "add takes two numbers");
        return 1;
    }
    result->type = RIBOSOME_NUMBER;
    result->number = args[0].number + args[1].number;
    return 0;
}

static int stats(void* user, const RibosomeValue* args, int count, RibosomeValue* result, char* error, size_t size)
{
    static char text[128];
    (void)user, (void)args, (void)count, (void)error, (void)size;
    snprintf(text, sizeof text, "%u frames, %u mode switches, %u resets", frames, switches, resets);
    result->type = RIBOSOME_STRING;
    result->string = text;
    return 0;
}

__declspec(dllexport) int ribosome_plugin_init(const RibosomeApi* ribosome)
{
    api = ribosome;
    say("hello from a native plugin: Ribosome %s, API %u, %s (%s), build %s", api->ribosome_version, api->version,
        api->game, api->store, api->build);
    say("SP::cApp::SwitchMode is at %p", (void*)api->find_function("SP::cApp::SwitchMode", NULL));
    if (api->hook(api->plugin, "SP::cApp::SwitchMode", NULL, (void*)switch_mode, (void**)&original_switch_mode))
        say("couldn't hook SP::cApp::SwitchMode");
    api->on_frame(api->plugin, on_frame, NULL);
    api->on_reset(api->plugin, on_reset, NULL);
    api->add_script_function(api->plugin, "add", add, NULL);
    api->add_script_function(api->plugin, "stats", stats, NULL);
    return 0;
}
