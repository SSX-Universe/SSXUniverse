# The race display, copied from SSX (2000) like ../game (README.md there): it keeps the game's own style, so it is built
# without this project's stricter warnings.
add_library(ssx_online_ssx_hud STATIC
  bxustr.cpp
  charcust.cpp
  hud.cpp
  hudoverlay.cpp
  hudworld.cpp
  loadscreen.cpp
  overlayman.cpp
  picturecoords.cpp
  popoverlays.cpp
  resultsoverlay.cpp
  textblock.cpp
)
target_link_libraries(ssx_online_ssx_hud PUBLIC ssx_online ssx_online_ea ssx_online_ssx_ride ssx_online_ssx_game ssx_game_common PRIVATE ssx_core ssx_game_ssx ssx_platform)
# charcust.cpp loads its scene with ../menu_scene.cpp. The two libraries need each other, which has to be said for linkers that
# go through them in order.
target_link_libraries(ssx_online_ssx_hud PRIVATE ssx_online_ssx)
target_include_directories(ssx_online_ssx_hud PRIVATE . ../ride ../game ..)
target_compile_features(ssx_online_ssx_hud PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(ssx_online_ssx_hud PRIVATE /W3 /permissive- /utf-8 /wd4244 /wd4305)
  target_compile_definitions(ssx_online_ssx_hud PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
