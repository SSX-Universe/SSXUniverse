add_library(ssx_platform STATIC
  src/browser_answer.cpp
  src/file.cpp
  src/filesystem.cpp
  src/http.cpp
  src/input.cpp
  src/module.cpp
  src/secret.cpp
  src/system_info.cpp
  src/time.cpp
  src/udp.cpp
  src/sdl/sdl_audio.cpp
  src/sdl/sdl_png.cpp
  src/sdl/sdl_window.cpp
)
target_include_directories(ssx_platform PUBLIC include)
target_link_libraries(ssx_platform PUBLIC ssx_core PRIVATE ${SSX_SDL3_TARGET})
ssx_target_defaults(ssx_platform)
if(WIN32)
  target_link_libraries(ssx_platform PRIVATE ws2_32 advapi32 shell32 winhttp bcrypt crypt32)
endif()
