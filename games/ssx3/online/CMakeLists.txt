# SSX 3's side of SSX Online (docs/adr/0006-ssx-online-engine.md): its content, read from the player's install into the
# online engine's types, and its style of play, ported from the decomp. Nothing here is part of the game module, and it only reads the install.
add_library(ssx_game_ssx3_online STATIC
  src/animator.cpp
  src/clips.cpp
  src/content.cpp
  src/hud.cpp
  src/outfit.cpp
  src/ride_check.cpp
  src/rider_model.cpp
  src/riders.cpp
  src/riding.cpp
  src/riding_body.cpp
  src/riding_rails.cpp
  src/riding_tricks.cpp
  src/scoring.cpp
  src/scripts.cpp
  src/solids.cpp
  src/surfaces.cpp
  src/world_file.cpp
)
target_include_directories(ssx_game_ssx3_online PUBLIC include)
target_link_libraries(ssx_game_ssx3_online PUBLIC ssx_online PRIVATE ssx_game_ssx3 ssx_game_common ssx_platform)
ssx_target_defaults(ssx_game_ssx3_online)
