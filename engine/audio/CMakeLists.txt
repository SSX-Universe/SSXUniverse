add_library(ssx_audio STATIC
  src/mixer.cpp
  src/stage.cpp
)
target_include_directories(ssx_audio PUBLIC include)
target_link_libraries(ssx_audio PUBLIC ssx_core)
ssx_target_defaults(ssx_audio)
