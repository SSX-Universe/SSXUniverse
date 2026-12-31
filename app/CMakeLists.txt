set(ssx_app_sources
  src/main.cpp
  src/account_link.cpp
  src/button_prompts.cpp
  src/chat_reports.cpp
  src/console.cpp
  src/frame_debug.cpp
  src/input_mapper.cpp
  src/launcher_sound.cpp
  src/made_sounds.cpp
  src/discord_status.cpp
  src/dressing_stage.cpp
  src/hud_quads.cpp
  src/lobby_room.cpp
  src/memory_cards.cpp
  src/mod_files.cpp
  src/look_controls.cpp
  src/loading_view.cpp
  src/online_view.cpp
  src/wire_check.cpp
  src/outfit_room.cpp
  src/outfit_sharing.cpp
  src/character_maker.cpp
  src/made_characters.cpp
  src/outfit_studio.cpp
  src/piece_icon.cpp
  src/board_pictures.cpp
  src/pad_tracker.cpp
  src/own_room.cpp
  src/party_link.cpp
  src/screenshot.cpp
  src/replays.cpp
  src/shared_ghosts.cpp
  src/touch_controls.cpp
  src/updater.cpp
)
if(ANDROID)
  # A library that SDL's activity loads and starts (android/, engine/platform/src/sdl/android_main.cpp).
  add_library(ssxuniverse SHARED ${ssx_app_sources} "${CMAKE_SOURCE_DIR}/engine/platform/src/sdl/android_main.cpp")
  target_link_libraries(ssxuniverse PRIVATE ${SSX_SDL3_TARGET} log)
  set_source_files_properties(src/main.cpp PROPERTIES COMPILE_DEFINITIONS main=SsxMain)
else()
  add_executable(ssxuniverse ${ssx_app_sources})
endif()
target_link_libraries(ssxuniverse PRIVATE ssx_launcher ssx_audio ssx_host ssx_game_ssx ssx_game_tricky ssx_game_ssx3 ssx_game_ontour ssx_online_ssx3 ssx_online_ssx ssx_online_tricky ssx_online ssx_room ssx_game_common ssx_stb)
ssx_target_defaults(ssxuniverse)

# The folder the program is built into holds only what it runs with: the program and modules/. Files generated to
# build it go in generated/, and debug information in pdb/, both beside app/ in the build folder.
set(ssx_generated_dir "${CMAKE_BINARY_DIR}/generated/app")
set_target_properties(ssxuniverse PROPERTIES
  OUTPUT_NAME "$<IF:$<BOOL:${ANDROID}>,main,SSX Universe>"
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/app"
  PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pdb")
# What older builds left in app/: the program under its old name, the font licence, generated sources, CMake's own
# files and debug information. Removed after each build so an existing build folder ends up the same as a new one.
add_custom_command(TARGET ssxuniverse POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E rm -rf
          "${CMAKE_BINARY_DIR}/app/ssxuniverse.exe" "${CMAKE_BINARY_DIR}/app/ssxuniverse.pdb"
          "${CMAKE_BINARY_DIR}/app/licenses" "${CMAKE_BINARY_DIR}/app/build_version.cpp"
          "${CMAKE_BINARY_DIR}/app/font_Regular.cpp" "${CMAKE_BINARY_DIR}/app/font_SemiBold.cpp"
          "${CMAKE_BINARY_DIR}/app/font_Bold.cpp" "${CMAKE_BINARY_DIR}/app/CMakeFiles"
          "${CMAKE_BINARY_DIR}/app/cmake_install.cmake" "${CMAKE_BINARY_DIR}/app/modules/ssx3game.pdb"
  VERBATIM)
if(WIN32)
  target_sources(ssxuniverse PRIVATE ssx_universe.rc)
  # No console window opens with it; platform::UseConsole prints to the one it was started from.
  set_target_properties(ssxuniverse PROPERTIES WIN32_EXECUTABLE ON)
  if(MSVC)
    target_link_options(ssxuniverse PRIVATE /ENTRY:mainCRTStartup)
  endif()
endif()

# The launcher's own fonts are part of the executable, so it can't be without them.
foreach(weight Regular SemiBold Bold)
  set(font "${CMAKE_SOURCE_DIR}/assets/fonts/BarlowCondensed-${weight}.ttf")
  set(font_source "${ssx_generated_dir}/font_${weight}.cpp")
  add_custom_command(OUTPUT "${font_source}"
    COMMAND "${CMAKE_COMMAND}" "-DINPUT=${font}" "-DOUTPUT=${font_source}" "-DNAME=kFont${weight}" -P "${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake"
    DEPENDS "${font}" "${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake"
    COMMENT "Embedding BarlowCondensed-${weight}.ttf" VERBATIM)
  target_sources(ssxuniverse PRIVATE "${font_source}")
endforeach()

# What a build for players is made with: it takes none of the options for trying updates out (docs/adr/0011-self-update.md).
option(SSX_RELEASE_BUILD "A build for players, not for testing" OFF)
if(SSX_RELEASE_BUILD)
  target_compile_definitions(ssxuniverse PRIVATE SSX_RELEASE_BUILD=1)
endif()
# Where an ordinary start looks for updates, and the public key they are signed with (65 bytes in hex; two with a comma between them).
# Without both a build looks for nothing.
set(SSX_UPDATE_FROM "" CACHE STRING "The https address with update.json, ending in /")
set(SSX_UPDATE_KEY "" CACHE STRING "The public key of updates, in hex")
set(SSX_UPDATE_CHANNEL "test" CACHE STRING "The channel of updates that this build takes")
if(SSX_UPDATE_FROM AND SSX_UPDATE_KEY)
  set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS
    "SSX_UPDATE_FROM=\"${SSX_UPDATE_FROM}\"" "SSX_UPDATE_KEY=\"${SSX_UPDATE_KEY}\"" "SSX_UPDATE_CHANNEL=\"${SSX_UPDATE_CHANNEL}\"")
