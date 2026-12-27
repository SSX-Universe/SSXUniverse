# Code copied from SSX (2000) with as few changes as it takes to run here (README.md): it keeps the game's own style, so it
# is built without this project's stricter warnings.
add_library(ssx_online_ssx_game STATIC
  ai/boarderanim.cpp
  animation/animbank.cpp
  animation/animblend.cpp
  bx/bxobjnode.cpp
  bx/math3d.cpp
  bx/random.cpp
  core/arena.cpp
  elsewhere.cpp
  intersect/bxtree.cpp
  intersect/tree.cpp
  intersect/worldconf.cpp
  object/animobject.cpp
  object/counternode.cpp
  object/courseplay.cpp
  object/keyframeanim.cpp
  object/railmannode.cpp
  object/rollermodifier.cpp
  object/scriptnode.cpp
  object/spline3d.cpp
  object/splinepathnode.cpp
  path/basepath.cpp
  path/pathsys.cpp
  port/graphics_model.cpp
  ps2/ref32.cpp
  render/mdrmodel.cpp
  sound/bxaudio.cpp
  sound/fileparser.cpp
  sound/soundbox.cpp
  world/coursedata.cpp
  world/coursetables.cpp
)
target_link_libraries(ssx_online_ssx_game PRIVATE ssx_core ssx_platform)
target_include_directories(ssx_online_ssx_game SYSTEM INTERFACE .)
target_include_directories(ssx_online_ssx_game PRIVATE .)
target_compile_features(ssx_online_ssx_game PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(ssx_online_ssx_game PRIVATE /W3 /permissive- /utf-8 /wd4244 /wd4305)
  target_compile_definitions(ssx_online_ssx_game PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
