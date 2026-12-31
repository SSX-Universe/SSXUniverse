// What SSX Online does to a course's whole picture once it is drawn: the glow of its bright parts and its tint
// (CourseGlow and CourseTint, online/include/ssx/online/course.h). One shader for each step, told apart by `step`:
//   0  a small copy of the picture, less the threshold
//   1  a copy blurred into one half its size: four taps a little apart, as a console would add them up
//   2  the picture with the two widest copies on it, then tinted
//   3  the picture with `picture` of the one shown before it (slot 1) mixed in
// Every step draws one triangle over its whole target.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the source, slots 1 and 2 the wide and the widest copy
//   fragment uniforms   SPIR-V set 3 / DXIL space3: b0

cbuffer PostUniforms : register(b0, space3) {
  int step;
  float taps;        // step 0: the side of the square of taps that covers a pixel
  float2 tapSize;    // step 0: from tap to tap; step 1: how far the taps are from the middle
  float threshold;
  float gain;        // steps 0 and 1
  float wide;
  float widest;
  float3 tintScale;
  float picture;
  float3 tintAdd;
  float mirrored;    // step 2: 1 for left and right changed over
  float4 look;       // step 2: the player's sharpening and brightness
};

[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> source : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState sourceSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float4> wideCopy : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState wideSampler : register(s1, space2);
[[vk::combinedImageSampler]] [[vk::binding(2, 2)]] Texture2D<float4> widestCopy : register(t2, space2);
[[vk::combinedImageSampler]] [[vk::binding(2, 2)]] SamplerState widestSampler : register(s2, space2);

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

float3 Tap(float2 uv) { return source.SampleLevel(sourceSampler, uv, 0).rgb; }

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
  if (step == 0) {
    float3 sum = 0.0;
    const int n = int(taps);
    for (int y = 0; y < n; ++y) {
      for (int x = 0; x < n; ++x) sum += Tap(i.uv + (float2(x, y) - (taps - 1.0) * 0.5) * tapSize);
    }
    return float4(saturate(saturate(sum / (taps * taps) * gain) - threshold), 1.0);
  }
  if (step == 1) {
    // Each tap is cut down to a whole step of 255, as a console adds it: over three blurs that is some 6 steps less glow.
    const float2 at[4] = {float2(-1, -1), float2(1, 1), float2(1, -1), float2(-1, 1)};
    float3 sum = 0.0;
    for (int k = 0; k < 4; ++k) sum += floor(Tap(i.uv + tapSize * at[k]) * 255.0 * 0.25 * gain + 0.01) / 255.0;
    return float4(saturate(sum), 1.0);
  }
  if (step == 3) return float4(lerp(Tap(i.uv), wideCopy.SampleLevel(wideSampler, i.uv, 0).rgb, picture), 1.0);
  // Each stage is kept to what a picture can hold, as it is drawn on a console.
  if (mirrored > 0.0) i.uv.x = 1.0 - i.uv.x;
  float3 c = Looks(i.uv, Tap(i.uv), look);
  if (wide > 0.0) c = saturate(c * picture + wideCopy.SampleLevel(wideSampler, i.uv, 0).rgb * wide);
  if (widest > 0.0) c = saturate(c * picture + widestCopy.SampleLevel(widestSampler, i.uv, 0).rgb * widest);
  return float4(Lit(saturate(c * tintScale) + tintAdd, look), 1.0);
}
