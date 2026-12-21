cmake_minimum_required(VERSION 3.21)
project(Ribosome VERSION 0.1.3 LANGUAGES C CXX)

# Ribosome runs inside the shipped game, a 32-bit Windows program.
if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Build for 32-bit Windows: MSVC with -A Win32, or -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# MSVC: the static runtime (/MT) for everything, the submodules too: no runtime DLL to ship. MinHook's
# cmake_minimum_required predates policy CMP0091, so the policy's default is set for it.
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Luau: git submodule at third_party/luau, pinned to tag 0.743 (git submodule update --init)
if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/luau/CMakeLists.txt)
  message(FATAL_ERROR "third_party/luau is empty: run `git submodule update --init`")
endif()
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUAU_STATIC_CRT ON CACHE BOOL "" FORCE)
add_subdirectory(third_party/luau EXCLUDE_FROM_ALL)

# MinHook: git submodule at third_party/minhook, pinned to tag v1.3.4 (BSD 2-clause)
add_subdirectory(third_party/minhook EXCLUDE_FROM_ALL)

if(MSVC)
  # set above, before the submodules, so they link the same static runtime
else()
  # MinGW: no runtime DLLs to ship alongside ours
  add_link_options(-static -static-libgcc -static-libstdc++)
endif()

# version.dll: the proxy the game loads from its own folder
add_library(ribosome_proxy SHARED src/proxy/version_proxy.cpp src/proxy/version.def)
set_target_properties(ribosome_proxy PROPERTIES OUTPUT_NAME version PREFIX "")
if(NOT MSVC)
  target_link_options(ribosome_proxy PRIVATE -Wl,--enable-stdcall-fixup)
endif()

# ribosome.dll: the extender itself
add_library(ribosome_core SHARED src/core/core.cpp src/core/build.cpp src/core/script.cpp src/core/layers.cpp src/core/d3dhooks.cpp src/core/options.cpp src/core/lang.cpp src/core/screenshot.cpp src/core/functions.cpp src/core/combat.cpp src/core/editor.cpp src/core/appmode.cpp src/core/drive.cpp src/core/hidpi.cpp src/core/handles.cpp src/core/ui.cpp src/core/uitree.cpp src/core/manifest.cpp src/core/plugins.cpp src/core/creations.cpp src/core/planets.cpp src/core/tuning.cpp src/core/world.cpp src/core/gltf.cpp src/core/guard.cpp src/core/crash.cpp src/core/packages.cpp src/flora/flora_build.cpp)
target_include_directories(ribosome_core PRIVATE include src/flora)
if(NOT MSVC)  # the flora build is float-heavy: SSE2, not x87 (MSVC's 32-bit default is SSE2 already)
  set_source_files_properties(src/flora/flora_build.cpp PROPERTIES COMPILE_OPTIONS "-msse2;-mfpmath=sse")
endif()
set_target_properties(ribosome_core PROPERTIES OUTPUT_NAME ribosome PREFIX "")
target_link_libraries(ribosome_core PRIVATE Luau.VM Luau.Compiler Luau.Ast minhook bcrypt advapi32 ole32 shell32 windowscodecs uuid)

# graphics.dll: supersampling, anti-aliasing, sharpening and the borderless window, a native plugin that ships with Ribosome (src/graphics/)
add_library(graphics SHARED src/graphics/graphics.cpp src/graphics/supersample.cpp src/graphics/bake.cpp src/graphics/borderless.c
            src/graphics/wireframe.cpp src/graphics/fps.cpp src/graphics/fpsfix_camera.cpp src/graphics/fpsfix_sim.cpp)
set_target_properties(graphics PROPERTIES PREFIX "")
target_include_directories(graphics PRIVATE include)
target_link_libraries(graphics PRIVATE user32 gdi32)

# the example native plugin (examples/plugins/hello-native): the C interface
add_library(hello_native SHARED examples/plugins/hello-native/hello_native.c)
set_target_properties(hello_native PROPERTIES OUTPUT_NAME hello-native PREFIX "")
target_include_directories(hello_native PRIVATE include)

# install layout, relative to the game's SporeBin or SporebinEP1 folder
install(TARGETS ribosome_proxy RUNTIME DESTINATION .)
install(TARGETS ribosome_core RUNTIME DESTINATION ribosome)
install(TARGETS graphics RUNTIME DESTINATION ribosome/plugins)
install(DIRECTORY mods/ DESTINATION ribosome/mods)
install(FILES types/ribosome.d.luau DESTINATION ribosome/types)
install(FILES include/ribosome_plugin.h DESTINATION ribosome/include)
install(FILES data/functions.tsv data/property-docs.tsv DESTINATION ribosome/data)
install(DIRECTORY lang/ DESTINATION ribosome/lang)
