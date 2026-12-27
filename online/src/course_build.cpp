#include "ssx/online/course_build.h"

#include <algorithm>
#include <cmath>

namespace ssx::online {

u32 MaterialIndex(Course& course, const CourseMaterial& material) {
  const auto found = std::find(course.materials.begin(), course.materials.end(), material);
  if (found != course.materials.end()) return static_cast<u32>(found - course.materials.begin());
  course.materials.push_back(material);
  return static_cast<u32>(course.materials.size() - 1);
}

Vec3 PartCentre(const CourseMesh& mesh, size_t firstVertex) {
  if (mesh.vertices.size() <= firstVertex) return {};
  Vec3 low = mesh.vertices[firstVertex].position, high = low;
  for (size_t i = firstVertex; i < mesh.vertices.size(); ++i) {
    const Vec3 p = mesh.vertices[i].position;
    low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
  }
  return (low + high) * 0.5f;
}

void WidenAlpha(Image& image) {
  for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>(std::min(255, image.rgba[i] * 2));
}

std::array<std::array<u8, 3>, 16> GroundColours(const Image* texture, const Image* lightMap, Vec2 lightStart, Vec2 lightSize) {
  Vec3 usual{1, 1, 1};  // the texture's: the middle of spots spread over it
  if (texture && !texture->Empty()) {
    constexpr u32 kSpots = 8;
    usual = {};
    for (u32 y = 0; y < kSpots; ++y) {
      for (u32 x = 0; x < kSpots; ++x) {
        const u8* p = &texture->rgba[(size_t{(2 * y + 1) * texture->height / (2 * kSpots)} * texture->width + (2 * x + 1) * texture->width / (2 * kSpots)) * 4];
        usual = usual + Vec3{static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
      }
    }
    usual = usual * (1.0f / (255.0f * kSpots * kSpots));
  }
  std::array<std::array<u8, 3>, 16> out;
  for (size_t i = 0; i < out.size(); ++i) {
    Vec3 taken;
    float scale = 1.0f;
    if (lightMap && !lightMap->Empty()) {
      const auto pixel = [](float v, u32 size) { return std::min(static_cast<u32>(std::clamp(v, 0.0f, 1.0f) * static_cast<float>(size)), size - 1); };
      const float u = lightStart.x + lightSize.x * (static_cast<float>(i % 4) + 0.5f) / 4.0f, v = lightStart.y + lightSize.y * (static_cast<float>(i / 4) + 0.5f) / 4.0f;
      const u8* p = &lightMap->rgba[(size_t{pixel(v, lightMap->height)} * lightMap->width + pixel(u, lightMap->width)) * 4];
      taken = Vec3{static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])} * (1.0f / 255.0f);
      scale = static_cast<float>(p[3]) / static_cast<float>(kLightOne);
    }
    const auto lit = [&](float own, float less) { return static_cast<u8>(std::clamp((own - less) * scale * 255.0f, 0.0f, 255.0f)); };
    out[i] = {lit(usual.x, taken.x), lit(usual.y, taken.y), lit(usual.z, taken.z)};
  }
  return out;
}

void HangIn(Course& course, const Course& sky) {
  const auto moved = [](i32 index, size_t by) { return index < 0 ? index : index + static_cast<i32>(by); };
  const size_t textures = course.textures.size(), lightMaps = course.lightMaps.size(), flipbooks = course.flipbooks.size(), materials = course.materials.size();
  course.textures.insert(course.textures.end(), sky.textures.begin(), sky.textures.end());
  course.lightMaps.insert(course.lightMaps.end(), sky.lightMaps.begin(), sky.lightMaps.end());
  for (CourseFlipbook book : sky.flipbooks) {
    for (i32& texture : book.textures) texture = moved(texture, textures);
    course.flipbooks.push_back(std::move(book));
  }
  for (CourseMaterial m : sky.materials) {
    m.texture = moved(m.texture, textures), m.reflection = moved(m.reflection, textures);
    m.lightMap = moved(m.lightMap, lightMaps), m.flipbook = moved(m.flipbook, flipbooks);
    course.materials.push_back(m);
  }
  course.sky = sky.sky;
  for (CoursePart& part : course.sky.parts) {
    part.material += static_cast<u32>(materials);
    part.motion = part.thing = -1;  // they are the other course's; a sky just goes with the eye
  }
  // The haze lies over the sky as well, so that goes with it.
  if (!sky.fog.values.empty()) {
    course.fog = {};
    course.fog.values.push_back(sky.fog.values[0]);
  }
  // So does the sun; without one of its own there is none, as over a city at night.
  course.sun = sky.sun;
  for (CourseSun& sun : course.sun.values) sun.texture = moved(sun.texture, textures), sun.rayTexture = moved(sun.rayTexture, textures);
  course.sunRays = sky.sunRays;
  course.id += "+" + sky.id;
}

