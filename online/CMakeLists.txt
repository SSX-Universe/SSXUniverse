# SSX Online's own engine (docs/adr/0006-ssx-online-engine.md). It names no game and links no game's code: a game
# joins through the interfaces here, from its own folder, src/<title>/, which is a library of its own.
# A party and what is sent in it, without graphics, sound or files: the room program (room/) has only this.
add_library(ssx_party STATIC
  src/chat.cpp
  src/course_motion.cpp
  src/ground.cpp
  src/options.cpp
  src/party.cpp
  src/rider_state.cpp
  src/rider_wire.cpp
)
target_include_directories(ssx_party PUBLIC include)
target_link_libraries(ssx_party PUBLIC ssx_net)
ssx_target_defaults(ssx_party)

add_library(ssx_online STATIC
  src/board.cpp
  src/course.cpp
  src/course_build.cpp
  src/course_renderer.cpp
  src/figure.cpp
  src/figure_meshes.cpp
  src/figure_picture.cpp
  src/free_camera.cpp
  src/ghost.cpp
  src/replay.cpp
  src/made_character.cpp
  src/marks.cpp
  src/more_boards.cpp
  src/outfit_share.cpp
  src/picture.cpp
  src/pace.cpp
  src/race.cpp
  src/records.cpp
  src/route.cpp
  src/sounds.cpp
  src/sprites.cpp
  src/style.cpp
)
target_include_directories(ssx_online PUBLIC include)
target_link_libraries(ssx_online PUBLIC ssx_party ssx_rhi ssx_audio ssx_net ssx_vfs)
ssx_target_defaults(ssx_online)

ssx_add_shaders(ssx_online NAME course SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/course.hlsl")
ssx_add_shaders(ssx_online NAME course_figure SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/course_figure.hlsl")
ssx_add_shaders(ssx_online NAME course_sprite SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/course_sprite.hlsl")
ssx_add_shaders(ssx_online NAME course_post SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/course_post.hlsl")
ssx_add_shaders(ssx_online NAME course_shot SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/course_shot.hlsl")
ssx_add_shaders(ssx_online NAME course_mark SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/course_mark.hlsl")

# The games. Each is a choice of equal standing: the engine above never names, includes or links one.
add_subdirectory(src/ea)
add_subdirectory(src/ssx3)
add_subdirectory(src/tricky)
add_subdirectory(src/ssx)
