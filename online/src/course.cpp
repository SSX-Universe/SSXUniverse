#include "ssx/online/course.h"

#include "ssx/online/content.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::online {

const CourseFog* CourseFogMap::At(Vec3 position) const {
  if (fogs.empty()) return nullptr;
  if (width == 0 || height == 0) return &fogs[0];
  const auto cell = [&](float at, float origin, u32 count) {
    const float c = std::floor((at - origin) / cellSize);
    return static_cast<size_t>(std::clamp(c, 0.0f, static_cast<float>(count - 1)));
  };
  return &fogs[cells[cell(position.y, originY, height) * width + cell(position.x, originX, width)]];
}

bool ValidCourse(const Course& course, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const auto inList = [](i32 index, size_t count) { return index < 0 || static_cast<size_t>(index) < count; };
  for (const CourseMaterial& m : course.materials) {
    if (!inList(m.texture, course.textures.size())) return fail("a material's texture is missing");
    if (!inList(m.lightMap, course.lightMaps.size())) return fail("a material's light map is missing");
  }
  const auto validImages = [](const std::vector<Image>& images) {
    return std::all_of(images.begin(), images.end(), [](const Image& i) {
      return !i.Empty() && i.rgba.size() == static_cast<size_t>(i.width) * i.height * 4;
    });
  };
  if (!validImages(course.textures) || !validImages(course.lightMaps)) return fail("a texture has no picture");
  for (const CourseMesh* mesh : {&course.world, &course.sky}) {
    for (const CoursePart& part : mesh->parts) {
      if (part.material >= course.materials.size()) return fail("a part's material is missing");
      if (part.indexCount % 3 != 0 || part.firstIndex > mesh->indices.size() ||
          part.indexCount > mesh->indices.size() - part.firstIndex) {
        return fail("a part runs past its mesh");
      }
    }
    for (const u32 index : mesh->indices) {
      if (index >= mesh->vertices.size()) return fail("a triangle's corner is missing");
    }
  }
  const CourseFogMap& fog = course.fog;
  if (fog.fogs.empty()) return true;
  if (!(fog.cellSize > 0.0f) || fog.cells.size() != static_cast<size_t>(fog.width) * fog.height) return fail("the fog map is damaged");
  for (const u8 cell : fog.cells) {
    if (cell >= fog.fogs.size()) return fail("the fog map names a fog that is missing");
  }
  for (const CourseFog& f : fog.fogs) {
    if (!(f.nearDistance > 0.0f) || !(f.farDistance > f.nearDistance)) return fail("a fog has no depth");
  }
  return true;
}

float FirstHit(const CourseMesh& mesh, Vec3 from, Vec3 to) {
  // Moeller and Trumbore's test, from both sides.
  const Vec3 line = to - from;
  float first = 1.0f;
  for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
    const Vec3 a = mesh.vertices[mesh.indices[i]].position;
    const Vec3 ab = mesh.vertices[mesh.indices[i + 1]].position - a, ac = mesh.vertices[mesh.indices[i + 2]].position - a;
    const Vec3 p = Cross(line, ac);
    const float det = Dot(ab, p);
    if (std::abs(det) < 1e-8f) continue;
    const Vec3 s = from - a, q = Cross(s, ab);
    const float u = Dot(s, p) / det, v = Dot(line, q) / det, t = Dot(ac, q) / det;
    if (u >= 0.0f && v >= 0.0f && u + v <= 1.0f && t >= 0.0f && t < first) first = t;
  }
  return first;
}

std::string_view ContentGame(std::string_view id) {
  const size_t slash = id.find('/');
  return slash == std::string_view::npos ? std::string_view{} : id.substr(0, slash);
}

}  // namespace ssx::online
