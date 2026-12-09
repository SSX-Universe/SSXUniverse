// UI shader: anti-aliased rounded-rect shapes (signed distance field) and
// alpha-mask glyphs in one pipeline, so a whole screen batches into one draw call
// per clip rectangle.
//
// Compiled by DXC at build time to SPIR-V (Vulkan) and DXIL (Direct3D 12); see
// cmake/Shaders.cmake. Resource bindings follow SDL_GPU's layout so the same source
// works on every backend (docs/adr/0002-sdl-gpu-backend.md):
//   vertex uniforms      SPIR-V set 1 / DXIL b0, space1
//   fragment samplers    SPIR-V set 2 / DXIL t0+s0 and t1+s1, space2 (texture and sampler combined):
//                        slot 0 = glyph atlas (R8), slot 1 = the current image (RGBA, premultiplied)
//   vertex inputs        TEXCOORD0..N, matching the attribute locations

cbuffer VertexUniforms : register(b0, space1) {
  float2 screenSize;  // backbuffer size in pixels
  float2 unused;      // pads the block to 16 bytes
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float> atlas : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState atlasSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float4> image : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState imageSampler : register(s1, space2);

struct VSInput {
  float2 pos : TEXCOORD0;       // pixels
  float2 uv : TEXCOORD1;        // glyph atlas coordinates
  float2 local : TEXCOORD2;     // position relative to the shape centre, pixels
  float2 halfSize : TEXCOORD3;  // shape half extents, pixels
  float3 shape : TEXCOORD4;     // x = corner radius, y = stroke width (<= 0 fills), z = kind (0 shape, 1 glyph, 2 image)
  float4 color : TEXCOORD5;
};

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 local : TEXCOORD1;
  nointerpolation float2 halfSize : TEXCOORD2;
  nointerpolation float3 shape : TEXCOORD3;
  float4 color : TEXCOORD4;
};

VSOutput VSMain(VSInput i) {
  VSOutput o;
  // Pixel coordinates (origin top-left, y down) to clip space. SDL_GPU uses the D3D
  // convention (y up) on every backend and flips for Vulkan itself.
  float2 ndc = (i.pos / screenSize) * 2.0 - 1.0;
  o.position = float4(ndc.x, -ndc.y, 0.0, 1.0);
  o.uv = i.uv;
  o.local = i.local;
  o.halfSize = i.halfSize;
  o.shape = i.shape;
  o.color = i.color;
  return o;
}

float sdRoundedBox(float2 p, float2 b, float r) {
  float2 q = abs(p) - b + r;
  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

float4 PSMain(VSOutput i) : SV_Target {
  if (i.shape.z > 1.5) {
    // Images are stored premultiplied so filtering never darkens their edges; undo it here
    // because the pipeline blends straight alpha.
    float4 c = image.Sample(imageSampler, i.uv);
    float3 rgb = c.a > 0.0 ? c.rgb / c.a : float3(0.0, 0.0, 0.0);
    return float4(rgb * i.color.rgb, c.a * i.color.a);
  }
  if (i.shape.z > 0.5) {
    float a = atlas.Sample(atlasSampler, i.uv);
    return float4(i.color.rgb, i.color.a * a);
  }

  float radius = min(i.shape.x, min(i.halfSize.x, i.halfSize.y));
  float d = sdRoundedBox(i.local, i.halfSize, radius);
  float coverage = saturate(0.5 - d);
  if (i.shape.y > 0.0) {
    coverage *= saturate(d + i.shape.y + 0.5);
  }
  return float4(i.color.rgb, i.color.a * coverage);
}
