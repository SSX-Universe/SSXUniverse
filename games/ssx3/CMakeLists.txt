# SSX 3 (pilot title). Install-time importer for now; the decomp integration lands here later.
add_library(ssx_game_ssx3 STATIC
  src/importer.cpp
  src/events.cpp
  src/options.cpp
)
target_include_directories(ssx_game_ssx3 PUBLIC include)
target_link_libraries(ssx_game_ssx3 PUBLIC ssx_install PRIVATE ssx_game_common)
ssx_target_defaults(ssx_game_ssx3)
