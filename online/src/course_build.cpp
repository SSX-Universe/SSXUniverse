#include "ssx/online/course_build.h"

#include <algorithm>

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
  for (CourseSun& sun : course.sun.values) sun.texture = moved(sun.texture, textures);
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

}  // namespace ssx::online
