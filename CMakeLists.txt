cmake_minimum_required(VERSION 3.25)

project(SSXUniverse VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SSX_BUILD_TESTS "Build unit tests" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/cmake")

include(SSXTargetDefaults)
include(Dependencies)
include(Shaders)

add_subdirectory(engine)
add_subdirectory(host)
add_subdirectory(online)
add_subdirectory(games)
add_subdirectory(launcher)
add_subdirectory(app)

if(SSX_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