void AddPatchMesh(CourseMesh& mesh, const std::array<Vec3, 16>& curve, const std::array<Vec2, 4>& uv, Vec2 lightStart, Vec2 lightSize, u32 material) {
  constexpr u32 kSteps = 12;  // finer than any of the consoles' closest levels
  const u32 first = static_cast<u32>(mesh.vertices.size());
  const u32 firstIndex = static_cast<u32>(mesh.indices.size());
  for (u32 i = 0; i <= kSteps; ++i) {
    const float u = static_cast<float>(i) / kSteps;
    std::array<Vec3, 4> partial, slope;
    for (size_t k = 0; k < 4; ++k) {
      slope[k] = curve[4 * k] * (3.0f * u * u) + curve[4 * k + 1] * (2.0f * u) + curve[4 * k + 2];
      partial[k] = curve[4 * k] * (u * u * u) + curve[4 * k + 1] * (u * u) + curve[4 * k + 2] * u + curve[4 * k + 3];
    }
    const Vec2 left = uv[0] + (uv[2] - uv[0]) * u, right = uv[1] + (uv[3] - uv[1]) * u;
    for (u32 j = 0; j <= kSteps; ++j) {
      const float v = static_cast<float>(j) / kSteps;
      CourseVertex vertex;
      vertex.position = partial[0] * (v * v * v) + partial[1] * (v * v) + partial[2] * v + partial[3];
      const Vec3 alongU = slope[0] * (v * v * v) + slope[1] * (v * v) + slope[2] * v + slope[3];
      const Vec3 alongV = partial[0] * (3.0f * v * v) + partial[1] * (2.0f * v) + partial[2];
      SetNormal(vertex, Cross(alongV, alongU));
      vertex.uv = left + (right - left) * v;
      vertex.lightUv = Vec2(lightStart.x + lightSize.x * u, lightStart.y + lightSize.y * v);
      mesh.vertices.push_back(vertex);
    }
  }
  constexpr u32 kRow = kSteps + 1;
  for (u32 i = 0; i < kSteps; ++i) {
    for (u32 j = 0; j < kSteps; ++j) {
      const u32 a = first + i * kRow + j;
      for (const u32 corner : {a, a + 1, a + kRow, a + kRow, a + 1, a + kRow + 1}) mesh.indices.push_back(corner);
    }
  }
  mesh.parts.push_back({material, firstIndex, static_cast<u32>(mesh.indices.size()) - firstIndex, PartCentre(mesh, first)});
}

Image OnScreen(const Image& picture, float aspect) {
  constexpr u32 kHigh = 256;
  if (picture.Empty() || picture.rgba.size() < size_t{picture.width} * picture.height * 4 || !(aspect > 0.0f)) return {};
  Image out{.width = std::clamp(static_cast<u32>(static_cast<float>(kHigh) * std::min(aspect, 8.0f)), 1u, kHigh * 8), .height = kHigh};
  out.rgba.resize(size_t{out.width} * out.height * 4);
  const float across = static_cast<float>(picture.width) / static_cast<float>(out.width), down = static_cast<float>(picture.height) / static_cast<float>(out.height);
  const float all = std::max(across, down), filling = std::min(across, down);  // of its pixels for one of the screen's
  for (u32 y = 0; y < out.height; ++y) {
    for (u32 x = 0; x < out.width; ++x) {
      const float fromX = static_cast<float>(x) + 0.5f - static_cast<float>(out.width) * 0.5f, fromY = static_cast<float>(y) + 0.5f - static_cast<float>(out.height) * 0.5f;
      // Between its four nearest pixels, over black.
      const auto at = [&](float scale, int channel) {
        const float px = std::clamp(fromX * scale + static_cast<float>(picture.width) * 0.5f - 0.5f, 0.0f, static_cast<float>(picture.width - 1));
        const float py = std::clamp(fromY * scale + static_cast<float>(picture.height) * 0.5f - 0.5f, 0.0f, static_cast<float>(picture.height - 1));
        const u32 x0 = static_cast<u32>(px), y0 = static_cast<u32>(py), x1 = std::min(x0 + 1, picture.width - 1), y1 = std::min(y0 + 1, picture.height - 1);
        const auto texel = [&](u32 tx, u32 ty) {
          const u8* p = &picture.rgba[(size_t{ty} * picture.width + tx) * 4];
          return static_cast<float>(p[channel]) * static_cast<float>(p[3]) / 255.0f;
        };
        return std::lerp(std::lerp(texel(x0, y0), texel(x1, y0), px - static_cast<float>(x0)), std::lerp(texel(x0, y1), texel(x1, y1), px - static_cast<float>(x0)), py - static_cast<float>(y0));
      };
      const bool inside = std::abs(fromX * all) <= static_cast<float>(picture.width) * 0.5f && std::abs(fromY * all) <= static_cast<float>(picture.height) * 0.5f;
      u8* to = &out.rgba[(size_t{y} * out.width + x) * 4];
      for (int channel = 0; channel < 3; ++channel) to[channel] = static_cast<u8>(at(inside ? all : filling, channel) * (inside ? 1.0f : 0.3f));
      to[3] = 255;
    }
  }
  return out;
}

}  // namespace ssx::online
