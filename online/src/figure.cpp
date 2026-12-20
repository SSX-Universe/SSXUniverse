#include "ssx/online/figure.h"

#include <algorithm>
#include <cmath>

namespace ssx::online {

bool ValidFigure(const Figure& figure, std::string* error) {
  const auto fail = [&](const char* what) {
    if (error) *error = what;
    return false;
  };
  const auto finite = [](Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); };
  if (figure.intoBones.empty() || figure.intoBones.size() > 256) return fail("a figure without bones, or with too many");
  for (const Placement& bone : figure.intoBones) {
    if (!finite(bone.x) || !finite(bone.y) || !finite(bone.z) || !finite(bone.offset)) return fail("a figure's bone is nowhere");
  }
  for (const FigureVertex& v : figure.vertices) {
    if (!finite(v.position) || !finite(v.normal)) return fail("a figure's vertex is nowhere");
    for (size_t i = 0; i < 3; ++i) {
      if (v.bones[i] >= figure.intoBones.size() || !std::isfinite(v.shares[i])) return fail("a figure's vertex has no such bone");
    }
  }
  for (const u32 index : figure.indices) {
    if (index >= figure.vertices.size()) return fail("a figure's index is out of range");
  }
  for (const FigurePart& part : figure.parts) {
    if (part.firstIndex > figure.indices.size() || part.indexCount > figure.indices.size() - part.firstIndex) return fail("a figure's part is out of range");
    if (part.texture >= static_cast<i32>(figure.textures.size())) return fail("a figure's part has no such texture");
  }
  for (const Image& image : figure.textures) {
    if (image.width == 0 || image.height == 0 || image.rgba.size() != size_t{image.width} * image.height * 4) return fail("a figure's texture is damaged");
  }
  return true;
}

void PoseFigure(const Figure& figure, std::span<const Placement> bones, const LightAround& light, float rim, Vec3 eye, CourseVertex* out) {
  std::vector<Placement> skin(figure.intoBones.size());
  for (size_t i = 0; i < skin.size(); ++i) skin[i] = Combine(figure.intoBones[i], i < bones.size() ? bones[i] : Placement{});
  const auto byte = [](float v) { return static_cast<u8>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
  for (const FigureVertex& v : figure.vertices) {
    Vec3 position, normal;
    for (size_t i = 0; i < 3 && v.shares[i] > 0.0f; ++i) {
      const Placement& bone = skin[v.bones[i]];
      position = position + bone.Point(v.position) * v.shares[i];
      normal = normal + bone.Direction(v.normal) * v.shares[i];
    }
    normal = Normalised(normal);
    CourseVertex& to = *out++;
    to = {};
    to.position = position;
    to.uv = v.uv;
    const Vec3 bright = light.At(normal);
    to.colour[0] = byte(bright.x);
    to.colour[1] = byte(bright.y);
    to.colour[2] = byte(bright.z);
    SetNormal(to, normal);
    // Brightest where the surface turns away from the eye.
    const float facing = Dot(normal, Normalised(position - eye));
    to.normal[3] = byte((0.495f - 1.486f * facing * facing) * rim);
  }
}

}  // namespace ssx::online
