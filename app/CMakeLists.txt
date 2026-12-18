add_executable(ssxuniverse
  src/main.cpp
  src/input_mapper.cpp
  src/pad_tracker.cpp
  src/screenshot.cpp
)
target_link_libraries(ssxuniverse PRIVATE ssx_launcher ssx_host ssx_game_ssx3 ssx_stb)
ssx_target_defaults(ssxuniverse)

# Shaders and assets live next to the executable. This runs on every build (only changed
# files are copied), not as a POST_BUILD step: that only ran when the executable
# relinked, so a shader-only change never reached the app folder.
add_custom_target(ssx_runtime_files ALL
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${SSX_SHADER_OUT_DIR}" "$<TARGET_FILE_DIR:ssxuniverse>/shaders"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:ssxuniverse>/assets"
  COMMENT "Copying shaders and assets")
add_dependencies(ssx_runtime_files ssx_shaders)
add_dependencies(ssxuniverse ssx_runtime_files)

# Game modules built in their own projects (games/<title>/CMakeLists.txt) land in modules/ next to the executable.
if(SSX3_MODULE_TARGET)
  add_dependencies(ssxuniverse ${SSX3_MODULE_TARGET})
endif()
