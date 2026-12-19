# SSX 3 (pilot title). Install-time importer for now; the decomp integration lands here later.
add_library(ssx_game_ssx3 STATIC
  src/importer.cpp
  src/launcher_style.cpp
  src/lui.cpp
  src/events.cpp
  src/options.cpp
)
target_include_directories(ssx_game_ssx3 PUBLIC include)
target_link_libraries(ssx_game_ssx3 PUBLIC ssx_install PRIVATE ssx_game_common)
ssx_target_defaults(ssx_game_ssx3)

# The game module (ssx3game.dll): the decomp (upstream/ssx3, never pushed) prepared by tools/ssx3/prepare.py, then
# built by clang with the decomp's settings as a project of its own (games/ssx3/module). Built only where LLVM, the
# decomp and an installed SSX 3 (for the data the decomp still takes from the retail executable) are all there.
# See docs/adr/0005-decomp-integration.md.
set(SSX_LLVM_DIR "$ENV{SSX_LLVM_DIR}" CACHE PATH "LLVM's bin folder (clang++, lld-link) for game modules built with clang")
set(SSX3_UPSTREAM_DIR "${CMAKE_SOURCE_DIR}/upstream/ssx3" CACHE PATH "The SSX 3 decomp clone")
set(SSX3_RETAIL_ELF "" CACHE FILEPATH "SLUS_207.72 of an installed SSX 3 (empty: looked for in the default library)")
set(ssx3_elf "${SSX3_RETAIL_ELF}")
if(NOT ssx3_elf AND DEFINED ENV{LOCALAPPDATA})
  file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}" local_data)
  file(GLOB ssx3_elf_candidates "${local_data}/SSX Universe/Library/ssx3/*/files/SLUS_207.72")
  if(ssx3_elf_candidates)
    list(GET ssx3_elf_candidates 0 ssx3_elf)
  endif()
endif()

set(SSX3_MODULE_TARGET "" CACHE INTERNAL "")
if(NOT WIN32)
  message(STATUS "SSX 3 module: not built (only Windows is set up so far)")
elseif(NOT EXISTS "${SSX_LLVM_DIR}/clang++.exe")
  message(STATUS "SSX 3 module: not built (set SSX_LLVM_DIR to LLVM's bin folder)")
elseif(NOT EXISTS "${SSX3_UPSTREAM_DIR}/.git")
  message(STATUS "SSX 3 module: not built (no decomp clone at ${SSX3_UPSTREAM_DIR})")
elseif(NOT ssx3_elf)
  message(STATUS "SSX 3 module: not built (install SSX 3 first, or set SSX3_RETAIL_ELF)")
else()
  message(STATUS "SSX 3 module: built with ${SSX_LLVM_DIR}, retail data from ${ssx3_elf}")
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  # One prepared tree and one module build for every preset: the module is built optimised whatever the preset
  # (see CMAKE_BUILD_TYPE below), so debug and release would only prepare and compile the same thing twice. Each
  # preset copies the finished DLL into its own app/modules. Don't build two presets at the same moment: they share
  # this folder.
  set(SSX3_SHARED_DIR "${CMAKE_SOURCE_DIR}/build/ssx3" CACHE PATH
      "Where the SSX 3 sources are prepared and the module is built, shared by every preset")
  set(ssx3_prepared "${SSX3_SHARED_DIR}/src")
  # Runs every build; prepare.py does nothing when its inputs have not changed.
  add_custom_target(ssx3_sources
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/ssx3/prepare.py" --out "${ssx3_prepared}"
            --upstream "${SSX3_UPSTREAM_DIR}" --elf "${ssx3_elf}"
    COMMENT "Preparing the SSX 3 sources"
    VERBATIM)
  include(ExternalProject)
  ExternalProject_Add(ssx3_module
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/module"
    BINARY_DIR "${SSX3_SHARED_DIR}/module"
    CMAKE_GENERATOR Ninja
    CMAKE_ARGS
      "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
      "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/cmake/clang-windows.cmake"
      "-DSSX_LLVM_DIR=${SSX_LLVM_DIR}"
      # Optimised in every configuration: the game has to keep its frame rate.
      "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
      "-DSSX3_GAME_DIR=${ssx3_prepared}/game"
      "-DSSX_HOST_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/host/include"
    BUILD_ALWAYS ON
    INSTALL_COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/app/modules"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "<BINARY_DIR>/ssx3game.dll" "<BINARY_DIR>/ssx3game.pdb"
              "${CMAKE_BINARY_DIR}/app/modules"
    DEPENDS ssx3_sources)
  set(SSX3_MODULE_TARGET ssx3_module CACHE INTERNAL "")
endif()

# SSX 3 in SSX Online: apart from the game module above, which it neither uses nor changes.
add_subdirectory(online)
