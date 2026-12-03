/* ribosome_plugin.h: the C interface for Ribosome's native plugins.

   A native plugin is a 32-bit Windows DLL in the game's ribosome\plugins\ folder. Ribosome loads each one at
   startup, before the mods' scripts run, and calls its export

       __declspec(dllexport) int ribosome_plugin_init(const RibosomeApi* api);

   once, on the thread that starts Ribosome. Return 0 to stay loaded; anything else unloads the plugin (say why
   with api->log first). Keep `api`: it stays valid for the life of the process.

   Plugins are not sandboxed: they run with the game's rights, like any DLL. Scripts are the normal way to mod
   Spore; a plugin is for what scripts can't do (new rendering, game code a script has no event for).

   Rules:
   - Hook game functions only through api->hook. Ribosome owns every hook: hooks on one function chain (the newest
     runs first), and each is checked against the decompilation's fingerprint before it goes in.
   - Game addresses: api->find_function by name, from the decompilation's names (data\functions.tsv). It returns
     the live address in this process, already checked; api->live turns a link-time address (image base
     0x400000) into the live one, for the data the name table doesn't cover.
   - Callbacks (frame, device reset, script functions) run on the game's main thread.
   - Strings are UTF-8. Ribosome copies every string it is given; the plugin keeps ownership of its own.

   Versioning: api->version is RIBOSOME_API_VERSION of the Ribosome that loaded the plugin, and api->size the size
   of its RibosomeApi. Later versions only add fields at the end, so a plugin built against an older header works
   with a newer Ribosome. A plugin that needs a newer field checks api->size first (RIBOSOME_API_HAS). */
#ifndef RIBOSOME_PLUGIN_H
#define RIBOSOME_PLUGIN_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RIBOSOME_API_VERSION 2

/* ---- values passed between scripts and a plugin's script functions ---- */
typedef enum RibosomeValueType {
    RIBOSOME_NIL = 0,
    RIBOSOME_BOOLEAN = 1,
    RIBOSOME_NUMBER = 2,
    RIBOSOME_STRING = 3
} RibosomeValueType;

typedef struct RibosomeValue {
    int type;            /* RibosomeValueType */
    int boolean;         /* RIBOSOME_BOOLEAN: 0 or 1 */
    double number;       /* RIBOSOME_NUMBER */
    const char* string;  /* RIBOSOME_STRING: UTF-8, `length` bytes (an argument's is also 0-terminated) */
    size_t length;
} RibosomeValue;

/* A function scripts call as plugins["<plugin>"].<name>(...). `args` holds the call's arguments (a table,
   function or handle arrives as nil). Set *result (it starts as nil); a string result is copied when the
   function returns, so it may point into the plugin's own buffer. To raise a script error instead, write a
   message into `error` (at most errorSize bytes, 0-terminated) and return nonzero. */
typedef int (*RibosomeScriptFunction)(void* user, const RibosomeValue* args, int count, RibosomeValue* result,
                                      char* error, size_t errorSize);

/* Called once per frame, right after the game presents it, with the IDirect3DDevice9*. */
typedef void (*RibosomeFrameCallback)(void* user, void* device);

/* Called around IDirect3DDevice9::Reset (a resolution change, a lost device, Ribosome's own supersampling
   change): `before` is the moment to release D3DPOOL_DEFAULT resources, `after` to recreate them. */
typedef void (*RibosomeResetCallback)(void* user, void* device, int before);

/* (version 2) A render layer's drawing: called by Spore's renderer, in layer-number order with the game's own
   layers, with the IDirect3DDevice9*. Leave the device as it was found (RenderWare caches its state: a state
   block is the easy way). */
typedef void (*RibosomeLayerCallback)(void* user, void* device);

/* (version 2) A hotkey was pressed (once per press, not while held), on the game's main thread. */
typedef void (*RibosomeHotkeyCallback)(void* user);

/* (version 2) The player picked another item of a choice on the options screen; `value` is its index. Ribosome
   has already stored it. */
typedef void (*RibosomeChoiceCallback)(void* user, int value);

/* (version 2) A drop-down on the options screen's Image quality tab, below Ribosome's own rows, in the order
   plugins add them. Its value is an item's index, stored in ribosome.ini as `key` in the plugin's section (the
   same value api->setting reads). Strings are UTF-8, in the game's language (api->locale); an item "#low",
   "#medium" or "#high" shows the game's own word for that quality level. */
