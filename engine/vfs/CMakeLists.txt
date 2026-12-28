add_library(ssx_vfs STATIC
  src/disc_reader.cpp
  src/iso9660.cpp
  src/zip_reader.cpp
)
target_include_directories(ssx_vfs PUBLIC include)
target_link_libraries(ssx_vfs PUBLIC ssx_platform)
target_include_directories(ssx_vfs PRIVATE "${CMAKE_SOURCE_DIR}/third_party/miniz")
ssx_target_defaults(ssx_vfs)
