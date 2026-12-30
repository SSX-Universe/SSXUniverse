# Third-party dependencies. Versions are pinned; see third_party/README.md for sources and licences.
include(FetchContent)

# --- SDL3: platform layer (window, input, gamepads) and SDL_GPU (rendering). ---
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
  SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG        release-3.4.20
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(SDL3)
include(PatchSdl)
ssx_patch_sdl("${sdl3_SOURCE_DIR}")

if(TARGET SDL3::SDL3)
  set(SSX_SDL3_TARGET SDL3::SDL3)
else()
  set(SSX_SDL3_TARGET SDL3::SDL3-static)
endif()

# Rendering goes through SDL_GPU (part of SDL3 above); no separate graphics SDK is linked.
# The Vulkan SDK is still needed at build time for dxc (cmake/Shaders.cmake).

# --- Linux: the system's own https client and cryptography, as WinHTTP and BCrypt are on Windows (engine/platform/src/http.cpp). ---
# Its libraries and not copies of ours, so that they are kept safe with the system and know its certificates.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(CURL 7.88 REQUIRED)
  find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)
endif()

# --- stb single-header libraries, vendored. ---
add_library(ssx_stb INTERFACE)
target_include_directories(ssx_stb INTERFACE "${CMAKE_SOURCE_DIR}/third_party/stb")
