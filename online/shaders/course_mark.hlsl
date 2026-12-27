// Riders' shadows (online/src/marks.cpp), laid over the finished ground by its depth, which is read here, so the pipeline has
// no depth test.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the course's depth, slot 1 the shadows' shapes
//   fragment uniforms   SPIR-V set 3 / DXIL b0, space3
// Depth is near / distance: 1 at the near plane, 0 endlessly far.

cbuffer FragmentUniforms : register(b0, space3) {
  float3 eye;
  float nearPlane;
  float3 forward;
  float unusedForward;
  float3 right;       // times what the edge of the picture is off its middle, a metre ahead
  float strength;     // what a shadow takes away
  float3 up;
  float unusedUp;
  float4 ground;      // the square of a shadow, then what is above this height has none
  float4 cell;        // where in the texture that square is: from, size
  float2 pixel;       // 1 / the picture's size
  float2 unusedFragment;
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float> courseDepth : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState courseDepthSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float4> picture : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState pictureSampler : register(s1, space2);

struct VSInput {
  float3 position : TEXCOORD0;
  float2 uv : TEXCOORD1;
  float4 colour : TEXCOORD2;
  float4 normal : TEXCOORD3;
};

float4 VSMain(VSInput i) : SV_Position { return float4(i.position.xy, 0.5, 1.0); }

float4 PSMain(float4 position : SV_Position) : SV_Target {
  const float2 at = position.xy * pixel;
  const float depth = courseDepth.SampleLevel(courseDepthSampler, at, 0);
  if (depth <= 0.0) discard;
  const float2 off = float2(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0);
  const float3 place = eye + (forward + right * off.x + up * off.y) * (nearPlane / depth);
  const float2 on = (place.xy - ground.xy) * ground.z;
  if (max(abs(on.x), abs(on.y)) >= 0.99 || place.z > ground.w) discard;
  const float2 uv = cell.xy + (float2(on.x, -on.y) * 0.5 + 0.5) * cell.zw;
  // Four samples a little apart: a soft edge, as the sky's light gives one.
  const float2 apart = cell.zw * 0.004;
  float shade = 0.0;
  shade += picture.SampleLevel(pictureSampler, uv + apart * float2(-1.0, -0.5), 0).r;
  shade += picture.SampleLevel(pictureSampler, uv + apart * float2(0.5, -1.0), 0).r;
  shade += picture.SampleLevel(pictureSampler, uv + apart * float2(1.0, 0.5), 0).r;
  shade += picture.SampleLevel(pictureSampler, uv + apart * float2(-0.5, 1.0), 0).r;
  return float4((shade * 0.25 * strength).xxx, 0.0);
}
