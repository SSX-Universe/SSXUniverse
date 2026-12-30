#include "ssx/core/packed_image.h"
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
  for (const FigureShape& shape : figure.shapes) {
    for (const FigureShape::Shift& shift : shape.shifts) {
      if (shift.vertex >= figure.vertices.size() || !finite(shift.by)) return fail("a figure's shape moves no such vertex");
    }
  }
  for (const u32 index : figure.indices) {
    if (index >= figure.vertices.size()) return fail("a figure's index is out of range");
  }
  for (const FigurePart& part : figure.parts) {
    if (part.firstIndex > figure.indices.size() || part.indexCount > figure.indices.size() - part.firstIndex) return fail("a figure's part is out of range");
    if (part.texture >= static_cast<i32>(figure.textures.size()) || part.shine >= static_cast<i32>(figure.textures.size())) return fail("a figure's part has no such texture");
    if (!std::isfinite(part.shineBy)) return fail("a figure's part shines by no amount");
  }
  for (const Image& image : figure.textures) {
    if (image.width == 0 || image.height == 0 || image.rgba.size() != size_t{image.width} * image.height * 4) return fail("a figure's texture is damaged");
  }
  return true;
}

void Repaint(Figure& figure, u8 white, u8 wanted) {
  if (white == wanted || white == 0) return;
  std::array<u8, 256> to{};
  for (u32 i = 0; i < to.size(); ++i) to[i] = static_cast<u8>(std::min((i * wanted + white / 2u) / white, 255u));
  for (Image& image : figure.textures) {
    for (size_t i = 0; i < image.rgba.size(); ++i) {
      if (i % 4 != 3) image.rgba[i] = to[image.rgba[i]];
    }
    ChangeDetail(image, [&](std::span<u8> rgba) {
      for (size_t i = 0; i < rgba.size(); ++i) {
        if (i % 4 != 3) rgba[i] = to[rgba[i]];
      }
    });
  }
}

Anatomy::Stance StanceOf(const Character& c) {
  if (c.anatomy.stance) return *c.anatomy.stance;
  const auto at = [&](BodyPart part) {
    Vec3 out;
    for (size_t i = 0; i < c.anatomy.bones.size(); ++i) {
      const Placement& into = c.figure.intoBones[i];
      if (c.anatomy.bones[i].part == part) out = Vec3{Dot(into.offset, into.x), Dot(into.offset, into.y), Dot(into.offset, into.z)} * -1.0f;
    }
    return out;
  };
  const Vec3 left = at(BodyPart::LeftFoot), right = at(BodyPart::RightFoot);
  Anatomy::Stance stance{.sole = std::min(left.z, right.z)};
  // The lowest of what their feet pull along.
  for (const FigureVertex& v : c.figure.vertices) {
    const BodyPart part = c.anatomy.bones[v.bones[0]].part;
    if ((part == BodyPart::LeftFoot || part == BodyPart::RightFoot) && v.shares[0] > 0.5f) stance.sole = std::min(stance.sole, v.position.z);
  }
  std::optional<float> top;
  for (const FigurePart& p : c.figure.parts) {
    for (u32 i = 0; p.underfoot && !p.binding && i < p.indexCount; ++i) {
      const Vec3 v = c.figure.vertices[c.figure.indices[p.firstIndex + i]].position;
      if (std::abs(v.x - (left.x + right.x) * 0.5f) < 0.4f) top = std::max(top.value_or(v.z), v.z);  // m: short of where its ends bend up
    }
  }
  if (top) stance.deck = *top - at(BodyPart::Board).z;
  return stance;
}

bool ValidAnatomy(const Anatomy& anatomy, const Figure& figure, std::string* error) {
  const auto fail = [&](const char* what) {
    if (error) *error = what;
    return false;
  };
  if (anatomy.bones.size() != figure.intoBones.size()) return fail("a body has other bones than its figure");
  std::array<int, static_cast<size_t>(BodyPart::Count)> found{};
  for (size_t i = 0; i < anatomy.bones.size(); ++i) {
    const Anatomy::Bone& b = anatomy.bones[i];
    if (b.part >= BodyPart::Count || b.parent >= static_cast<i32>(i) || b.parent < -1) return fail("a body's bone hangs from nothing");
    ++found[static_cast<size_t>(b.part)];
  }
  if (!std::all_of(found.begin() + 1, found.end(), [](int n) { return n == 1; })) return fail("a body lacks a part, or has one twice");
  if (!(anatomy.size >= 0.1f && anatomy.size <= 10.0f)) return fail("a body has no size");
  return true;
}

void PoseFigure(const Figure& figure, std::span<const Placement> bones, std::span<const float> shapes, const LightAround& light, float rim, Vec3 eye, CourseVertex* out) {
  std::vector<Placement> skin(figure.intoBones.size());
  for (size_t i = 0; i < skin.size(); ++i) skin[i] = Combine(figure.intoBones[i], i < bones.size() ? bones[i] : Placement{});
  std::vector<Vec3> bent;
  for (size_t i = 0; i < std::min(shapes.size(), figure.shapes.size()); ++i) {
    if (!(shapes[i] > 0.01f)) continue;
    if (bent.empty()) bent.resize(figure.vertices.size());
    for (const FigureShape::Shift& shift : figure.shapes[i].shifts) bent[shift.vertex] = bent[shift.vertex] + shift.by * shapes[i];
  }
  const auto byte = [](float v) { return static_cast<u8>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
  for (const FigureVertex& v : figure.vertices) {
    const Vec3 own = bent.empty() ? v.position : v.position + bent[static_cast<size_t>(&v - figure.vertices.data())];
    Vec3 position, normal;
    for (size_t i = 0; i < 3 && v.shares[i] > 0.0f; ++i) {
      const Placement& bone = skin[v.bones[i]];
      position = position + bone.Point(own) * v.shares[i];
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