endif()
# SSX Online's official server for this build; none, and there is no Online Play. --server is only for one on this machine.
set(SSX_SERVER "" CACHE STRING "The https address of SSX Online's official server, without a / at its end")
if(SSX_SERVER)
  if(NOT SSX_SERVER MATCHES "^https://[a-z0-9.-]+$")
    message(FATAL_ERROR "SSX_SERVER has to be an https address without a path, such as https://play.example.org")
  endif()
  set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS "SSX_SERVER=\"${SSX_SERVER}\"")
endif()
# What a testers' server knows this build by, 64 hex digits: it turns away every build but the newest (docs/adr/0012-sign-in-and-profiles.md).
# It is in the program but in no log, no message and no repository.
set(SSX_BUILD_KEY "" CACHE STRING "The key of this build for a testers' server, 64 small hex digits")
mark_as_advanced(SSX_BUILD_KEY)
if(SSX_BUILD_KEY)
  string(LENGTH "${SSX_BUILD_KEY}" ssx_build_key_length)
  if(NOT ssx_build_key_length EQUAL 64 OR NOT SSX_BUILD_KEY MATCHES "^[0-9a-f]+$")
    message(FATAL_ERROR "SSX_BUILD_KEY has to be 64 small hex digits")
  endif()
  set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS "SSX_BUILD_KEY=\"${SSX_BUILD_KEY}\"")
endif()
if(SSX_DEV_BUILD)
  set_property(SOURCE src/main.cpp APPEND PROPERTY COMPILE_DEFINITIONS SSX_DEV_BUILD=1)
endif()
set(SSX_VERSION "${PROJECT_VERSION}" CACHE STRING "The version that this build says it is, to try updates out")
# The version and commit drawn in the corner, stamped at every build (cmake/BuildVersion.cmake).
set(build_version_source "${ssx_generated_dir}/build_version.cpp")
add_custom_target(ssx_build_version
  COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" "-DOUTPUT=${build_version_source}"
          "-DVERSION=${SSX_VERSION}" "-DDEV=${SSX_DEV_BUILD}" -P "${CMAKE_SOURCE_DIR}/cmake/BuildVersion.cmake"
  BYPRODUCTS "${build_version_source}"
  COMMENT "Stamping the build version" VERBATIM)
target_sources(ssxuniverse PRIVATE "${build_version_source}")
add_dependencies(ssxuniverse ssx_build_version)

# Game modules built in their own projects (games/<title>/CMakeLists.txt) land in modules/ next to the executable.
if(SSX3_MODULE_TARGET)
  add_dependencies(ssxuniverse ${SSX3_MODULE_TARGET})
endif()
if(SSX1_MODULE_TARGET)
  add_dependencies(ssxuniverse ${SSX1_MODULE_TARGET})
endif()
if(TRICKY_MODULE_TARGET)
  add_dependencies(ssxuniverse ${TRICKY_MODULE_TARGET})
endif()
