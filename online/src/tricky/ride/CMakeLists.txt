# The riding, copied from SSX Tricky like ../game (README.md there): it keeps the game's own style, so it is built without
# this project's stricter warnings.
add_library(ssx_online_tricky_ride STATIC
  ai/aggressionmanager.cpp
  ai/airpredictor.cpp
  ai/aistate.cpp
  ai/animbanks.cpp
  ai/boarder.cpp
  ai/boarderanim.cpp
  ai/boardercollide.cpp
  ai/boardercontrol.cpp
  ai/boarderground.cpp
  ai/boarderrender.cpp
  ai/cmpturn.cpp
  ai/computer.cpp
  ai/control/cruisecontrol.cpp
  ai/control/finishlinecontrol.cpp
  ai/control/gatecontrol.cpp
  ai/control/lessonwaitcontrol.cpp
  ai/control/railslidecontrol.cpp
  ai/control/spincontrol.cpp
  ai/control/wipeoutcontrol.cpp
  ai/motion/airmotion.cpp
  ai/motion/groundmotion.cpp
  ai/motion/railslidemotion.cpp
  ai/motion/staticmotion.cpp
  ai/motion/wipeoutmotion.cpp
  ai/player.cpp
  ai/ridermetrix.cpp
  ai/trickdefs.cpp
  animation/boardermodel.cpp
  camera/bxcamera.cpp
  camera/camcamera.cpp
  camera/camdata.cpp
  camera/camdirector.cpp
  camera/camfile.cpp
  camera/camlook.cpp
  camera/campath.cpp
  camera/camregion.cpp
  camera/offlineobject.cpp
  camera_files.cpp
  input/input.cpp
  input/inputmap.cpp
  intersect/lights.cpp
  intersect/riderspheretree.cpp
  intersect/worldboarder.cpp
  intersect/worldline.cpp
  main/raceprogress.cpp
  main/riderstats.cpp
  outside.cpp
  party_wire.cpp
  race_stage.cpp
  render/graphicsman.cpp
  render/particleemitter.cpp
  render/particleman.cpp
  render/valuetimeline.cpp
  thrown.cpp
  util/surfprop.cpp
)
target_link_libraries(ssx_online_tricky_ride PUBLIC ssx_online ssx_online_tricky_game ssx_game_common PRIVATE ssx_core)
# This folder first: what is here in full hides what ../game has a part of.
target_include_directories(ssx_online_tricky_ride PRIVATE . ../game)
target_compile_features(ssx_online_tricky_ride PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(ssx_online_tricky_ride PRIVATE /W3 /permissive- /utf-8 /wd4244 /wd4305)
  target_compile_definitions(ssx_online_tricky_ride PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(ssx_online_tricky_ride PRIVATE -fno-tree-vectorize -fno-tree-slp-vectorize)
endif()
