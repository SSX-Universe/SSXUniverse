// Full-screen passes of a game module's frame (host/host_api.h): copies with a colour scale and add (the display
// filter, screen grabs, tint passes, the picture into the window), and solid fills (clears of part of a target).
// One triangle covers the viewport; the scissor limits it to a rectangle.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the source
//   fragment uniforms   SPIR-V set 3 / DXIL b0, space3

cbuffer PostUniforms : register(b0, space3) {
  float4 scale;   // rgb multiplier; a: the alpha written
  float4 add;     // rgb added after the multiplier
  float4 fill;    // mode 1: the colour written; mode 3: the source's uv rectangle (x, y, w, h)
  int mode;       // 0 copy, 1 fill, 2 copy as it is (alpha too), 3 copy of part of the source
  float3 unused;
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> source : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState sourceSampler : register(s0, space2);

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

VSOutput VSMain(uint id : SV_VertexID) {
  // A triangle with corners (-1,-1), (3,-1), (-1,3): it covers the viewport, uv 0..1 across it (v down).
  float2 p = float2((id == 1) ? 3.0 : -1.0, (id == 2) ? 3.0 : -1.0);
  VSOutput o;
  o.position = float4(p, 0.0, 1.0);
  o.uv = float2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  return o;
}

float4 PSMain(VSOutput i) : SV_Target {
  if (mode == 1) return fill;
  if (mode == 2) return source.Sample(sourceSampler, i.uv);
  float2 uv = mode == 3 ? fill.xy + i.uv * fill.zw : i.uv;
  float3 c = source.Sample(sourceSampler, uv).rgb;
  return float4(min(c * scale.rgb + add.rgb, 1.0), scale.a);
}
