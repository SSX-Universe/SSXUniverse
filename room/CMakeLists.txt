# The rooms of SSX Online's official server: a party's host as a program of its own (docs/plans/dedicated-rooms.md). For Linux it
# is built by tools/room/build_linux.sh, as the rest of the project isn't yet.
add_library(ssx_room STATIC src/keeper.cpp src/maps.cpp src/running.cpp)
target_include_directories(ssx_room PUBLIC src "${CMAKE_SOURCE_DIR}/games/ssx/include" "${CMAKE_SOURCE_DIR}/games/tricky/include" "${CMAKE_SOURCE_DIR}/games/ssx3/include")
target_link_libraries(ssx_room PUBLIC ssx_party)
ssx_target_defaults(ssx_room)

if(NOT ANDROID)
  # Of the games only their lists of courses.
  add_executable(ssx-room src/main.cpp "${CMAKE_SOURCE_DIR}/games/ssx/src/events.cpp" "${CMAKE_SOURCE_DIR}/games/tricky/src/events.cpp" "${CMAKE_SOURCE_DIR}/games/ssx3/src/events.cpp")
  target_link_libraries(ssx-room PRIVATE ssx_room)
  ssx_target_defaults(ssx-room)
  set_target_properties(ssx-room PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/room" PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pdb")
endif()
