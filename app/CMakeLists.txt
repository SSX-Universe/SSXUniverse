add_executable(ssxuniverse
  src/main.cpp
  src/input_mapper.cpp
  src/launcher_sound.cpp
  src/online_view.cpp
  src/outfit_room.cpp
  src/pad_tracker.cpp
  src/party_link.cpp
  src/screenshot.cpp
)
target_link_libraries(ssxuniverse PRIVATE ssx_launcher ssx_audio ssx_host ssx_game_ssx ssx_game_tricky ssx_game_ssx3 ssx_game_ontour ssx_online_ssx3 ssx_online ssx_stb)
ssx_target_defaults(ssxuniverse)

# The launcher's own fonts are part of the executable, so it can't be without them.
foreach(weight Regular SemiBold Bold)
  set(font "${CMAKE_SOURCE_DIR}/assets/fonts/BarlowCondensed-${weight}.ttf")
  set(font_source "${CMAKE_CURRENT_BINARY_DIR}/font_${weight}.cpp")
  add_custom_command(OUTPUT "${font_source}"
    COMMAND "${CMAKE_COMMAND}" "-DINPUT=${font}" "-DOUTPUT=${font_source}" "-DNAME=kFont${weight}" -P "${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake"
    DEPENDS "${font}" "${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake"
    COMMENT "Embedding BarlowCondensed-${weight}.ttf" VERBATIM)
  target_sources(ssxuniverse PRIVATE "${font_source}")
endforeach()

# The version and commit drawn in the corner, stamped at every build (cmake/BuildVersion.cmake).
set(build_version_source "${CMAKE_CURRENT_BINARY_DIR}/build_version.cpp")
add_custom_target(ssx_build_version
  COMMAND "${CMAKE_COMMAND}" "-DSOURCE_DIR=${CMAKE_SOURCE_DIR}" "-DOUTPUT=${build_version_source}"
          "-DVERSION=${PROJECT_VERSION}" -P "${CMAKE_SOURCE_DIR}/cmake/BuildVersion.cmake"
  BYPRODUCTS "${build_version_source}"
  COMMENT "Stamping the build version" VERBATIM)
target_sources(ssxuniverse PRIVATE "${build_version_source}")
add_dependencies(ssxuniverse ssx_build_version)

# The font licence goes with the program.
add_custom_target(ssx_runtime_files ALL
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ssxuniverse>/licenses"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_SOURCE_DIR}/assets/fonts/OFL.txt" "$<TARGET_FILE_DIR:ssxuniverse>/licenses/BarlowCondensed-OFL.txt"
  COMMENT "Copying the font licence")
add_dependencies(ssxuniverse ssx_runtime_files)

# Game modules built in their own projects (games/<title>/CMakeLists.txt) land in modules/ next to the executable.
if(SSX3_MODULE_TARGET)
  add_dependencies(ssxuniverse ${SSX3_MODULE_TARGET})
endif()
