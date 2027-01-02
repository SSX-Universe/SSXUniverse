// The normal map of a mod, for game_maps and game_relief.
[[vk::combinedImageSampler]] [[vk::binding(3, 2)]] Texture2D<float4> bumpMap : register(t3, space2);
[[vk::combinedImageSampler]] [[vk::binding(3, 2)]] SamplerState sampler3 : register(s3, space2);

// How the normal map turns a normal: the surface's own directions along u and v come from how the picture changes from pixel
// to pixel, as the games' models have none. `seen` is the place, from the eye.
float3 Bumped(float3 n, float3 seen, float2 uv) {
  const float3 p1 = ddx(seen), p2 = ddy(seen);
  const float2 t1 = ddx(uv), t2 = ddy(uv);
  const float3 a = cross(p2, n), b = cross(n, p1);
  const float facing = dot(a, p1) < 0.0 ? -1.0 : 1.0;
  const float3 u = (a * t1.x + b * t2.x) * facing, v = (a * t1.y + b * t2.y) * facing;
  const float longest = max(dot(u, u), dot(v, v));
  const float3 m = bumpMap.Sample(sampler3, uv).rgb * (255.0 / 127.5) - 128.0 / 127.5;
  if (!(longest > 1e-30)) return n;
  const float scale = 1.0 / sqrt(longest);
  const float3 turned = u * (m.x * scale) + v * (m.y * scale) + n * m.z;
  const float length2 = dot(turned, turned);
  return length2 > 1e-8 ? turned / sqrt(length2) : n;
}
