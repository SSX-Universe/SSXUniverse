# The game host (ROADMAP Phase 6, docs/adr/0005-decomp-integration.md): the C boundary game modules see
# (include/ssx/host/host_api.h), the session that runs a module, and the player that draws its frames through the
# RHI. Above the RHI and the platform layer; the app uses it, games only see host_api.h.
add_library(ssx_host STATIC
  src/game_session.cpp
  src/gfx_player.cpp
  src/picture_loader.cpp
)
target_include_directories(ssx_host PUBLIC include)
target_link_libraries(ssx_host PUBLIC ssx_rhi ssx_platform ssx_core)
ssx_target_defaults(ssx_host)

ssx_add_shaders(ssx_host NAME game_draw SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_draw.hlsl")
ssx_add_shaders(ssx_host NAME game_skin SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_skin.hlsl")
ssx_add_shaders(ssx_host NAME game_maps SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_maps.hlsl"
  INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_skin.hlsl" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_draw.hlsl" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_bump.hlsli")
ssx_add_shaders(ssx_host NAME game_relief SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_relief.hlsl"
  INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_skin.hlsl" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_draw.hlsl" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_bump.hlsli")
ssx_add_shaders(ssx_host NAME game_relief_strip SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_relief_strip.hlsl"
  INCLUDES "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_draw.hlsl" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_bump.hlsli")
ssx_add_shaders(ssx_host NAME game_visible SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_visible.hlsl")
ssx_add_shaders(ssx_host NAME game_post SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_post.hlsl")
ssx_add_shaders(ssx_host NAME game_fog SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/game_fog.hlsl")
