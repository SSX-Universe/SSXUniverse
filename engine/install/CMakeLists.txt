add_library(ssx_install STATIC
  src/console_disc.cpp
  src/identify.cpp
  src/importer.cpp
  src/install_job.cpp
  src/kept_files.cpp
  src/library.cpp
  src/prepare.cpp
  src/update.cpp
  src/xbox_image.cpp
)
target_include_directories(ssx_install PUBLIC include)
target_link_libraries(ssx_install PUBLIC ssx_vfs)
ssx_target_defaults(ssx_install)
