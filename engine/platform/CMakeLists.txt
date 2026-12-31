# The network alone, which needs nothing but the system: for a program without a window (room/).
add_library(ssx_udp STATIC src/udp.cpp)
target_include_directories(ssx_udp PUBLIC include)
target_link_libraries(ssx_udp PUBLIC ssx_core)
ssx_target_defaults(ssx_udp)
if(WIN32)
  target_link_libraries(ssx_udp PRIVATE ws2_32)
endif()

add_library(ssx_platform STATIC
  src/browser_answer.cpp
  src/file.cpp
  src/filesystem.cpp
  src/http.cpp
  src/input.cpp
  src/local_pipe.cpp
  src/module.cpp
  src/secret.cpp
  src/system_info.cpp
  src/time.cpp
  src/sdl/sdl_audio.cpp
  src/sdl/sdl_png.cpp
  src/sdl/sdl_window.cpp
)
target_include_directories(ssx_platform PUBLIC include)
target_link_libraries(ssx_platform PUBLIC ssx_core ssx_udp PRIVATE ${SSX_SDL3_TARGET})
ssx_target_defaults(ssx_platform)
# What the folders in the user's data are called.
if(SSX_DEV_BUILD)
  set_property(SOURCE src/file.cpp src/filesystem.cpp src/secret.cpp APPEND PROPERTY COMPILE_DEFINITIONS "SSX_DATA_NAME=\"SSX Universe Dev\"" "SSX_DATA_NAME_UNIX=\"ssx-universe-dev\"")
else()
  set_property(SOURCE src/file.cpp src/filesystem.cpp src/secret.cpp APPEND PROPERTY COMPILE_DEFINITIONS "SSX_DATA_NAME=\"SSX Universe\"" "SSX_DATA_NAME_UNIX=\"ssx-universe\"")
endif()
if(WIN32)
  target_link_libraries(ssx_platform PRIVATE ws2_32 advapi32 shell32 winhttp bcrypt crypt32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_libraries(ssx_platform PRIVATE CURL::libcurl OpenSSL::Crypto)
endif()
