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
# built by clang with the decomp's settings as a project of its own (games/ssx3/module). Built only where LLVM and the
# decomp are both there: nothing is read from the game to build it.
# See docs/adr/0005-decomp-integration.md.
# LLVM is found by itself: SSX_LLVM_DIR (or the environment variable of that name) when set, else clang++ on the PATH,
# else Visual Studio's own clang (the installer's "C++ Clang tools for Windows"), else LLVM's usual install folder.
# On Linux: SSX_LLVM_DIR, else the clang the launcher is built with, else clang++ on the PATH.
set(ssx_llvm_dir_help "LLVM's bin folder (clang++, and lld-link or ld.lld) for game modules built with clang")
set(SSX_LLVM_DIR "$ENV{SSX_LLVM_DIR}" CACHE PATH "${ssx_llvm_dir_help}")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT EXISTS "${SSX_LLVM_DIR}/clang++")
  if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set(ssx_path_clang "${CMAKE_CXX_COMPILER}")
  else()
    find_program(ssx_path_clang clang++ NO_CACHE)
  endif()
  if(ssx_path_clang)
    get_filename_component(path_clang_dir "${ssx_path_clang}" DIRECTORY)
    set(SSX_LLVM_DIR "${path_clang_dir}" CACHE PATH "${ssx_llvm_dir_help}" FORCE)
  endif()
