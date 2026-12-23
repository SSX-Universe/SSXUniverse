# Install-time importer (identification, unpacking, launcher art). How the game is hosted is decided later, per title.
add_library(ssx_game_tricky STATIC
  src/importer.cpp
)
target_include_directories(ssx_game_tricky PUBLIC include)
target_link_libraries(ssx_game_tricky PUBLIC ssx_install PRIVATE ssx_game_common)
ssx_target_defaults(ssx_game_tricky)
