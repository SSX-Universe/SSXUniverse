// game_relief for draws without meshes. Its fragment shader is the same.
#define SSX_RELIEF

cbuffer ReliefUniforms : register(b1, space3) {
  float4 eyeRows[3];  // as in SsxGfxDraw::relief, with the shade's colour in w
  float4 sun;
};

#include "game_bump.hlsli"
#include "game_draw.hlsl"
