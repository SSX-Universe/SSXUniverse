// SSX Online's courses: a texture, baked light from the vertices and an optional light map, then haze by distance.
// Blending and depth are pipeline state (online/src/course_renderer.cpp). Baked light has 128 / 255 as 1.0, so it can
// brighten as well as shade.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   vertex uniforms     SPIR-V set 1 / DXIL space1: b0 for the frame, b1 for the part
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the texture, slot 1 the light map,
//                       slot 2 what it reflects
//   fragment uniforms   SPIR-V set 3 / DXIL space3: b0 for the frame, b1 for the material

cbuffer VertexUniforms : register(b0, space1) {
  float4 clipRows[4];  // from there to clip space, a row each
  float4 from;         // the eye's place, taken off first (0 for the sky)
};

cbuffer PlaceUniforms : register(b1, space1) {
  float4 worldRows[3];  // a part's own space to the world, a row each
  float2 uvOffset;
  float nearer;        // added to its depth
  float unusedPlace;
};

cbuffer FrameUniforms : register(b0, space3) {
  float3 fogColour;
  float fogDensity;
  float fogInverseNear;  // 1 / distance
  float fogInverseRange; // 1 / (1 / near - 1 / far)
  float fogAlways;       // 1: as thick as it gets (the sky)
  float unused0;
  float3 eye;
  float unused1;
  float4 groundTurn;     // how far what the ground mirrors is turned: the sines and cosines of two angles
};

cbuffer MaterialUniforms : register(b1, space3) {
  float alphaCutoff;
  float lit;      // 1: the light map applies
  float addsLight; // 1: drawn on top as light, which shines through the haze
  float reflects;        // CourseReflection: 0 nothing, 1 what is around, 2 as the ground does
  float reflectsByAlpha; // 1: as much as the texture is opaque
  float strength;        // below 1 for what is fading away
  float hides;           // 1: the texture's alpha isn't opacity
  float reflectsBy;      // how much of what it reflects is added
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> baseTexture : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState baseSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float4> lightMap : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState lightSampler : register(s1, space2);

[[vk::combinedImageSampler]] [[vk::binding(2, 2)]] Texture2D<float4> surroundings : register(t2, space2);
[[vk::combinedImageSampler]] [[vk::binding(2, 2)]] SamplerState surroundingsSampler : register(s2, space2);

static const float kLightScale = 255.0 / 128.0;

struct VSInput {
  float3 position : TEXCOORD0;
  float2 uv : TEXCOORD1;
  float2 lightUv : TEXCOORD2;
  float4 colour : TEXCOORD3;
  float4 normal : TEXCOORD4;
};

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 lightUv : TEXCOORD1;
  float4 colour : TEXCOORD2;
  float distance : TEXCOORD3;
  float3 world : TEXCOORD4;
  float3 normal : TEXCOORD5;
  float glow : TEXCOORD6;  // light added on top
};

VSOutput VSMain(VSInput i) {
  const float4 own = float4(i.position, 1.0);
  const float4 p = float4(dot(worldRows[0], own), dot(worldRows[1], own), dot(worldRows[2], own), 1.0);
  VSOutput o;
  const float4 q = float4(p.xyz - from.xyz, 1.0);
  o.position = float4(dot(clipRows[0], q), dot(clipRows[1], q), dot(clipRows[2], q), dot(clipRows[3], q));
  o.position.z += nearer * o.position.w;
  o.uv = i.uv + uvOffset;
  o.lightUv = i.lightUv;
  o.colour = i.colour;
  o.distance = o.position.w;
  o.world = p.xyz;
  o.glow = i.normal.w;
  const float3 n = i.normal.xyz * 2.0 - 1.0;
  o.normal = float3(dot(worldRows[0].xyz, n), dot(worldRows[1].xyz, n), dot(worldRows[2].xyz, n));
  return o;
}

// Where in the picture of the surroundings a surface's reflection is found: its middle for one that faces the eye, its
// rim for one seen edge on.
float2 ReflectionAt(float3 world, float3 normal) {
  const float3 n = normalize(normal);
  if (reflects < 1.5) {
    const float3 forward = normalize(world - eye);
    const float3 right = normalize(cross(forward, float3(0.0, 0.0, 1.0)) + float3(1e-5, 0.0, 0.0));
    return float2(0.5 + 0.5 * dot(n, right), 0.5 - 0.5 * dot(n, cross(right, forward)));
  }
  const float3 a = float3(n.x * groundTurn.z - n.z * groundTurn.w, n.y, n.x * groundTurn.w + n.z * groundTurn.z);
  return float2(0.5 + 0.5 * a.x, 0.5 - 0.5 * (a.y * groundTurn.x + a.z * groundTurn.y));
}

float4 PSMain(VSOutput i) : SV_Target {
  const float4 light = lightMap.Sample(lightSampler, i.lightUv);
  float4 c = baseTexture.Sample(baseSampler, i.uv) * i.colour * kLightScale;
  if (c.a < alphaCutoff) discard;
  if (lit > 0.5) c.rgb = max(c.rgb - light.rgb, 0.0) * light.a * kLightScale;
  c = saturate(c);
  c.rgb = saturate(c.rgb + i.glow);
  if (reflects > 0.5) {
    float3 mirrored = surroundings.Sample(surroundingsSampler, ReflectionAt(i.world, i.normal)).rgb;
    if (reflects < 1.5) mirrored *= saturate(i.colour.rgb * kLightScale);
    c.rgb = saturate(c.rgb + mirrored * (reflectsByAlpha > 0.5 ? c.a : 1.0) * reflectsBy);
  }

  // The haze thickens with 1 / distance, as a console's depth buffer does, so most of it comes on early.
  const float far = saturate((fogInverseNear - 1.0 / max(i.distance, 0.001)) * fogInverseRange);
  const float clear = exp(-fogDensity * max(far, fogAlways));
  if (addsLight < 0.5) c.rgb = lerp(fogColour, c.rgb, clear);
  c.a = hides > 0.5 ? (strength < 1.0 ? strength : c.a) : c.a * strength;
  return c;
}