typedef struct RibosomeChoice {
    const char* key;            /* ribosome.ini key, e.g. "antialiasing" */
    const char* label;          /* the row's label, e.g. "Anti-aliasing" */
    const char* const* items;   /* the drop-down's items */
    int count;                  /* how many (at most 16) */
    int fallback;               /* the value while ribosome.ini has none */
    RibosomeChoiceCallback changed;  /* may be NULL */
    void* user;
} RibosomeChoice;

typedef struct RibosomeApi {
    uint32_t size;     /* sizeof(RibosomeApi) in the Ribosome that loaded the plugin */
    uint32_t version;  /* RIBOSOME_API_VERSION of that Ribosome */

    const char* ribosome_version; /* "0.1.0" */
    const char* game;             /* "Spore" or "Galactic Adventures" */
    const char* store;            /* "Steam", "GOG" */
    const char* build;            /* the address table's build id: "spore-2024", "ga-2024" */
    const char* plugin;           /* this plugin's name: its file name without .dll */

    /* One line in ribosome.log, as "[<plugin>] message". */
    void (*log)(const char* plugin, const char* message);

    /* The live address of the game function with this name (and declaration, when overloads share a name;
       else NULL), checked against its fingerprint; 0 when this build doesn't have it or the bytes differ. */
    uintptr_t (*find_function)(const char* name, const char* declaration);
    /* A link-time address (image base 0x400000) as it is in this process. */
    uintptr_t (*live)(uintptr_t link_time_address);

    /* Hook a game function by name: `detour` runs instead of it (same calling convention), and *original
       receives what the detour calls to go on. Returns 0 on success; the log says why it failed. */
    int (*hook)(const char* plugin, const char* name, const char* declaration, void* detour, void** original);

    /* The game's IDirect3DDevice9*, or NULL before it exists. */
    void* (*device)(void);
    /* Frame and reset callbacks; return 0 on success. */
    int (*on_frame)(const char* plugin, RibosomeFrameCallback callback, void* user);
    int (*on_reset)(const char* plugin, RibosomeResetCallback callback, void* user);

    /* Add plugins["<plugin>"].<name> for scripts. Only during ribosome_plugin_init (scripts start right after);
       returns 0 on success. */
    int (*add_script_function)(const char* plugin, const char* name, RibosomeScriptFunction function, void* user);

    /* ---- version 2 (check RIBOSOME_API_HAS(api, home) before using these) ---- */
    const char* home;    /* the ribosome folder (UTF-8, ends with a backslash) */
    const char* locale;  /* the game's language, lower case: "en-us", "fr-fr", "zh-cn" */

    /* An integer from ribosome.ini, in the section named after the plugin ([<plugin>]); `fallback` when absent.
       set_setting stores one there. Any thread. */
    int (*setting)(const char* plugin, const char* key, int fallback);
    void (*set_setting)(const char* plugin, const char* key, int value);

    /* Add a render layer: `number` places it among Spore's layers (29 is after the 3D scene and its effects,
       before the UI, 30). Registered as soon as the renderer exists. One plugin layer per number. Only during
       ribosome_plugin_init; returns 0 on success. */
    int (*add_render_layer)(const char* plugin, uint32_t number, RibosomeLayerCallback callback, void* user);

    /* A key for the player, as scripts write keys ("Ctrl+Shift+A"); `what` names it in messages ("cycles
       anti-aliasing"). Mods can't bind it. Fires only while the game's window is in front. Only during
       ribosome_plugin_init; returns 0 on success (nonzero when the key is taken or malformed, said in the log). */
    int (*add_hotkey)(const char* plugin, const char* keys, const char* what, RibosomeHotkeyCallback callback,
                      void* user);

    /* A drop-down on the Image quality tab (RibosomeChoice). Only during ribosome_plugin_init; returns 0 on
       success. */
    int (*add_choice)(const char* plugin, const RibosomeChoice* choice);

    /* While set (nonzero) on the calling thread, render-target textures the plugin creates keep the size it asks
       for. Otherwise Ribosome's supersampling enlarges screen-sized ones, as it does the game's. */
    void (*exempt_from_supersampling)(int exempt);
    /* The backbuffer's size (the screen-sized render targets' size); 0 before the device exists. */
    int (*backbuffer_size)(unsigned* width, unsigned* height);
} RibosomeApi;

#define RIBOSOME_API_HAS(api, field) \
    ((api)->size >= offsetof(RibosomeApi, field) + sizeof(((RibosomeApi*)0)->field))

typedef int (*RibosomePluginInit)(const RibosomeApi* api);

#ifdef __cplusplus
}
#endif

#endif
