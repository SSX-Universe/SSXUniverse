# Code copied from SSX Tricky with as few changes as it takes to run here (README.md): it keeps the game's own style, so it
# is built without this project's stricter warnings.
add_library(ssx_online_tricky_game STATIC
  ai/boarderanim.cpp
  ai/boardersequence.cpp
  animation/skelsequence.cpp
  bx/bxobjnode.cpp
  bx/core/hashname.cpp
  bx/math3d.cpp
  bx/random.cpp
  core/arena.cpp
  intersect/bxtree.cpp
  intersect/tree.cpp
  intersect/worldconf.cpp
  main/courseresolve_common.cpp
  main/courseresolve_ps2.cpp
  object/animobject.cpp
  object/counternode.cpp
  object/courseplay.cpp
  object/keyframeanim.cpp
  object/railmannode.cpp
  object/rollermodifier.cpp
  object/scriptnode.cpp
  object/spline3d.cpp
  object/splinepathnode.cpp
  path/aipath.cpp
  path/basepath.cpp
  path/eventpath.cpp
  path/pathsys.cpp
  port/graphics_model.cpp
  ps2/ref32.cpp
  sound/bxaudio.cpp
  sound/crowdsys.cpp
  sound/fileparser.cpp
  sound/icepick/worldsound.cpp
  sound/icepick/worldtriggermanager.cpp
  world/coursedata.cpp
  elsewhere.cpp
)
target_link_libraries(ssx_online_tricky_game PRIVATE ssx_core ssx_platform)
target_include_directories(ssx_online_tricky_game SYSTEM INTERFACE .)
target_include_directories(ssx_online_tricky_game PRIVATE .)
target_compile_features(ssx_online_tricky_game PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(ssx_online_tricky_game PRIVATE /W3 /permissive- /utf-8 /wd4244 /wd4305)
  target_compile_definitions(ssx_online_tricky_game PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
