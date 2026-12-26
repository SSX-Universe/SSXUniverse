// The vertex shader of a game's meshes moved by bones (host/host_api.h, SsxGfxSkin): the position and normal through
// the vertex's bone, the shapes it is bent towards, the light at its normal and the coordinates of a reflection. The
// fragment shader it is used with is game_draw's; the one here only fills the build's vertex and fragment pair.
//
// SDL_GPU binding layout (docs/adr/0002-sdl-gpu-backend.md):
//   vertex storage buffers   SPIR-V set 0 / DXIL space0: slot 0 the frame's rows, slot 1 the meshes' morphs
//   vertex uniforms          SPIR-V set 1 / DXIL b0, space1

static const uint kNone = 0xFFFFFFFFu;

cbuffer SkinUniforms : register(b0, space1) {
  uint bones;       // rows, as in SsxGfxSkin
  uint boneCount;
  uint light;
  uint sphere;
  uint weights;
  uint morphs;      // the mesh's first row of the morphs
  uint morphCount;  // 0: none are used
  uint lamps;       // rows, as in SsxGfxSkin
  uint lampCount;
  uint vertexColours;  // 1: uv1 is the vertex's own colour, packed as in SsxGfxMeshVertex
  float2 uvOffset;
  float4 colour;
};

[[vk::binding(0, 0)]] ByteAddressBuffer rows : register(t0, space0);
[[vk::binding(1, 0)]] ByteAddressBuffer morphRows : register(t1, space0);

struct VSInput {
  float4 pos : TEXCOORD0;     // w: the bone
  float4 normal : TEXCOORD1;  // w: the vertex's place in the mesh
  float2 uv : TEXCOORD2;
  float2 uv1 : TEXCOORD3;
};

struct VSOutput {
  float4 position : SV_Position;
  float2 uv : TEXCOORD0;
  float4 colour : TEXCOORD1;
  float2 uv1 : TEXCOORD2;
};

float4 Row(uint i) { return asfloat(rows.Load4(i * 16)); }

VSOutput VSMain(VSInput i) {
  float3 p = i.pos.xyz;
  const uint first = morphs + uint(i.normal.w) * morphCount;
  for (uint m = 0; m < morphCount; ++m) {
    const float weight = Row(weights + m / 4)[m % 4];
    if (weight != 0.0) p += asfloat(morphRows.Load3((first + m) * 16)) * weight;
  }
  const uint wanted = uint(i.pos.w);
  const uint b = bones + (wanted < boneCount ? wanted : 0) * 7;

  VSOutput o;
  // The passes over a mesh test for equal depth, so they have to get the very same position.
  precise float4 position = p.x * Row(b) + p.y * Row(b + 1) + p.z * Row(b + 2) + Row(b + 3);
  o.position = position;
  const float3 n = i.normal.x * Row(b + 4).xyz + i.normal.y * Row(b + 5).xyz + i.normal.z * Row(b + 6).xyz;

  o.colour = colour;
  const float length2 = dot(n, n);
  const float3 d = length2 > 1e-12 ? n / sqrt(length2) : float3(0.0, 0.0, 1.0);
  if (lampCount > 0) {
    float3 lit = Row(lamps).rgb;
    for (uint l = 0; l < lampCount; ++l) lit += max(dot(d, Row(lamps + 1 + l * 2).xyz), 0.0) * Row(lamps + 2 + l * 2).rgb;
    o.colour.rgb *= saturate(lit);
  } else if (light != kNone) {
    const float4 lit = Row(light) + d.x * (d.x * Row(light + 1) + d.y * Row(light + 4) + d.z * Row(light + 5) + Row(light + 7)) +
                       d.y * (d.y * Row(light + 2) + d.z * Row(light + 6) + Row(light + 8)) +
                       d.z * (d.z * Row(light + 3) + Row(light + 9));
    o.colour *= saturate(lit);
  }
  if (vertexColours != 0) {
    const uint packed = uint(i.uv1.x);
    o.colour *= float4(float3(packed & 255u, (packed >> 8) & 255u, (packed >> 16) & 255u) / 255.0, i.uv1.y);
  }
  o.uv = i.uv + uvOffset;
  if (sphere != kNone) {
    const float4 h = float4(n, 1.0);
    o.uv = float2(dot(h, Row(sphere)), dot(h, Row(sphere + 1)));
  }
  o.uv1 = i.uv1;
  return o;
}

float4 PSMain(VSOutput i) : SV_Target { return i.colour; }
