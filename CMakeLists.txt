cmake_minimum_required(VERSION 3.25)

project(SSXUniverse VERSION 0.0.10 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Microsoft's C++ runtime is part of the program: where it isn't installed the launcher wouldn't start, and couldn't say why.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT MSVC)
  # As on x86 and the PS2: ARM's compilers take char for unsigned, and SSX Online has code of the games' in it.
  add_compile_options(-fsigned-char)
endif()

option(SSX_BUILD_TESTS "Build unit tests" ON)
# A build for testers of what is being worked on: it says so, and keeps its settings, saves, games and sign-in in folders of its own,
# so that a version for players on the same PC never meets them.
option(SSX_DEV_BUILD "A build for testers, apart from the versions for players" OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

# Source files are named in assertions, and so in the program: without the folders of the computer it is built on. SDL's may lie
# elsewhere (FETCHCONTENT_SOURCE_DIR_SDL3).
if(MSVC)
  foreach(dir IN ITEMS "${CMAKE_SOURCE_DIR}" "${CMAKE_BINARY_DIR}" "${FETCHCONTENT_SOURCE_DIR_SDL3}")
    if(dir)
      file(TO_NATIVE_PATH "${dir}/" dir)
      add_compile_options("/d1trimfile:${dir}")
    endif()
  endforeach()
endif()

include(SSXTargetDefaults)
include(Dependencies)
include(Shaders)

add_subdirectory(engine)
add_subdirectory(host)
add_subdirectory(online)
add_subdirectory(games)
add_subdirectory(room)
add_subdirectory(launcher)
# CMake works for the app in app-build/, so app/ holds only the program and its modules (app/CMakeLists.txt).
add_subdirectory(app app-build)

option(SSX_CHARACTER_LAB "Build tools/character_lab, for working on made characters" OFF)
if(SSX_CHARACTER_LAB)
  add_subdirectory(tools/character_lab)
endif()

if(SSX_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
