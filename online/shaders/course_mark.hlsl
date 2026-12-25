// What riders leave on a course besides themselves (online/src/marks.cpp): their shadows and their tracks in the snow. Both
// are laid over the finished ground by its depth, which is read here, so the pipelines have no depth test.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   vertex uniforms     SPIR-V set 1 / DXIL b0, space1
//   fragment samplers   SPIR-V set 2 / DXIL space2: slot 0 the course's depth, slot 1 the shadow or the track's texture
//   fragment uniforms   SPIR-V set 3 / DXIL b0, space3
// Depth is near / distance: 1 at the near plane, 0 endlessly far.

cbuffer VertexUniforms : register(b0, space1) {
  float4 clipRows[4];   // for a track: world to clip space
  float4 square;        // for a shadow's shape: the square of the ground it is in (its middle, 1 / half its side)
  float vertexKind;     // 0 a rider's shape from above, 1 a shadow on the ground, 2 a track
  float3 unusedVertex;
};

cbuffer FragmentUniforms : register(b0, space3) {
  float3 eye;
  float nearPlane;
  float3 forward;
  float kind;
  float3 right;       // times what the edge of the picture is off its middle, a metre ahead
  float strength;     // a shape: how dark; a shadow: what it takes away; a track: its brightness
  float3 up;
  float tolerance;    // a track: how far from it the ground may be
  float4 ground;      // a shadow: the square, then what is above this height has none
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

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float alpha : TEXCOORD1;
  float3 world : TEXCOORD2;
  float3 normal : TEXCOORD3;
};

VSOutput VSMain(VSInput i) {
  VSOutput o;
  const float4 p = float4(i.position, 1.0);
  if (vertexKind < 0.5) o.position = float4((p.xy - square.xy) * square.z, 0.5, 1.0);
  else if (vertexKind < 1.5) o.position = float4(p.xy, 0.5, 1.0);
  else o.position = float4(dot(clipRows[0], p), dot(clipRows[1], p), dot(clipRows[2], p), dot(clipRows[3], p));
  o.uv = i.uv;
  o.alpha = i.colour.a;
  o.world = i.position;
  o.normal = i.normal.xyz * 2.0 - 1.0;
  return o;
}

float4 PSMain(VSOutput i) : SV_Target {
  if (kind < 0.5) return strength;
  const float2 at = i.position.xy * pixel;
  const float depth = courseDepth.SampleLevel(courseDepthSampler, at, 0);
  if (depth <= 0.0) discard;
  const float2 off = float2(at.x * 2.0 - 1.0, 1.0 - at.y * 2.0);
  const float3 place = eye + (forward + right * off.x + up * off.y) * (nearPlane / depth);
  if (kind < 1.5) {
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
  if (abs(dot(place - i.world, normalize(i.normal))) > tolerance) discard;
  const float4 c = picture.Sample(pictureSampler, i.uv);
  // The picture is multiplied by twice this.
  return float4(0.5 * lerp(1.0.xxx, c.rgb * strength, saturate(c.a * i.alpha)), 0.0);
}