endif()
if(WIN32 AND NOT EXISTS "${SSX_LLVM_DIR}/clang++.exe")
  set(llvm_candidates "")
  find_program(ssx_path_clang clang++ NO_CACHE)
  if(ssx_path_clang)
    get_filename_component(path_clang_dir "${ssx_path_clang}" DIRECTORY)
    list(APPEND llvm_candidates "${path_clang_dir}")
  endif()
  set(program_files_x86 "ProgramFiles(x86)")
  set(vswhere "$ENV{${program_files_x86}}/Microsoft Visual Studio/Installer/vswhere.exe")
  if(EXISTS "${vswhere}")
    execute_process(COMMAND "${vswhere}" -products * -property installationPath
                    OUTPUT_VARIABLE vs_paths OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    string(REPLACE "\n" ";" vs_paths "${vs_paths}")
    foreach(vs IN LISTS vs_paths)
      string(STRIP "${vs}" vs)
      file(TO_CMAKE_PATH "${vs}" vs)
      list(APPEND llvm_candidates "${vs}/VC/Tools/Llvm/x64/bin")
    endforeach()
  endif()
  file(TO_CMAKE_PATH "$ENV{ProgramFiles}" program_files)
  list(APPEND llvm_candidates "${program_files}/LLVM/bin")
  foreach(dir IN LISTS llvm_candidates)
    if(EXISTS "${dir}/clang++.exe" AND EXISTS "${dir}/lld-link.exe" AND EXISTS "${dir}/llvm-ar.exe")
      set(SSX_LLVM_DIR "${dir}" CACHE PATH "${ssx_llvm_dir_help}" FORCE)
      break()
    endif()
  endforeach()
endif()
set(SSX_LLVM_VERSION "")
set(ssx_clang "${SSX_LLVM_DIR}/clang++${CMAKE_EXECUTABLE_SUFFIX}")
if(EXISTS "${ssx_clang}")
  execute_process(COMMAND "${ssx_clang}" --version OUTPUT_VARIABLE clang_version ERROR_QUIET)
  string(REGEX MATCH "clang version ([0-9]+\\.[0-9]+\\.[0-9]+)" clang_version "${clang_version}")
  set(SSX_LLVM_VERSION "${CMAKE_MATCH_1}")
endif()
set(SSX3_UPSTREAM_DIR "${CMAKE_SOURCE_DIR}/upstream/ssx3" CACHE PATH "The SSX 3 decomp clone")
set(SSX3_MODULE_TARGET "" CACHE INTERNAL "")
if(NOT WIN32 AND NOT ANDROID AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(STATUS "SSX 3 module: not built (only Windows, Linux and Android are set up so far)")
elseif(NOT ANDROID AND NOT EXISTS "${ssx_clang}")
  message(STATUS "SSX 3 module: not built (no LLVM found: install it, or set SSX_LLVM_DIR to its bin folder)")
elseif(NOT EXISTS "${SSX3_UPSTREAM_DIR}/.git")
  message(STATUS "SSX 3 module: not built (no decomp clone at ${SSX3_UPSTREAM_DIR})")
else()
  if(ANDROID)
    # The NDK's own clang (docs/adr/0008-android.md).
    message(STATUS "SSX 3 module: built with the NDK for ${ANDROID_ABI}")
    set(ssx3_module_file libssx3game.so)
    set(ssx3_module_dir module-android-${ANDROID_ABI})
    set(ssx3_module_tools
      "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}" "-DANDROID_ABI=${ANDROID_ABI}"
      "-DANDROID_PLATFORM=${ANDROID_PLATFORM}" "-DANDROID_STL=c++_static")
  elseif(NOT WIN32)
    message(STATUS "SSX 3 module: built with clang ${SSX_LLVM_VERSION} from ${SSX_LLVM_DIR}")
    set(ssx3_module_file libssx3game.so)
    set(ssx3_module_dir module)
    # --fresh: when another compiler is picked CMake starts over by itself, but forgets the other options.
    set(ssx3_module_tools --fresh
      "-DCMAKE_C_COMPILER=${SSX_LLVM_DIR}/clang" "-DCMAKE_CXX_COMPILER=${SSX_LLVM_DIR}/clang++")
    if(SSX_SYSROOT)
      list(APPEND ssx3_module_tools "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}" "-DSSX_SYSROOT=${SSX_SYSROOT}" "-DSSX_LLVM_DIR=${SSX_LLVM_DIR}")
    endif()
  else()
    message(STATUS "SSX 3 module: built with clang ${SSX_LLVM_VERSION} from ${SSX_LLVM_DIR}")
    set(ssx3_module_file ssx3game.dll)
    set(ssx3_module_dir module)
    set(ssx3_module_tools
      "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/cmake/clang-windows.cmake"
      "-DSSX_LLVM_DIR=${SSX_LLVM_DIR}"
      "-DSSX_LLVM_VERSION=${SSX_LLVM_VERSION}")
  endif()
  if(NOT ANDROID AND SSX_LLVM_VERSION VERSION_LESS 23)
    # Only clang 23 has been checked against the game: an older one may build a module that plays differently.
    message(WARNING "SSX 3 module: clang ${SSX_LLVM_VERSION} hasn't been tried; clang 23 is the one checked")
  endif()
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
            --upstream "${SSX3_UPSTREAM_DIR}"
    COMMENT "Preparing the SSX 3 sources"
    VERBATIM)
  include(ExternalProject)
  set(ssx3_module_pdb_step "")
  if(WIN32)
    set(ssx3_module_pdb_step COMMAND "${CMAKE_COMMAND}" -E copy_if_different "<BINARY_DIR>/ssx3game.pdb" "${CMAKE_BINARY_DIR}/pdb")
  endif()
  ExternalProject_Add(ssx3_module
    SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/module"
    BINARY_DIR "${SSX3_SHARED_DIR}/${ssx3_module_dir}"
    CMAKE_GENERATOR Ninja
    CMAKE_ARGS
      "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}"
      ${ssx3_module_tools}
      # Optimised in every configuration: the game has to keep its frame rate.
      "-DCMAKE_BUILD_TYPE=RelWithDebInfo"
      "-DSSX3_GAME_DIR=${ssx3_prepared}/game"
      "-DSSX_HOST_INCLUDE_DIR=${CMAKE_SOURCE_DIR}/host/include"
    BUILD_ALWAYS ON
    # The module goes beside the program; its debug information (part of the file itself on Linux and Android) goes in
    # pdb/ with the program's.
    INSTALL_COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/app/modules" "${CMAKE_BINARY_DIR}/pdb"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "<BINARY_DIR>/${ssx3_module_file}" "${CMAKE_BINARY_DIR}/app/modules"
      ${ssx3_module_pdb_step}
    DEPENDS ssx3_sources)
  set(SSX3_MODULE_TARGET ssx3_module CACHE INTERNAL "")
endif()
