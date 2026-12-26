# SSX Tricky's side of SSX Online (docs/adr/0006-ssx-online-engine.md, docs/plans/tricky-online.md): so far its courses, read
# from the player's install into the online engine's types with the game's own code. It is separate from the port in
# games/tricky: of that it uses only the list of courses and riders, never the game module.
add_subdirectory(game)
add_subdirectory(ride)
add_subdirectory(hud)
add_subdirectory(racesound)

add_library(ssx_online_tricky STATIC
  content.cpp
  course_check.cpp
  course_files.cpp
  course_life.cpp
  course_scripts.cpp
  course_sounds.cpp
  dressing.cpp
  effect_pictures.cpp
  film.cpp
  guest_riders.cpp
  rider_model.cpp
  riders.cpp
  stage_camera.cpp
  standing.cpp
  venue_ring.cpp
  style.cpp
)
target_include_directories(ssx_online_tricky PUBLIC include PRIVATE .)
target_link_libraries(ssx_online_tricky PUBLIC ssx_online PRIVATE ssx_online_tricky_hud ssx_online_tricky_sound ssx_online_tricky_ride ssx_online_tricky_game ssx_game_tricky ssx_game_common ssx_platform)
ssx_target_defaults(ssx_online_tricky)
