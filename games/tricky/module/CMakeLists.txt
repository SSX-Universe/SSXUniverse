# The SSX Tricky game module (trickygame.dll): the decomp's code, prepared by tools/tricky/prepare.py, plus the port in
# games/tricky/port, built with clang. A project of its own because the launcher builds with MSVC; the launcher's build
# runs this one (games/tricky/CMakeLists.txt). After SSX 3's (games/ssx3/module/CMakeLists.txt).
cmake_minimum_required(VERSION 3.25)
project(trickygame LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)  # what a library is made of on Linux
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)

set(TRICKY_GAME_DIR "" CACHE PATH "The prepared game tree (<prepare.py --out>/game)")
set(SSX_HOST_INCLUDE_DIR "" CACHE PATH "host/include of SSX Universe")
if(NOT EXISTS "${TRICKY_GAME_DIR}/sources.cmake")
    message(FATAL_ERROR "TRICKY_GAME_DIR (${TRICKY_GAME_DIR}) is not a prepared game tree: run tools/tricky/prepare.py")
endif()

get_filename_component(TRICKY_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(TRICKY_PORT_DIR ${TRICKY_DIR}/port)

include(${TRICKY_GAME_DIR}/sources.cmake)
include(${TRICKY_DIR}/decomp/excluded_units.cmake)
list(REMOVE_ITEM TRICKY_GAME_SOURCES ${TRICKY_EXCLUDED_UNITS})

# The port's code that implements game interfaces builds with the game's settings and headers (as SSX 3's port/game).
file(GLOB TRICKY_PORT_GAME_SOURCES CONFIGURE_DEPENDS ${TRICKY_PORT_DIR}/game/*.cpp)

add_library(tricky_game_code OBJECT ${TRICKY_GAME_SOURCES} ${TRICKY_PORT_GAME_SOURCES})
# The game's own headers are found only for "quoted" includes: some have the names of the C library's (math.h,
# string.h, stdio.h, stdarg.h), and <angled> ones must reach the real ones.
target_compile_options(tricky_game_code PRIVATE
    "-iquote${TRICKY_GAME_DIR}/include"
    "-iquote${TRICKY_GAME_DIR}/src"
    "-include${TRICKY_PORT_DIR}/include/ps2/compat.h"
    -fno-exceptions
    -fno-strict-aliasing
    -fwrapv
    -ffp-contract=off
    -w
    -Wno-c++11-narrowing
    -fno-threadsafe-statics
    -fno-c++-static-destructors
    # GCC-like member-function pointers, as in SSX 3's module.
    $<$<PLATFORM_ID:Windows>:SHELL:-Xclang -fms-memptr-rep=virtual>)
target_include_directories(tricky_game_code PRIVATE ${TRICKY_PORT_DIR}/include ${TRICKY_PORT_DIR} ${SSX_HOST_INCLUDE_DIR})
target_compile_definitions(tricky_game_code PRIVATE VERSION_US SKIP_ASM TRICKY_WITH_GAME=1 _CRT_SECURE_NO_WARNINGS
    _HAS_EXCEPTIONS=0)

# What the game names and nothing defines yet: each is a stub that says which and stops (port/host/module.cpp,
# tricky_missing). The list is the linker's, kept in port/missing_symbols.txt.
set(missing_list "${TRICKY_PORT_DIR}/missing_symbols.txt")
set(missing_asm "${CMAKE_CURRENT_BINARY_DIR}/missing.S")
add_custom_command(OUTPUT "${missing_asm}"
    COMMAND "${CMAKE_COMMAND}" "-DLIST=${missing_list}" "-DOUT=${missing_asm}" "-DELF=$<NOT:$<PLATFORM_ID:Windows>>"
            -P "${CMAKE_CURRENT_LIST_DIR}/missing.cmake"
    DEPENDS "${missing_list}" "${CMAKE_CURRENT_LIST_DIR}/missing.cmake")

add_library(trickygame SHARED
    ${TRICKY_PORT_DIR}/core/arena.cpp
    ${TRICKY_PORT_DIR}/core/ref32.cpp
    ${TRICKY_PORT_DIR}/core/sys_alloc.cpp
    ${TRICKY_PORT_DIR}/core/threads.cpp
    ${TRICKY_PORT_DIR}/core/workers.cpp
    ${TRICKY_PORT_DIR}/vfs/game_files.cpp
    ${TRICKY_PORT_DIR}/sce/libc_native.cpp
    ${TRICKY_PORT_DIR}/sce/sif_native.cpp
    ${TRICKY_PORT_DIR}/host/module.cpp
    "${missing_asm}"
    $<TARGET_OBJECTS:tricky_game_code>)
target_include_directories(trickygame PRIVATE ${TRICKY_PORT_DIR}/include ${SSX_HOST_INCLUDE_DIR})
target_compile_definitions(trickygame PRIVATE TRICKY_WITH_GAME=1 _CRT_SECURE_NO_WARNINGS _HAS_EXCEPTIONS=0)
target_compile_options(trickygame PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
if(WIN32)
    # /demangle:no: the names of missing symbols as port/missing_symbols.txt keeps them.
    target_link_options(trickygame PRIVATE -fuse-ld=lld "LINKER:/errorlimit:0" "LINKER:/DEBUG" "LINKER:/PDBALTPATH:trickygame.pdb" "LINKER:/demangle:no")
else()
    # As SSX 3's (games/ssx3/module/CMakeLists.txt): the module's own names stay its own, and so does its C++ library.
    get_filename_component(SSX_MODULE_MAP "${CMAKE_CURRENT_LIST_DIR}/../../../cmake/game-module.map" ABSOLUTE)
    target_link_options(trickygame PRIVATE -fuse-ld=lld "LINKER:--error-limit=0" "LINKER:-z,defs" "LINKER:-z,now"
        "LINKER:-Bsymbolic" "LINKER:--version-script=${SSX_MODULE_MAP}" -static-libstdc++)
    set_target_properties(trickygame PROPERTIES LINK_DEPENDS "${SSX_MODULE_MAP}")
endif()
