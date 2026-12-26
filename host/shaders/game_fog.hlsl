// A game module's table fog pass (host/host_api.h, SSX_GFX_PASS_FOG): each pixel's weight from the frame's depth,
// blended so that the result is colour * w + fog * (1 - w). From SSX3AR's fog shader (port/game/graphics_gl.cpp).
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the frame's depth
//   fragment uniforms   SPIR-V set 3 / DXIL b0, space3

cbuffer FogUniforms : register(b0, space3) {
  float indexScale;
  float nearIndex;
  float farIndex;
  float exponent;   // 0 linear, 1 exp, 2 exp squared, 3 exp without steps
  float density;
  float3 colour;
  float reversed;  // 1 when the depth is 1 near .. 0 far
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float> depth : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState depthSampler : register(s0, space2);

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

VSOutput VSMain(uint id : SV_VertexID) {
  float2 p = float2((id == 1) ? 3.0 : -1.0, (id == 2) ? 3.0 : -1.0);
  VSOutput o;
  o.position = float4(p, 0.0, 1.0);
  o.uv = float2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  return o;
}

float4 PSMain(VSOutput i) : SV_Target {
  float nearness = depth.Sample(depthSampler, i.uv);
  if (reversed < 0.5) nearness = 1.0 - nearness;
  if (exponent > 2.5) {
    // Without the table's steps.
    float at = max(nearness * indexScale, farIndex);
    float amount = density * 0.1 * max(nearIndex - at, 0.0) / max(nearIndex - farIndex, 1e-4);
    return float4(colour, saturate(exp(-amount)));
  }
  float index = min(floor(nearness * indexScale), 255.0);
  float range = max(nearIndex - farIndex + 1.0, 1.0);
  float w;
  if (index >= nearIndex) {
    w = 1.0;
  } else if (exponent < 0.5) {
    w = clamp(floor((max(farIndex, index) - farIndex) * 128.0 / range), 0.0, 128.0) / 128.0;
  } else {
    float x = density * 0.1 * (nearIndex - max(farIndex, index) + 1.0) / range;
    w = saturate(exp(exponent < 1.5 ? -x : -(x * x)));
  }
  return float4(colour, w);
}
