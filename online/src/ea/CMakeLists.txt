# What the race displays (letters.h) and the sound systems (sound/sndlib.h) of more than one game have alike.
add_library(ssx_online_ea STATIC letters.cpp sound/soundlib.cpp)
target_link_libraries(ssx_online_ea PUBLIC ssx_online ssx_game_common ssx_audio PRIVATE ssx_core ssx_platform)
target_include_directories(ssx_online_ea PUBLIC ..)
ssx_target_defaults(ssx_online_ea)
