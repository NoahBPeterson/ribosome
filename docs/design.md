# Design and building

## Three tiers

1. **Scripts (Luau).** The normal way to mod. Sandboxed: no file, process or network access (later, a mod's
   manifest will be able to ask for some, and the player to allow it). Portable to the native ports of the game
   that the [Spore decompilation](https://github.com/NoahBPeterson/spore-decomp) is working towards.
2. **Native plugins.** For mods scripts can't express. A C interface: shared hooks on game functions by name,
   address lookup per game build, new functions for scripts to call, chained hooks on the Direct3D device, render
   layers, hotkeys, settings, drop-downs on the options screen and screenshots. Not sandboxed.
   [`include/ribosome_plugin.h`](../include/ribosome_plugin.h) is the interface, and
   [`examples/plugins/hello-native`](../examples/plugins/hello-native/hello_native.c) shows it: build a 32-bit DLL
   with `ribosome_plugin_init` and put it in `ribosome/plugins/`. Version 2 of the interface is frozen: later
   versions only add to it. [`src/graphics`](../src/graphics/), the graphics plugin, uses the rendering services.
3. **Source changes.** Once the game is rebuilt from source, the largest changes belong in the source.

Game facts (function addresses, class layouts) come from the Spore decompilation, which checks them against the
shipped game.

## Building

Ribosome is a 32-bit Windows DLL, like the game.

```sh
git clone --recursive <this repository>    # or: git submodule update --init
# macOS or Linux, with MinGW-w64 (brew install mingw-w64):
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake -DCMAKE_BUILD_TYPE=Release
# Windows, with Visual Studio 2022:
cmake -S . -B build -A Win32
cmake --build build --config Release
cmake --install build --config Release --prefix "<Spore>/SporeBin"
```

This installs `version.dll` next to `SporeApp.exe`, and `ribosome/` (the extender and its scripts) beside it.

`ribosome-check`, the command-line checker for mods, builds on its own:
`cmake -S tools/check -B build/check && cmake --build build/check` (on macOS, Linux or Windows).
