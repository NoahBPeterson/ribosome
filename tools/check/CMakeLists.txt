# ribosome-check: a native tool (macOS, Linux or Windows), not part of the game DLL.
#   cmake -S tools/check -B build/check && cmake --build build/check
cmake_minimum_required(VERSION 3.21)
project(RibosomeCheck LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/luau luau EXCLUDE_FROM_ALL)
add_executable(ribosome-check ribosome_check.cpp ../../src/core/manifest.cpp)
target_include_directories(ribosome-check PRIVATE ../../src/core)
target_link_libraries(ribosome-check PRIVATE Luau.Analysis Luau.Compiler Luau.VM)
