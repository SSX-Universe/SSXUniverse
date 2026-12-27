// Riders and anybody else who is moved by bones (online/src/figure_meshes.cpp): what PoseFigure (figure.h) does on the
// CPU, for each vertex. The course's own fragment shader (course.hlsl) goes with it. The one here fills in somebody's
// shape as seen from above, for their shadow.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   vertex storage buffers  SPIR-V set 0 / DXIL space0: slot 0 the frame's rows, slot 1 the model's shifts
//   vertex uniforms         SPIR-V set 1 / DXIL space1: b0 for the frame, b1 for the figure
//   fragment uniforms       SPIR-V set 3 / DXIL space3: b0

cbuffer VertexUniforms : register(b0, space1) {
  float4 clipRows[4];  // from there to clip space, a row each
  float4 from;         // the eye's place, taken off first
};

cbuffer FigureUniforms : register(b1, space1) {
  uint bones;     // the first row of three for each bone, from the model's space to the world
  uint boneCount;
  uint light;     // LightAround: ten rows of terms, then where each of three beams is from and its colour
  uint weights;   // how much of each shape, four in a row
  float3 eye;
  float rim;      // how much the edges glow
  float4 square;  // with `above`: the square of the ground that is drawn (its middle, 1 / half its side)
  float nearer;   // added to its depth
  float above;    // 1: seen from above, for the shadow
  float2 unused;
};

cbuffer ShapeUniforms : register(b0, space3) {
  float strength;
  float3 unusedShape;
};

[[vk::binding(0, 0)]] ByteAddressBuffer rows : register(t0, space0);
[[vk::binding(1, 0)]] ByteAddressBuffer shifts : register(t1, space0);

struct VSInput {
  float3 position : TEXCOORD0;
  float3 normal : TEXCOORD1;
  float4 uv : TEXCOORD2;      // then its first row of the shifts, and how many it has
  float3 shares : TEXCOORD3;  // of each bone
  float4 bones : TEXCOORD4;
};

// As course.hlsl has it.
struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 lightUv : TEXCOORD1;
  float4 colour : TEXCOORD2;
  float distance : TEXCOORD3;
  float3 world : TEXCOORD4;
  float3 normal : TEXCOORD5;
  float glow : TEXCOORD6;
};

float4 Row(uint i) { return asfloat(rows.Load4(i * 16)); }

float3 LightAt(float3 n) {
  float3 lit = Row(light).rgb + Row(light + 1).rgb * (n.x * n.x) + Row(light + 2).rgb * (n.y * n.y) + Row(light + 3).rgb * (n.z * n.z) +
               Row(light + 4).rgb * (n.x * n.y) + Row(light + 5).rgb * (n.x * n.z) + Row(light + 6).rgb * (n.y * n.z) +
               Row(light + 7).rgb * n.x + Row(light + 8).rgb * n.y + Row(light + 9).rgb * n.z;
  for (uint b = 0; b < 3; ++b) lit += Row(light + 11 + b * 2).rgb * max(dot(n, Row(light + 10 + b * 2).xyz), 0.0);
  return lit;
}

VSOutput VSMain(VSInput i) {
  float3 own = i.position;
  const uint first = uint(i.uv.z), count = uint(i.uv.w);
  for (uint s = 0; s < count; ++s) {
    const uint4 shift = shifts.Load4((first + s) * 16);  // how far, and of which shape
    own += asfloat(shift.xyz) * Row(weights + shift.w / 4)[shift.w % 4];
  }
  const uint3 wanted = uint3(i.bones.xyz * 255.0 + 0.5);
  float4 to[3] = {float4(0, 0, 0, 0), float4(0, 0, 0, 0), float4(0, 0, 0, 0)};
  for (uint b = 0; b < 3; ++b) {
    const uint bone = bones + min(wanted[b], boneCount - 1) * 3;
    for (uint r = 0; r < 3; ++r) to[r] += Row(bone + r) * i.shares[b];
  }
  // What is drawn twice, such as see-through hair, has to be in the very same place.
  precise const float4 p = float4(dot(to[0], float4(own, 1.0)), dot(to[1], float4(own, 1.0)), dot(to[2], float4(own, 1.0)), 1.0);
  const float3 turned = float3(dot(to[0].xyz, i.normal), dot(to[1].xyz, i.normal), dot(to[2].xyz, i.normal));
  const float length2 = dot(turned, turned);
  const float3 n = length2 > 1e-12 ? turned / sqrt(length2) : float3(0.0, 0.0, 1.0);

  VSOutput o;
  precise const float4 q = float4(p.xyz - from.xyz, 1.0);
  precise float4 position = float4(dot(clipRows[0], q), dot(clipRows[1], q), dot(clipRows[2], q), dot(clipRows[3], q));
  position.z += nearer * position.w;
  if (above > 0.5) position = float4((p.xy - square.xy) * square.z, 0.5, 1.0);
  o.position = position;
  o.uv = i.uv.xy;
  o.lightUv = float2(0.0, 0.0);
  o.colour = float4(saturate(LightAt(n)), 128.0 / 255.0);
  o.distance = o.position.w;
  o.world = p.xyz;
  o.normal = n;
  // Brightest where the surface turns away from the eye.
  const float3 off = p.xyz - eye;
  const float facing = dot(n, off / max(length(off), 1e-6));
  o.glow = saturate((0.495 - 1.486 * facing * facing) * rim);
  return o;
}

float4 PSMain(VSOutput i) : SV_Target { return strength; }
