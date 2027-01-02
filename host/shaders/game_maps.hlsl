// A game's meshes whose texture has maps from a mod (host/host_api.h, SsxGfxTextureCommand::bump and gloss): game_skin's vertex
// shader and game_draw's fragment shader, with the lamps worked out for each pixel in place of each vertex. Everything else is
// drawn by those two as they are, so a game without such a mod pays nothing for this.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md), besides theirs:
//   fragment samplers   slot 3 the normal map, slot 4 the gloss map
//   fragment uniforms   SPIR-V set 3 / DXIL b1, space3
#define SSX_MAPS

cbuffer MapUniforms : register(b1, space3) {
  float4 lampRows[9];  // as in SsxGfxSkin: the ambient colour, then each lamp's direction and colour
  int mapLamps;
  int hasBump;
  int hasGloss;
  int strongest;  // which lamp is
};

[[vk::combinedImageSampler]] [[vk::binding(3, 2)]] Texture2D<float4> bumpMap : register(t3, space2);
[[vk::combinedImageSampler]] [[vk::binding(3, 2)]] SamplerState sampler3 : register(s3, space2);
[[vk::combinedImageSampler]] [[vk::binding(4, 2)]] Texture2D<float4> glossMap : register(t4, space2);
[[vk::combinedImageSampler]] [[vk::binding(4, 2)]] SamplerState sampler4 : register(s4, space2);

// How the normal map turns a normal: the surface's own directions along u and v come from how the picture changes from pixel
// to pixel, as the games' models have none. `seen` is the place, from the eye.
float3 Bumped(float3 n, float3 seen, float2 uv) {
  const float3 p1 = ddx(seen), p2 = ddy(seen);
  const float2 t1 = ddx(uv), t2 = ddy(uv);
  const float3 a = cross(p2, n), b = cross(n, p1);
  const float facing = dot(a, p1) < 0.0 ? -1.0 : 1.0;
  const float3 u = (a * t1.x + b * t2.x) * facing, v = (a * t1.y + b * t2.y) * facing;
  const float longest = max(dot(u, u), dot(v, v));
  const float3 m = bumpMap.Sample(sampler3, uv).rgb * (255.0 / 127.5) - 128.0 / 127.5;
  if (!(longest > 1e-30)) return n;
  const float scale = 1.0 / sqrt(longest);
  const float3 turned = u * (m.x * scale) + v * (m.y * scale) + n * m.z;
  const float length2 = dot(turned, turned);
  return length2 > 1e-8 ? turned / sqrt(length2) : n;
}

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
