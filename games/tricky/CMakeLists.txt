# SSX Tricky: install-time importer (identification, unpacking, launcher art), and the game module built from the
# decomp (docs/plans/tricky-port.md, docs/adr/0007-tricky-decomp-integration.md).
add_library(ssx_game_tricky STATIC
  src/events.cpp
  src/importer.cpp
  src/levels.cpp
  src/style_sounds.cpp
  src/options.cpp
)
target_include_directories(ssx_game_tricky PUBLIC include)
target_link_libraries(ssx_game_tricky PUBLIC ssx_install PRIVATE ssx_game_common)
ssx_target_defaults(ssx_game_tricky)

# The game module (trickygame.dll): the decomp (upstream/tricky, never pushed) prepared by tools/tricky/prepare.py, then
# built by clang as a project of its own (games/tricky/module), as SSX 3's is. LLVM is the one games/ssx3 found
# (SSX_LLVM_DIR). Built only where LLVM and the decomp are both there.
set(tricky_llvm_version "")
if(EXISTS "${SSX_LLVM_DIR}/clang++.exe")
  execute_process(COMMAND "${SSX_LLVM_DIR}/clang++.exe" --version OUTPUT_VARIABLE clang_version ERROR_QUIET)
  string(REGEX MATCH "clang version ([0-9]+\\.[0-9]+\\.[0-9]+)" clang_version "${clang_version}")
  set(tricky_llvm_version "${CMAKE_MATCH_1}")
endif()
set(TRICKY_UPSTREAM_DIR "${CMAKE_SOURCE_DIR}/upstream/tricky" CACHE PATH "The SSX Tricky decomp clone")
set(TRICKY_MODULE_TARGET "" CACHE INTERNAL "")
if(NOT WIN32)
  message(STATUS "SSX Tricky module: not built (only Windows is set up so far)")
elseif(NOT EXISTS "${SSX_LLVM_DIR}/clang++.exe")
  message(STATUS "SSX Tricky module: not built (no LLVM found)")
elseif(NOT EXISTS "${TRICKY_UPSTREAM_DIR}/.git")
  message(STATUS "SSX Tricky module: not built (no decomp clone at ${TRICKY_UPSTREAM_DIR})")
else()
  message(STATUS "SSX Tricky module: built with clang ${tricky_llvm_version}")
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  # Shared by every preset, as build/ssx3 is: don't build two presets at the same moment.
  set(TRICKY_SHARED_DIR "${CMAKE_SOURCE_DIR}/build/tricky" CACHE PATH
      "Where the SSX Tricky sources are prepared and the module is built, shared by every preset")
  set(tricky_prepared "${TRICKY_SHARED_DIR}/src")
  add_custom_target(tricky_sources
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/tricky/prepare.py" --out "${tricky_prepared}"
            --upstream "${TRICKY_UPSTREAM_DIR}"
    COMMENT "Preparing the SSX Tricky sources"
    VERBATIM)
  include(ExternalProject)
  ExternalProject_Add(tricky_module
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/module"
    BINARY_DIR "${TRICKY_SHARED_DIR}/module"
    CMAKE_GENERATOR Ninja
    CMAKE_ARGS
      "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
      "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/cmake/clang-windows.cmake"
      "-DSSX_LLVM_DIR=${SSX_LLVM_DIR}"
      "-DSSX_LLVM_VERSION=${tricky_llvm_version}"
      "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
      "-DTRICKY_GAME_DIR=${tricky_prepared}/game"
      "-DSSX_HOST_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/host/include"
    BUILD_ALWAYS ON
    INSTALL_COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/app/modules" "${CMAKE_BINARY_DIR}/pdb"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "<BINARY_DIR>/trickygame.dll" "${CMAKE_BINARY_DIR}/app/modules"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "<BINARY_DIR>/trickygame.pdb" "${CMAKE_BINARY_DIR}/pdb"
    DEPENDS tricky_sources)
  set(TRICKY_MODULE_TARGET tricky_module CACHE INTERNAL "")
endif()
