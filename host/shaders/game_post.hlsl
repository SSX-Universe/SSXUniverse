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
  int mode;       // 0 copy, 1 fill, 2 copy as it is (alpha too), 3 copy of part of the source, 4 the picture into the window
  float3 unused;
  float4 look;    // mode 4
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

// What the player has for every game's picture (Settings > Graphics), `look`: x sharpening 0..1, y the power of brightening,
// z the factor of darkening.
float3 Looks(float2 uv, float3 c, float4 look) {
  if (look.x > 0.0) {
    // From the four around it, a pixel of the picture away, or of the window where that is coarser. Kept to what is
    // there already, so edges get no light or dark lines beside them.
    float w, h;
    source.GetDimensions(w, h);
    const float2 step = max(1.0 / float2(w, h), fwidth(uv));
    const float3 a = source.SampleLevel(sourceSampler, uv + float2(step.x, 0), 0).rgb, b = source.SampleLevel(sourceSampler, uv - float2(step.x, 0), 0).rgb;
    const float3 d = source.SampleLevel(sourceSampler, uv + float2(0, step.y), 0).rgb, e = source.SampleLevel(sourceSampler, uv - float2(0, step.y), 0).rgb;
    c = clamp(c + (c - (a + b + d + e) * 0.25) * look.x * 2.0, min(c, min(min(a, b), min(d, e))), max(c, max(max(a, b), max(d, e))));
  }
  return c;
}
float3 Lit(float3 c, float4 look) { return (look.y == 1.0 ? saturate(c) : pow(saturate(c), look.y)) * look.z; }

float4 PSMain(VSOutput i) : SV_Target {
  if (mode == 1) return fill;
  if (mode == 2) return source.Sample(sourceSampler, i.uv);
  if (mode == 4) return float4(Lit(Looks(i.uv, source.SampleLevel(sourceSampler, i.uv, 0).rgb, look), look), 1.0);
  float2 uv = mode == 3 ? fill.xy + i.uv * fill.zw : i.uv;
  float3 c = source.Sample(sourceSampler, uv).rgb;
  return float4(min(c * scale.rgb + add.rgb, 1.0), scale.a);
}
