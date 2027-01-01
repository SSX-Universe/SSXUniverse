add_library(ssx_core STATIC
  src/image.cpp
  src/json.cpp
  src/log.cpp
  src/packed_image.cpp
  src/same_math.cpp
  src/sha1.cpp
  src/sha256.cpp
  src/sound.cpp
  src/xml.cpp
)
target_include_directories(ssx_core PUBLIC include)
ssx_target_defaults(ssx_core)
