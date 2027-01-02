// A game module's draws (host/host_api.h, SsxGfxDraw): textured, coloured triangles and lines in clip space with the
// classic texture combine modes, a light map, the alpha test and an alpha scale. Blending and depth are pipeline
// state (host/src/gfx_player.cpp). The maths follows SSX3AR's GL shader (port/game/graphics_gl.cpp), done here in
// the console's 8-bit units so its rounding is the same.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 texture 0, slot 1 texture 1 (the light map), slot 2 a
//                       copy of the frame (the destination alpha test)
//   fragment uniforms   SPIR-V set 3 / DXIL b0, space3

cbuffer DrawUniforms : register(b0, space3) {
  int textured;      // texture 0 is bound
  int combine;       // SsxGfxCombine
  int textureAlpha;
  int lightmap;
  int alphaTest;     // SsxGfxCompare (0 always)
  float alphaRef;    // 0..1
  float colourScale;
  float alphaScale;
  int rgbFromAlpha;
  int destAlphaTest; // 0 off, 1 pass where the frame's alpha is 1, 2 where it is below
  float textureScale; // what texture 0's colours are multiplied by (SsxGfxTextureCommand::picture_brightness)
  float unused;
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> tex0 : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState sampler0 : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float4> tex1 : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState sampler1 : register(s1, space2);
[[vk::combinedImageSampler]] [[vk::binding(2, 2)]] Texture2D<float4> frameCopy : register(t2, space2);
[[vk::combinedImageSampler]] [[vk::binding(2, 2)]] SamplerState sampler2 : register(s2, space2);

#ifndef SSX_MESH  // those of meshes have game_skin's
struct VSInput {
  float4 pos : TEXCOORD0;
  float2 uv : TEXCOORD1;
  float4 colour : TEXCOORD2;
  float2 uv1 : TEXCOORD3;
};

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 colour : TEXCOORD1;
  float2 uv1 : TEXCOORD2;
#ifdef SSX_RELIEF
  float3 clip : TEXCOORD3;  // the position's x, y and w
#endif
};

VSOutput VSMain(VSInput i) {
  VSOutput o;
  o.position = i.pos;
  o.uv = i.uv;
  o.colour = i.colour;
  o.uv1 = i.uv1;
#ifdef SSX_RELIEF
  o.clip = i.pos.xyw;
#endif
  return o;
}
#endif

#ifdef SSX_RELIEF
// How much lighter or darker the sun leaves the surface as the map has it than as it is. Which way it faces comes from how
// its place changes from pixel to pixel.
float3 Relief(float3 clip, float2 uv) {
  const float3 seen = clip.x * eyeRows[0].xyz + clip.y * eyeRows[1].xyz + clip.z * eyeRows[2].xyz;
  const float3 across = cross(ddx(seen), ddy(seen));
  const float length2 = dot(across, across);
  if (!(length2 > 1e-20)) return 1.0;
  const float3 n = across * ((dot(across, seen) > 0.0 ? -1.0 : 1.0) / sqrt(length2));
  const float3 shade = float3(eyeRows[0].w, eyeRows[1].w, eyeRows[2].w);
  // Over what the level of the smooth surface would be, so that the snow as a whole stays as bright as it was.
  return lerp(shade, 1.0, saturate(dot(Bumped(n, seen, uv), sun.xyz))) / lerp(sun.w, 1.0, saturate(dot(n, sun.xyz)));
}
#endif

bool Compare(int op, float a, float b) {
  switch (op) {
    case 1: return false;
    case 2: return a < b;
    case 3: return a <= b;
    case 4: return a > b;
    case 5: return a >= b;
    case 6: return a == b;
    case 7: return a != b;
    default: return true;
  }
}

float4 PSMain(VSOutput i) : SV_Target {
  if (destAlphaTest != 0) {
    // The frame's alpha holds the console's alpha / 128: its top bit set reads as 1 (255 in 8 bits).
    bool set = frameCopy.Load(int3(i.position.xy, 0)).a >= 254.5 / 255.0;
    if (set != (destAlphaTest == 1)) discard;
  }
  // In bytes (0..255): the console's units, so floor() below rounds as it did.
  const float k = colourScale;
  float4 c = i.colour * 255.0;
#ifdef SSX_MAPS
  float3 lit, shining, shine;
  Light(i.normal, i.seen, i.uv, lit, shining, shine);
  c.rgb *= lit;
#endif
  float3 rgb = c.rgb;
  float a = c.a;
  if (textured != 0) {
    float4 t = tex0.Sample(sampler0, i.uv) * 255.0;
    t.rgb *= textureScale;
    float ta;
    if (combine == 0) {
      rgb = t.rgb * c.rgb * k / 255.0;
      ta = t.a * c.a * k / 255.0;
    } else if (combine == 1) {
      rgb = t.rgb;
      ta = t.a;
    } else if (combine == 2) {
      rgb = t.rgb * c.rgb * k / 255.0 + c.a;
      ta = t.a + c.a;
    } else {
      rgb = t.rgb * c.rgb * k / 255.0 + c.a;
      ta = t.a;
    }
    a = textureAlpha != 0 ? ta : c.a;
  }
  if (lightmap != 0) {
    float4 lm = tex1.Sample(sampler1, i.uv1) * 255.0;
    rgb = max(rgb - lm.rgb, 0.0) * lm.a * k / 255.0;
  }
#ifdef SSX_RELIEF
  rgb *= Relief(i.clip, i.uv);
#endif
#ifdef SSX_MAPS
  rgb += saturate(shining * k) * shine * 255.0;
#endif
  // A small bias: colours that are whole bytes come out of the products a hair under them.
  rgb = clamp(floor(rgb + 0.001), 0.0, 255.0);
  a = clamp(floor(a + 0.001), 0.0, 255.0);
  if (!Compare(alphaTest, a, floor(alphaRef * 255.0 + 0.5))) discard;
  const float fullA = a / 255.0 * alphaScale;
  const float outA = min(fullA, 1.0);
  if (rgbFromAlpha == 1) return float4(outA, outA, outA, outA);
  // What the alpha has over 1 goes into the colour, as blending only takes alphas up to there.
  if (rgbFromAlpha == 2) return float4(min(rgb / 255.0 * max(fullA, 1.0), 1.0), outA);
  return float4(rgb / 255.0, outA);
}
