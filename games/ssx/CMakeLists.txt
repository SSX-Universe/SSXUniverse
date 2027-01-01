# SSX (2000): install-time importer (identification, unpacking, launcher art), and the game module built from the decomp
# (docs/plans/ssx-port.md).
add_library(ssx_game_ssx STATIC
  src/events.cpp
  src/importer.cpp
  src/launcher_style.cpp
  src/lobby_pictures.cpp
  src/options.cpp
)
target_include_directories(ssx_game_ssx PUBLIC include)
target_link_libraries(ssx_game_ssx PUBLIC ssx_install PRIVATE ssx_game_common)
ssx_target_defaults(ssx_game_ssx)

# The game module (ssxgame.dll): the decomp (upstream/ssx, never pushed) prepared by tools/ssx/prepare.py, then
# built by clang as a project of its own (games/ssx/module), as SSX 3's is. LLVM is the one games/ssx3 found
# (SSX_LLVM_DIR). Built only where LLVM and the decomp are both there.
set(ssx1_llvm_version "")
set(ssx1_clang "${SSX_LLVM_DIR}/clang++${CMAKE_EXECUTABLE_SUFFIX}")
if(EXISTS "${ssx1_clang}")
  execute_process(COMMAND "${ssx1_clang}" --version OUTPUT_VARIABLE clang_version ERROR_QUIET)
  string(REGEX MATCH "clang version ([0-9]+\\.[0-9]+\\.[0-9]+)" clang_version "${clang_version}")
  set(ssx1_llvm_version "${CMAKE_MATCH_1}")
endif()
set(SSX1_UPSTREAM_DIR "${CMAKE_SOURCE_DIR}/upstream/ssx" CACHE PATH "The SSX (2000) decomp clone")
set(SSX1_MODULE_TARGET "" CACHE INTERNAL "")
if(NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(STATUS "SSX (2000) module: not built (only Windows and Linux are set up so far)")
elseif(NOT EXISTS "${ssx1_clang}")
  message(STATUS "SSX (2000) module: not built (no LLVM found)")
elseif(NOT EXISTS "${SSX1_UPSTREAM_DIR}/.git")
  message(STATUS "SSX (2000) module: not built (no decomp clone at ${SSX1_UPSTREAM_DIR})")
else()
  message(STATUS "SSX (2000) module: built with clang ${ssx1_llvm_version}")
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  # Shared by every preset, as build/ssx3 is: don't build two presets at the same moment.
  set(SSX1_SHARED_DIR "${CMAKE_SOURCE_DIR}/build/ssx" CACHE PATH
      "Where the SSX (2000) sources are prepared and the module is built, shared by every preset")
  set(ssx1_prepared "${SSX1_SHARED_DIR}/src")
  add_custom_target(ssx1_sources
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_SOURCE_DIR}/tools/ssx/prepare.py" --out "${ssx1_prepared}"
            --upstream "${SSX1_UPSTREAM_DIR}"
    COMMENT "Preparing the SSX (2000) sources"
    VERBATIM)
  if(WIN32)
    set(ssx1_module_file ssxgame.dll)
    set(ssx1_module_tools
      "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/cmake/clang-windows.cmake"
      "-DSSX_LLVM_DIR=${SSX_LLVM_DIR}"
      "-DSSX_LLVM_VERSION=${ssx1_llvm_version}")
    set(ssx1_module_pdb_step
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "<BINARY_DIR>/ssxgame.pdb" "${CMAKE_BINARY_DIR}/pdb")
  else()
    set(ssx1_module_file libssxgame.so)
    # --fresh: when another compiler is picked CMake starts over by itself, but forgets the other options.
    set(ssx1_module_tools --fresh
      "-DCMAKE_C_COMPILER=${SSX_LLVM_DIR}/clang" "-DCMAKE_CXX_COMPILER=${SSX_LLVM_DIR}/clang++")
    if(SSX_SYSROOT)
      list(APPEND ssx1_module_tools "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}" "-DSSX_SYSROOT=${SSX_SYSROOT}" "-DSSX_LLVM_DIR=${SSX_LLVM_DIR}")
    endif()
    set(ssx1_module_pdb_step "")  # its debug information is part of the file itself
  endif()
  include(ExternalProject)
  ExternalProject_Add(ssx1_module
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/module"
    BINARY_DIR "${SSX1_SHARED_DIR}/module"
    CMAKE_GENERATOR Ninja
    CMAKE_ARGS
      "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
      ${ssx1_module_tools}
      "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
      "-DSSX1_GAME_DIR=${ssx1_prepared}/game"
      "-DSSX_HOST_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/host/include"
    BUILD_ALWAYS ON
    INSTALL_COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/app/modules" "${CMAKE_BINARY_DIR}/pdb"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "<BINARY_DIR>/${ssx1_module_file}" "${CMAKE_BINARY_DIR}/app/modules"
      ${ssx1_module_pdb_step}
    DEPENDS ssx1_sources)
  set(SSX1_MODULE_TARGET ssx1_module CACHE INTERNAL "")
endif()
