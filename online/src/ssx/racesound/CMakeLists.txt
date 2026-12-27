# The race's sounds, copied from SSX (2000) like ../game (README.md there): they keep the game's own style, so they are built
# without this project's stricter warnings.
add_library(ssx_online_ssx_sound STATIC
  bankmanager.cpp
  bankmonitor.cpp
  banksys.cpp
  bxaudio.cpp
  bxspeech.cpp
  controller.cpp
  filecheck.cpp
  fileparser.cpp
  monitor.cpp
  musicsys.cpp
  race_sounds.cpp
  sgraph.cpp
  sndplayopts.cpp
  soundcurve.cpp
  soundsys.cpp
  spchbank.cpp
  spchevnt.cpp
  spchinit.cpp
  spchpick.cpp
  spchrand.cpp
  spchrslv.cpp
  spchrule.cpp
  spchsamp.cpp
  speechintros.cpp
  speechsys.cpp
  streamsys.cpp
)
target_link_libraries(ssx_online_ssx_sound PUBLIC ssx_online ssx_online_ea ssx_online_ssx_ride ssx_online_ssx_game ssx_game_common ssx_audio PRIVATE ssx_core ssx_platform)
target_include_directories(ssx_online_ssx_sound PRIVATE . ../ride ../game ..)
target_compile_features(ssx_online_ssx_sound PUBLIC cxx_std_20)
if(MSVC)
  # The callbacks are members of classes above the one that keeps them (/vmg).
  target_compile_options(ssx_online_ssx_sound PRIVATE /W3 /permissive- /utf-8 /vmg /wd4244 /wd4305)
  target_compile_definitions(ssx_online_ssx_sound PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
