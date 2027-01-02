// A surface whose light was worked out ahead (a light map or the colours of its vertices), with a mod's bump map
// (host/host_api.h, SsxGfxDraw::relief): game_draw's fragment shader, which makes the finished colour more or less by how far
// the map turns the surface to the sun or from it, towards the colour of the shade. The light as a whole stays as it is. With
// game_skin's vertex shader; game_relief_strip has game_draw's, for what the game's side works out itself near the camera.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md), besides theirs:
//   fragment samplers   slot 3 the normal map
//   fragment uniforms   SPIR-V set 3 / DXIL b1, space3
#define SSX_RELIEF
#define SSX_MESH

cbuffer ReliefUniforms : register(b1, space3) {
  float4 eyeRows[3];  // as in SsxGfxDraw::relief, with the shade's colour in w
  float4 sun;
};

#include "game_bump.hlsli"
#include "game_skin.hlsl"
#include "game_draw.hlsl"
