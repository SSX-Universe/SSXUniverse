// A game's meshes whose texture has maps from a mod (host/host_api.h, SsxGfxTextureCommand::bump and gloss): game_skin's vertex
// shader and game_draw's fragment shader, with the lamps worked out for each pixel in place of each vertex. Everything else is
// drawn by those two as they are, so a game without such a mod pays nothing for this.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md), besides theirs:
//   fragment samplers   slot 3 the normal map, slot 4 the gloss map
//   fragment uniforms   SPIR-V set 3 / DXIL b1, space3
#define SSX_MAPS
#define SSX_MESH

cbuffer MapUniforms : register(b1, space3) {
  float4 lampRows[9];  // as in SsxGfxSkin: the ambient colour, then each lamp's direction and colour
  int mapLamps;
  int hasBump;
  int hasGloss;
  int strongest;  // which lamp is
};

#include "game_bump.hlsli"
[[vk::combinedImageSampler]] [[vk::binding(4, 2)]] Texture2D<float4> glossMap : register(t4, space2);
[[vk::combinedImageSampler]] [[vk::binding(4, 2)]] SamplerState sampler4 : register(s4, space2);

// The lamps' light at a pixel, 0..1 as the vertex colours are, and what shines there. As on SSX Tricky's Xbox version, the
// relief and the shine are the strongest lamp's alone: the others only see the surface as it is without the map.
// The shine is given as that lamp's colour and how much of it there is.
void Light(float3 normal, float3 seen, float2 uv, out float3 lit, out float3 shining, out float3 shine) {
  const float length2 = dot(normal, normal);
  const float3 smooth = length2 > 1e-12 ? normal / sqrt(length2) : float3(0.0, 0.0, 1.0);
  const float3 n = hasBump != 0 ? Bumped(smooth, seen, uv) : smooth;
  lit = lampRows[0].rgb;
  shining = shine = float3(0.0, 0.0, 0.0);
  for (int l = 0; l < mapLamps; ++l) {
    const float3 d = lampRows[1 + l * 2].xyz, colour = lampRows[2 + l * 2].rgb;
    lit += max(dot(l == strongest ? n : smooth, d), 0.0) * colour;
    if (l != strongest || hasGloss == 0 || dot(smooth, d) <= 0.0) continue;
    const float3 h = d - normalize(seen);
    const float s = max(dot(n, h) / max(length(h), 1e-4), 0.0), s2 = s * s, s4 = s2 * s2;
    shining = colour;
    // Ours, not the Xbox's: with no relief to break it up, a shine that wide turns the whole of a flat board white.
    const float s8 = s4 * s4, s16 = s8 * s8;
    shine = (hasBump != 0 ? s8 : s16 * s16 * 0.5) * glossMap.Sample(sampler4, uv).rgb;
  }
  lit = saturate(lit);
}

#include "game_skin.hlsl"
#include "game_draw.hlsl"
