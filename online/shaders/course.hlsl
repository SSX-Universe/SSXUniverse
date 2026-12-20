// SSX Online's courses: a texture, baked light from the vertices and an optional light map, then haze by distance.
// Blending and depth are pipeline state (online/src/course_renderer.cpp). Baked light has 128 / 255 as 1.0, so it can
// brighten as well as shade.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   vertex uniforms     SPIR-V set 1 / DXIL space1: b0 for the frame, b1 for the part
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the texture, slot 1 the light map
//   fragment uniforms   SPIR-V set 3 / DXIL space3: b0 for the frame, b1 for the material

cbuffer VertexUniforms : register(b0, space1) {
  float4 clipRows[4];  // world to clip space, a row each
};

cbuffer PlaceUniforms : register(b1, space1) {
  float4 worldRows[3];  // a part's own space to the world, a row each
  float2 uvOffset;
  float2 unusedPlace;
};

cbuffer FrameUniforms : register(b0, space3) {
  float3 fogColour;
  float fogDensity;
  float fogInverseNear;  // 1 / distance
  float fogInverseRange; // 1 / (1 / near - 1 / far)
  float fogAlways;       // 1: as thick as it gets (the sky)
  float unused0;
};

cbuffer MaterialUniforms : register(b1, space3) {
  float alphaCutoff;
  float lit;      // 1: the light map applies
  float addsLight; // 1: drawn on top as light, which shines through the haze
  float unused1;
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> baseTexture : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState baseSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float4> lightMap : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState lightSampler : register(s1, space2);

static const float kLightScale = 255.0 / 128.0;

struct VSInput {
  float3 position : TEXCOORD0;
  float2 uv : TEXCOORD1;
  float2 lightUv : TEXCOORD2;
  float4 colour : TEXCOORD3;
};

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 lightUv : TEXCOORD1;
  float4 colour : TEXCOORD2;
  float distance : TEXCOORD3;
};

VSOutput VSMain(VSInput i) {
  const float4 own = float4(i.position, 1.0);
  const float4 p = float4(dot(worldRows[0], own), dot(worldRows[1], own), dot(worldRows[2], own), 1.0);
  VSOutput o;
  o.position = float4(dot(clipRows[0], p), dot(clipRows[1], p), dot(clipRows[2], p), dot(clipRows[3], p));
  o.uv = i.uv + uvOffset;
  o.lightUv = i.lightUv;
  o.colour = i.colour;
  o.distance = o.position.w;
  return o;
}

float4 PSMain(VSOutput i) : SV_Target {
  const float4 light = lightMap.Sample(lightSampler, i.lightUv);
  float4 c = baseTexture.Sample(baseSampler, i.uv) * i.colour * kLightScale;
  if (c.a < alphaCutoff) discard;
  if (lit > 0.5) c.rgb = max(c.rgb - light.rgb, 0.0) * light.a * kLightScale;
  c = saturate(c);

  // The haze thickens with 1 / distance, as a console's depth buffer does, so most of it comes on early.
  const float far = saturate((fogInverseNear - 1.0 / max(i.distance, 0.001)) * fogInverseRange);
  const float clear = exp(-fogDensity * max(far, fogAlways));
  if (addsLight < 0.5) c.rgb = lerp(fogColour, c.rgb, clear);
  return c;
}
