# SSX 3's side of SSX Online (docs/adr/0006-ssx-online-engine.md): its content, read from the player's install into the
# online engine's types, and its style of play, ported from the decomp. It is separate from the port in games/ssx3: of that it uses only the list of courses and riders, never the game module.
add_subdirectory(game)

add_library(ssx_online_ssx3 STATIC
  animator.cpp
  clips.cpp
  content.cpp
  hud.cpp
  outfit.cpp
  ride_camera.cpp
  ride_check.cpp
  rider_model.cpp
  riders.cpp
  riding.cpp
  riding_body.cpp
  riding_rails.cpp
  riding_tricks.cpp
  scoring.cpp
  scripts.cpp
  solids.cpp
  song.cpp
  sounds.cpp
  surfaces.cpp
  world_file.cpp
)
target_include_directories(ssx_online_ssx3 PUBLIC include PRIVATE .)
target_link_libraries(ssx_online_ssx3 PUBLIC ssx_online PRIVATE ssx_online_ssx3_game ssx_game_ssx3 ssx_game_common ssx_platform)
ssx_target_defaults(ssx_online_ssx3)
