# What the race displays of more than one game read alike (hud.h).
add_library(ssx_online_ea STATIC letters.cpp)
target_link_libraries(ssx_online_ea PUBLIC ssx_online ssx_game_common PRIVATE ssx_platform)
target_include_directories(ssx_online_ea PUBLIC ..)
ssx_target_defaults(ssx_online_ea)
