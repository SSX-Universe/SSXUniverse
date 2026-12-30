# The race display, copied from SSX Tricky like ../game (README.md there): it keeps the game's own style, so it is built
# without this project's stricter warnings.
add_library(ssx_online_tricky_hud STATIC
  bxustr.cpp
  drawpicture.cpp
  hud.cpp
  hudoverlay.cpp
  hudworld.cpp
  loadscreen.cpp
  overlayman.cpp
  picturecoords.cpp
  resultsoverlay.cpp
  textblock.cpp
  valuetimeline.cpp
)
target_link_libraries(ssx_online_tricky_hud PUBLIC ssx_online ssx_online_ea ssx_online_tricky_ride ssx_online_tricky_game ssx_game_common PRIVATE ssx_core ssx_game_tricky ssx_platform)
target_include_directories(ssx_online_tricky_hud PRIVATE . ../ride ../game ..)
target_compile_features(ssx_online_tricky_hud PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(ssx_online_tricky_hud PRIVATE /W3 /permissive- /utf-8 /wd4244 /wd4305)
  target_compile_definitions(ssx_online_tricky_hud PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
