# SSX (2000)'s side of SSX Online (docs/adr/0006-ssx-online-engine.md, docs/plans/ssx-online-2000.md): its courses and
# riders, read from the player's install into the online engine's types with the game's own code. It is separate from the port in
# games/ssx: of that it uses only the list of courses and riders, never the game module.
add_subdirectory(game)
add_subdirectory(ride)
add_subdirectory(hud)
add_subdirectory(racesound)
add_library(ssx_online_ssx STATIC
  content.cpp
  course_check.cpp
  course_files.cpp
  course_life.cpp
  course_scripts.cpp
  course_sounds.cpp
  dressing.cpp
  effect_pictures.cpp
  guest_riders.cpp
  menu_scene.cpp
  rider_model.cpp
  riders.cpp
  standing.cpp
  style.cpp
)
target_include_directories(ssx_online_ssx PUBLIC include PRIVATE .)
target_link_libraries(ssx_online_ssx PUBLIC ssx_online PRIVATE ssx_online_ssx_hud ssx_online_ssx_sound ssx_online_ssx_ride ssx_online_ssx_game ssx_game_ssx ssx_game_common ssx_platform)
ssx_target_defaults(ssx_online_ssx)
