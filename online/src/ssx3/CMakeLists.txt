# SSX 3's side of SSX Online (docs/adr/0006-ssx-online-engine.md): its content, read from the player's install into the
# online engine's types, and its style of play, ported from the decomp. It is separate from the port in games/ssx3: of that it uses only the list of courses and riders, never the game module.
add_subdirectory(game)

add_library(ssx_online_ssx3 STATIC
  animations.cpp
  content.cpp
  course_life.cpp
  course_map.cpp
  course_picture.cpp
  course_world.cpp
  dressing.cpp
  effect_textures.cpp
  guests.cpp
  hud.cpp
  loading.cpp
  outfit.cpp
  program.cpp
  ride_check.cpp
  rider_model.cpp
  riders.cpp
  screens.cpp
  script_machine.cpp
  scripts.cpp
  solids.cpp
  song.cpp
  display_wire.cpp
  heard.cpp
  sounds.cpp
  stage.cpp
  style.cpp
  things.cpp
  ubers.cpp
  ui_files.cpp
  wardrobe.cpp
  words.cpp
  world_stream.cpp
  world_file.cpp
)
target_include_directories(ssx_online_ssx3 PUBLIC include PRIVATE .)
target_link_libraries(ssx_online_ssx3 PUBLIC ssx_online PRIVATE ssx_online_ssx3_game ssx_game_ssx3 ssx_game_common ssx_platform ssx_host)
ssx_target_defaults(ssx_online_ssx3)
