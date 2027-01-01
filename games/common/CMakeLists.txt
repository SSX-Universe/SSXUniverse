# Code shared by the SSX titles' importers and, later, their shims. Only formats and helpers
# that genuinely serve more than one game belong here.
add_library(ssx_game_common STATIC
  src/art.cpp
  src/ea_archive.cpp
  src/ea_big.cpp
  src/ea_font.cpp
  src/ea_refpack.cpp
  src/ea_shape.cpp
  src/shown_pictures.cpp
  src/texture_index.cpp
  src/texture_name.cpp
  src/texture_pack.cpp
  src/ea_microtalk.cpp
  src/ea_sound.cpp
  src/letter_trace.cpp
  src/loc.cpp
  src/manager_mod.cpp
  src/mod_overlay.cpp
  src/ps2_save.cpp
  src/song_list.cpp
  src/ps2_skin.cpp
  src/style_sound.cpp
  src/vector_font.cpp
  src/xbox_shape.cpp
)
target_include_directories(ssx_game_common PUBLIC include)
target_link_libraries(ssx_game_common PUBLIC ssx_core ssx_vfs PRIVATE ssx_platform)
ssx_target_defaults(ssx_game_common)
# Which way of tracing suits a letter was picked by eye, so every compiler has to come to the same outlines.
if(NOT MSVC OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  set_source_files_properties(src/letter_trace.cpp PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
endif()
