add_executable(ssxuniverse
  src/main.cpp
  src/input_mapper.cpp
  src/pad_tracker.cpp
  src/screenshot.cpp
)
target_link_libraries(ssxuniverse PRIVATE ssx_launcher ssx_host ssx_game_ssx3 ssx_stb)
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

# Shaders live next to the executable. This runs on every build (only changed
# files are copied), not as a POST_BUILD step: that only ran when the executable
# relinked, so a shader-only change never reached the app folder.
add_custom_target(ssx_runtime_files ALL
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${SSX_SHADER_OUT_DIR}" "$<TARGET_FILE_DIR:ssxuniverse>/shaders"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_FILE_DIR:ssxuniverse>/licenses"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_SOURCE_DIR}/assets/fonts/OFL.txt" "$<TARGET_FILE_DIR:ssxuniverse>/licenses/BarlowCondensed-OFL.txt"
  COMMENT "Copying shaders and the font licence")
add_dependencies(ssx_runtime_files ssx_shaders)
add_dependencies(ssxuniverse ssx_runtime_files)

# Game modules built in their own projects (games/<title>/CMakeLists.txt) land in modules/ next to the executable.
if(SSX3_MODULE_TARGET)
  add_dependencies(ssxuniverse ${SSX3_MODULE_TARGET})
endif()
