add_library(ssx_net STATIC
  src/relay.cpp
  src/room_door.cpp
  src/room_list.cpp
  src/seal.cpp
  src/session.cpp
  src/transport.cpp
)
target_include_directories(ssx_net PUBLIC include)
target_link_libraries(ssx_net PUBLIC ssx_udp)
ssx_target_defaults(ssx_net)
