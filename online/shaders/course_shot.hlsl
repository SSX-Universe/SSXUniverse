// A course its own game drew (online/include/ssx/online/course_picture.h) as the start of SSX Online's picture: its
// colours, and its depth turned into this renderer's. The game's depth goes as depthNear + depthFar / distance (distance
// along the view, in metres); this renderer's is reversed, kNear / distance, 0 endlessly far. One triangle over the target.
// The fragment shader writes the depth (SV_Depth); a CPU rasteriser does the same per pixel.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the colours, slot 1 the depth
//   fragment uniforms   SPIR-V set 3 / DXIL space3: b0

cbuffer ShotUniforms : register(b0, space3) {
  float depthNear;
  float depthFar;
  float nearPlane;  // this renderer's kNear
  float unused0;
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> colours : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState colourSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float> depths : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState depthSampler : register(s1, space2);

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
};

VSOutput VSMain(uint vertex : SV_VertexID) {
  VSOutput o;
  o.uv = float2((vertex << 1) & 2, vertex & 2);
  o.position = float4(o.uv.x * 2.0 - 1.0, 1.0 - o.uv.y * 2.0, 0.0, 1.0);
  return o;
}

struct PSOutput {
  float4 colour : SV_Target;
  float depth : SV_Depth;
};

PSOutput PSMain(VSOutput i) {
  PSOutput o;
  o.colour = float4(colours.SampleLevel(colourSampler, i.uv, 0).rgb, 1.0);
  const float d = depths.SampleLevel(depthSampler, i.uv, 0);
  // inverse distance = (d - depthNear) / depthFar; nothing drawn there (the cleared far depth) is endlessly far.
  const float inverse = depthFar != 0.0 ? (d - depthNear) / depthFar : 0.0;
  o.depth = d >= 1.0 ? 0.0 : saturate(inverse * nearPlane);
  return o;
}
