# The sound system, copied from SSX Tricky like ../game (README.md there): it keeps the game's own style, so it is built
# without this project's stricter warnings. soundlib.cpp and bankmanager.cpp, under it, are ours.
add_library(ssx_online_tricky_sound STATIC
  bankmanager.cpp
  bankmonitor.cpp
  banksys.cpp
  bxaudio.cpp
  controller.cpp
  crowdsys.cpp
  fileparser.cpp
  midisys.cpp
  monitor.cpp
  musicsys.cpp
  pathcheck.cpp
  pathfinder.cpp
  race_sounds.cpp
  smidi.cpp
  sndplayopts.cpp
  soundlib.cpp
  soundsys.cpp
  spchbank.cpp
  spchdata.cpp
  spchevnt.cpp
  spchinit.cpp
  spchpick.cpp
  spchrand.cpp
  spchrslv.cpp
  spchrule.cpp
  spchsamp.cpp
  speechevents.cpp
  speechsys.cpp
  ssxSpeech.cpp
  streamsys.cpp
)
target_link_libraries(ssx_online_tricky_sound PUBLIC ssx_online ssx_online_tricky_ride ssx_online_tricky_game ssx_game_common ssx_audio PRIVATE ssx_core ssx_platform)
target_include_directories(ssx_online_tricky_sound PRIVATE . ../ride ../game ..)
target_compile_features(ssx_online_tricky_sound PUBLIC cxx_std_20)
if(MSVC)
  # /vmg: the sound system takes pointers to methods of classes that aren't complete yet. Nothing outside has any of them.
  target_compile_options(ssx_online_tricky_sound PRIVATE /W3 /permissive- /utf-8 /vmg /wd4244 /wd4305)
  target_compile_definitions(ssx_online_tricky_sound PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
