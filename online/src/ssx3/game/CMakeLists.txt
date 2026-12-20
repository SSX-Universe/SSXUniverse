# Code copied from SSX 3 with as few changes as it takes to run here (README.md): it keeps the game's own style, so it
# is built without this project's stricter warnings.
add_library(ssx_online_ssx3_game STATIC
  bx/bxutil.cpp
  bx/cubicspline.cpp
  bx/math3d.cpp
  camera/camera.cpp
  camera/cameraalgolist.cpp
  camera/cameracontroller.cpp
  camera/race/allspinchasealgo.cpp
  camera/race/fromfrontchasealgo.cpp
  camera/race/racealgorithms.cpp
  camera/race/racecontroller.cpp
)
target_include_directories(ssx_online_ssx3_game SYSTEM INTERFACE .)
target_include_directories(ssx_online_ssx3_game PRIVATE .)
target_compile_features(ssx_online_ssx3_game PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(ssx_online_ssx3_game PRIVATE /W3 /permissive- /utf-8 /wd4244 /wd4305)
endif()
