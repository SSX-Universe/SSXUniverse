# The SSX 3 game module (ssx3game.dll): the decomp's code, prepared by tools/ssx3/prepare.py, plus the native port in
# games/ssx3/port, built with clang and the decomp's settings. A project of its own because the launcher builds with
# MSVC; the launcher's build runs this one (games/ssx3/CMakeLists.txt). Based on SSX3AR's CMakeLists.txt and
# port/CMakeLists.txt.
cmake_minimum_required(VERSION 3.25)
project(ssx3game LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)  # what a library is made of on Linux
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)  # inside the module, as in the launcher (../../../CMakeLists.txt)

set(SSX3_GAME_DIR "" CACHE PATH "The prepared game tree (<prepare.py --out>/game)")
set(SSX_HOST_INCLUDE_DIR "" CACHE PATH "host/include of SSX Universe")
if(NOT EXISTS "${SSX3_GAME_DIR}/sources.cmake")
    message(FATAL_ERROR "SSX3_GAME_DIR (${SSX3_GAME_DIR}) is not a prepared game tree: run tools/ssx3/prepare.py")
endif()

get_filename_component(SSX3_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(SSX3_PORT_DIR ${SSX3_DIR}/port)

# The decomp's translation units, less the ones the port replaces (PS2 drivers, IOP, the GS back end).
include(${SSX3_GAME_DIR}/sources.cmake)
include(${SSX3_DIR}/decomp/excluded_units.cmake)
list(REMOVE_ITEM SSX3_GAME_SOURCES ${SSX3_EXCLUDED_UNITS})

# C units that read the sound library's state through snd.h, which is C++: compiled as C++ (their functions keep
# the linkage snd.h declares).
set(SSX3_C_AS_CXX_UNITS
    ${SSX3_GAME_DIR}/src/snd/cmn/spoutlat.c
    ${SSX3_GAME_DIR}/src/snd/mix/smixfram.c
    ${SSX3_GAME_DIR}/src/snd/mix/smixhip.c)
set_source_files_properties(${SSX3_C_AS_CXX_UNITS} PROPERTIES LANGUAGE CXX)

# The port's code that implements game interfaces builds with the game's settings.
file(GLOB SSX3_PORT_GAME_SOURCES CONFIGURE_DEPENDS ${SSX3_PORT_DIR}/game/*.cpp)
list(REMOVE_ITEM SSX3_PORT_GAME_SOURCES ${SSX3_PORT_DIR}/game/debugwatch.cpp)

add_library(ssx3_game_code OBJECT ${SSX3_GAME_SOURCES} ${SSX3_PORT_GAME_SOURCES})
# games/ssx3/port is on the path too: the game's units that log name core/log.h.
target_include_directories(ssx3_game_code PRIVATE
    ${SSX3_PORT_DIR}/include
    ${SSX3_GAME_DIR}/include
    ${SSX3_GAME_DIR}/src
    ${SSX3_PORT_DIR}
    ${SSX_HOST_INCLUDE_DIR})
target_compile_definitions(ssx3_game_code PRIVATE VERSION_US SKIP_ASM SSX3AR_WITH_GAME=1 _CRT_SECURE_NO_WARNINGS
    _HAS_EXCEPTIONS=0)
target_compile_options(ssx3_game_code PRIVATE
    "SHELL:-include ps2/compat.h"
    -fno-exceptions
    -fno-strict-aliasing
    -fwrapv
    -ffp-contract=off
    -w
    -Wno-error
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
    # The game's global objects are never destroyed. The PS2 never did it with a race still going, as happens when the
    # player leaves one, and they would reach for things that are gone; unloading the module frees everything anyway.
    $<$<COMPILE_LANGUAGE:CXX>:-fno-c++-static-destructors>
    # The decomp's C units still pass loosely typed pointers between functions whose types aren't settled; harmless
    # here, every game address is below 2 GB. Implicit function declarations stay errors (they would truncate
    # returned pointers).
    $<$<COMPILE_LANGUAGE:C>:-Wno-error=incompatible-pointer-types -Wno-error=int-conversion>
    # As on the PS2 and on x86; ARM's compilers take char for unsigned.
    -fsigned-char
    # Microsoft's C++ ABI sizes member-function pointers by class; give them all the general (GCC-like)
    # representation so the game's casts between member pointer types work.
    $<$<AND:$<PLATFORM_ID:Windows>,$<COMPILE_LANGUAGE:CXX>>:-Xclang -fms-memptr-rep=virtual>)

add_library(ssx3game SHARED
    ${SSX3_PORT_DIR}/core/arena.cpp
    ${SSX3_PORT_DIR}/core/ref32.cpp
    ${SSX3_PORT_DIR}/core/sys_alloc.cpp
    ${SSX3_PORT_DIR}/core/threads.cpp
    ${SSX3_PORT_DIR}/core/workers.cpp
    ${SSX3_PORT_DIR}/vfs/game_files.cpp
    ${SSX3_PORT_DIR}/sce/cdvd.cpp
    ${SSX3_PORT_DIR}/sce/libc.cpp
    ${SSX3_PORT_DIR}/host/module.cpp
    $<TARGET_OBJECTS:ssx3_game_code>)
target_include_directories(ssx3game PRIVATE
    ${SSX3_PORT_DIR}/include
    ${SSX3_GAME_DIR}/include
    ${SSX_HOST_INCLUDE_DIR})
target_compile_definitions(ssx3game PRIVATE SSX3AR_WITH_GAME=1 _CRT_SECURE_NO_WARNINGS _HAS_EXCEPTIONS=0)
target_compile_options(ssx3game PRIVATE -fno-exceptions -fsigned-char)
if(WIN32)
    # /errorlimit:0 reports every unresolved symbol, not just the first 20.
    target_link_options(ssx3game PRIVATE -fuse-ld=lld "LINKER:/errorlimit:0" "LINKER:/DEBUG" "LINKER:/PDBALTPATH:ssx3game.pdb")
else()
    # The module's own names stay its own (-Bsymbolic): the game replaces operator new, and its functions share names
    # with other libraries'.
    target_link_options(ssx3game PRIVATE "LINKER:--error-limit=0" "LINKER:-Bsymbolic" "LINKER:--exclude-libs,ALL")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        get_filename_component(SSX_MODULE_MAP "${CMAKE_CURRENT_LIST_DIR}/../../../cmake/game-module.map" ABSOLUTE)
        # The C++ library goes inside the module, as on Windows and Android: the system's allocates with the system's
        # operator new, and the game would free that with its own. libgcc stays the system's (no -static-libgcc).
        target_link_options(ssx3game PRIVATE -fuse-ld=lld "LINKER:-z,defs" "LINKER:-z,now" -static-libstdc++
            "LINKER:--version-script=${SSX_MODULE_MAP}")  # only the module's entry point is seen from outside
        set_target_properties(ssx3game PROPERTIES LINK_DEPENDS "${SSX_MODULE_MAP}")
    endif()
endif()
