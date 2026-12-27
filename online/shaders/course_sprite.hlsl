// The pictures that hang in a course's air (online/include/ssx/online/course_effects.h): each is two triangles turned to
// the eye, tested against the finished course's depth here rather than by the pipeline, so that they can fade where
// they meet a surface and lamps can tell how much of themselves is in view.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   vertex samplers     SPIR-V set 0 / DXIL space0: slot 0 the course's depth
//   vertex uniforms     SPIR-V set 1 / DXIL b0, space1
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the picture, slot 1 the course's depth
// Depth is near / distance: 1 at the near plane, 0 endlessly far.

cbuffer SpriteUniforms : register(b0, space1) {
  float4 clipRows[4];
  float4 from;  // the eye's place, taken off a point first
  float2 depthSize;
  float nearPlane;
  float aspect;
};

[[vk::combinedImageSampler]] [[vk::binding(0, 0)]] Texture2D<float> behind : register(t0, space0);
[[vk::combinedImageSampler]] [[vk::binding(0, 0)]] SamplerState behindSampler : register(s0, space0);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] Texture2D<float4> picture : register(t0, space2);
[[vk::combinedImageSampler]] [[vk::binding(0, 2)]] SamplerState pictureSampler : register(s0, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] Texture2D<float> courseDepth : register(t1, space2);
[[vk::combinedImageSampler]] [[vk::binding(1, 2)]] SamplerState courseDepthSampler : register(s1, space2);

struct VSInput {
  float3 position : TEXCOORD0;
  float2 uv : TEXCOORD1;
  float4 colour : TEXCOORD2;
  float4 seen : TEXCOORD3;  // a place, and how far around it (of the picture's half height) to look for what hides it
  float2 edge : TEXCOORD4;  // how deep it fades where it meets a surface: metres, or below 0 for no test; 1 for the sun, 2 for a glint
};

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 colour : TEXCOORD1;
  float4 edge : TEXCOORD2;  // the fade, 1 / depthSize.x and .y, and the kind above
  float distance : TEXCOORD3;
};

float4 Clip(float3 world) {
  const float4 p = float4(world - from.xyz, 1.0);
  return float4(dot(clipRows[0], p), dot(clipRows[1], p), dot(clipRows[2], p), dot(clipRows[3], p));
}

VSOutput VSMain(VSInput i) {
  VSOutput o;
  o.position = Clip(i.position);
  o.uv = i.uv;
  o.colour = i.colour;
  o.edge = float4(i.edge.x, 1.0 / depthSize, i.edge.y);
  o.distance = o.position.w;
  if (i.seen.w > 0.0) {
    const float4 c = Clip(i.seen.xyz);
    float open = 0.0;
    if (c.w > nearPlane) {
      const float2 middle = c.xy / c.w;
      // The sun is behind everything; a lamp is at its own distance.
      const float depth = i.edge.y > 0.5 && i.edge.y < 1.5 ? 0.0 : c.z / c.w;
      for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
          const float2 at = middle + (float2(x, y) - 1.5) / 1.5 * i.seen.w * float2(1.0 / aspect, 1.0);
          const float2 uv = clamp(float2(at.x * 0.5 + 0.5, 0.5 - at.y * 0.5), 0.001, 0.999);
          open += behind.SampleLevel(behindSampler, uv, 0) <= depth ? 1.0 / 16.0 : 0.0;
        }
      }
    }
    o.colour.a *= open;
    if (open <= 0.0) o.position = float4(2.0, 2.0, 0.0, 1.0);  // out of the picture: nothing to draw
  }
  return o;
}

float4 PSMain(VSOutput i) : SV_Target {
  float4 c = picture.Sample(pictureSampler, i.uv) * i.colour;
  if (i.edge.x >= 0.0) {
    const float depth = courseDepth.SampleLevel(courseDepthSampler, i.position.xy * i.edge.yz, 0);
    const float own = i.position.z;
    if (depth > own) discard;
    if (i.edge.x > 0.0 && depth > 0.0) {
      // In depths' own terms: near / depth is the distance.
      const float room = i.distance * (own / depth - 1.0);
      c.a *= saturate(room / i.edge.x);
    }
  }
  c = saturate(c);
  if (i.edge.w > 1.5) c.rgb = 1.0;  // only its strength counts
  return float4(c.rgb * c.a, c.a);
}
