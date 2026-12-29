// The vertex shader of a game draw with visible_rect set (host/host_api.h, SsxGfxDraw): the colour's alpha is
// multiplied by how much of the rectangle the frame's depth leaves in view. Light halos and the sun fade this way as
// they go behind things, or get smaller (shrinks). Worked out per vertex, as a sprite has few of those and covers many pixels. The fragment
// shader it is used with is game_draw's; the one here only fills the build's vertex and fragment pair.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   vertex samplers   SPIR-V set 0 / DXIL space0: slot 0 the frame's depth
//   vertex uniforms   SPIR-V set 1 / DXIL b0, space1

cbuffer VisibleUniforms : register(b0, space1) {
  float4 rect;    // x, y, w, h in frame pixels (whole numbers)
  float4 bounds;  // x0, y0, x1, y1: samples outside are left out
  float depth;    // the point's depth: a sample at this or further leaves it in view
  float scale;    // texels of the depth texture to a frame pixel
  float reversed; // 1 when the depth is 1 near .. 0 far, so that further is less
  float shrinks;  // 1: the corners move towards centre instead, and the alpha stays
  float2 centre;  // in clip space
  float none;     // with full above 0: so many pixels in view are nothing, and full are all
  float full;
};

[[vk::combinedImageSampler]] [[vk::binding(0, 0)]] Texture2D<float> frameDepth : register(t0, space0);
[[vk::combinedImageSampler]] [[vk::binding(0, 0)]] SamplerState depthSampler : register(s0, space0);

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
};

float Visibility() {
  const int w = clamp(int(rect.z), 1, 16);
  const int h = clamp(int(rect.w), 1, 16);
  float samples = 0.0;
  float visible = 0.0;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const float2 p = rect.xy + float2(x, y);
      if (p.x < bounds.x || p.y < bounds.y || p.x >= bounds.z || p.y >= bounds.w) continue;
      samples += 1.0;
      const float d = frameDepth.Load(int3((p + 0.5) * scale, 0));
      if (reversed > 0.5 ? d <= depth : d >= depth) visible += 1.0;
    }
  }
  if (full > 0.0) return max((visible - none) / (full - none), 0.0);
  const float area = float(w * h);
  if (samples == area) return visible / area;
  const float half_ = area * 0.5;
  return max((visible - half_) / half_, 0.0);
}

VSOutput VSMain(VSInput i) {
  VSOutput o;
  const float share = Visibility();
  const bool smaller = shrinks > 0.5;
  o.position = smaller ? float4(centre + (i.pos.xy - centre) * share, i.pos.zw) : i.pos;
  o.uv = i.uv;
  o.colour = float4(i.colour.rgb, smaller ? i.colour.a : i.colour.a * share);
  o.uv1 = i.uv1;
  return o;
}

float4 PSMain(VSOutput i) : SV_Target { return i.colour; }
