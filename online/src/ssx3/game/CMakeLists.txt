# Code copied from SSX 3 with as few changes as it takes to run here (README.md): it keeps the game's own style, so it
# is built without this project's stricter warnings.
add_library(ssx_online_ssx3_game STATIC
  ai/airpredictor.cpp
  ai/control/boardpresscontrol.cpp
  ai/control/bumpcontrol.cpp
  ai/control/cruisecontrol.cpp
  ai/control/finishlinecontrol.cpp
  ai/control/gatecontrol.cpp
  ai/control/handplantcontrol.cpp
  ai/control/naturalaircontrol.cpp
  ai/control/prewindcontrol.cpp
  ai/control/railslidecontrol.cpp
  ai/control/resetcontrol.cpp
  ai/control/spincontrol.cpp
  ai/control/ubergrindcontrol.cpp
  ai/control/wipeoutcontrol.cpp
  ai/motion/airmotion.cpp
  ai/motion/groundmotion.cpp
  ai/motion/handplantmotion.cpp
  ai/motion/railslidemotion.cpp
  ai/motion/staticmotion.cpp
  ai/motion/wipeoutmotion.cpp
  ai/player.cpp
  ai/rider.cpp
  ai/rideranim.cpp
  ai/ridercollide.cpp
  ai/ridercontrol.cpp
  ai/riderevent.cpp
  ai/riderhandler.cpp
  ai/ridermetrix.cpp
  ai/riderpath.cpp
  animation/animdatabase.cpp
  animation/animmodel.cpp
  animation/animsequencer.cpp
  animation/cfmsavcurves.cpp
  animation/dcmpmain.cpp
  animation/gameanimmap.cpp
  animation/rideranimbase.cpp
  be/beintbagt.cpp
  bx/bxutil.cpp
  bx/cubicspline.cpp
  bx/hashname.cpp
  bx/math3d.cpp
  camera/camera.cpp
  camera/cameraalgolist.cpp
  camera/cameracontroller.cpp
  camera/race/allspinchasealgo.cpp
  camera/race/fromfrontchasealgo.cpp
  camera/race/racealgorithms.cpp
  camera/race/racecontroller.cpp
  fe/hudradar.cpp
  fe/hudworld.cpp
  fe/ovstatehud.cpp
  fe/ovstatehudinline.cpp
  fe/ovstatehudtables.cpp
  input/input.cpp
  input/inputmap.cpp
  input/inputpad.cpp
  input/inputparse.cpp
  intersect/overlaplist.cpp
  intersect/riderspheretree.cpp
  intersect/worldline.cpp
  intersect/worldrider.cpp
  path/aipath.cpp
  path/basepath.cpp
  path/pathsys.cpp
  path/trackpath.cpp
  render/font.cpp
  util/surfprop.cpp
  outside.cpp
  tables.cpp
)
target_include_directories(ssx_online_ssx3_game SYSTEM INTERFACE .)
target_include_directories(ssx_online_ssx3_game PRIVATE .)
target_compile_features(ssx_online_ssx3_game PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(ssx_online_ssx3_game PRIVATE /W3 /permissive- /utf-8 /wd4244 /wd4305)
  target_compile_definitions(ssx_online_ssx3_game PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
