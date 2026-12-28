#include "menu_scene.h"

#include "course_files.h"
#include "object/keyframeanim.h"
#include "port/graphics_model.h"
#include "ssx/online/bytes.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <set>

namespace ssx::online::ssx1 {
namespace {

using game::t4Matrix;
using game::t4Vector;

// What a mesh is made of, at its place (renderInstance; the port's graphics_model.cpp).
bool AddMesh(const game::tMdrModelFile& model, size_t number, const t4Matrix& transform, i32 picture, MenuThing& to) {
  const game::tMdrMesh& mesh = *model.Meshes[number];
  game::port::gfx::Context shape;
  const char* chain = game::ps2_ptr_cast<const char*>(mesh.Chain);
  if (!game::port::gfx::decode(chain, static_cast<size_t>(game::ps2_ptr_cast<const char*>(mesh.ChainEnd) - chain), shape)) return false;
  const size_t first = to.triangles.size();
  t4Matrix place = transform;
  if (const game::tAnimRecord* own = mesh.getAnim(); own && model.AnimLength != 0.0f) {
    t4Matrix rest;
    std::memcpy(&rest, own, sizeof(rest));
    place = transform * rest;
  }
  const float scale[4] = {model.Scale.Vector.X, model.Scale.Vector.Y, model.Scale.Vector.Z, 1.0f};
  for (size_t k = 0; k < 4; ++k) place.Rows[k] = place.Rows[k] * scale[k];
  for (const game::port::gfx::Batch& batch : shape.batches) {
    size_t at = 0;
    for (const int length : batch.strips) {
      for (int k = 0; k + 2 < length; ++k) {
        MenuTriangle& t = to.triangles.emplace_back();
        t.picture = picture;
        for (size_t c = 0; c < 3; ++c) {
          const game::port::gfx::ModelVertex& v = batch.vertices[at + static_cast<size_t>(k) + c];
          constexpr float kPart = 1.0f / 32767.0f, kTexture = 1.0f / 4096.0f;
          const t4Vector p = place * t4Vector(v.pos[0] * kPart, v.pos[1] * kPart, v.pos[2] * kPart, 1.0f);
          t.corners[c] = Vec3{p.Vector.X, p.Vector.Y, p.Vector.Z} - to.at;
          t.uv[c] = Vec2(v.st[0] * kTexture, v.st[1] * kTexture);
          if (!std::isfinite(t.corners[c].x) || !std::isfinite(t.corners[c].y) || !std::isfinite(t.corners[c].z)) return false;
        }
      }
      at += static_cast<size_t>(length);
    }
  }
  // Some lie further on in a picture that goes on and on: back into the first one, as here a picture ends at its edges.
  Vec2 low(1e9f, 1e9f), high(-1e9f, -1e9f);
  for (size_t i = first; i < to.triangles.size(); ++i) {
    for (const Vec2& uv : to.triangles[i].uv) low = Vec2(std::min(low.x, uv.x), std::min(low.y, uv.y)), high = Vec2(std::max(high.x, uv.x), std::max(high.y, uv.y));
  }
  const Vec2 back(std::floor((low.x + high.x) * 0.5f), std::floor((low.y + high.y) * 0.5f));
  for (size_t i = first; i < to.triangles.size(); ++i) {
    for (Vec2& uv : to.triangles[i].uv) uv = uv - back;
  }
  return true;
}

}  // namespace

std::optional<MenuScene> LoadMenuScene(const std::string& filesDir, std::span<const int> things, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return std::nullopt;
  };
  std::vector<u8> files[5];
  constexpr const char* kKinds[] = {"WDX", "WDF", "WDR", "WFX", "SSH"};
  for (size_t i = 0; i < 5; ++i) {
    if (!platform::ReadFile(platform::JoinPath(filesDir, std::format("DATA/FEART/TRACK/BXFE3D.{}", kKinds[i])), files[i])) return fail(std::format("DATA/FEART/TRACK/BXFE3D.{} can't be read", kKinds[i]));
  }
  CourseFiles course;
  if (std::string why; !course.Resolve(files[0], files[1], files[2], files[3], &why)) return fail(std::format("the menus' course is damaged: {}", why));
  std::set<size_t> wanted;  // the pictures are those of every menu
  for (const int id : things) {
    const int number = course.ThingAt({static_cast<unsigned short>(id >> 8), static_cast<unsigned short>(id & 0xFF)});
    if (number < 0) continue;
    const game::tMdrModelFile& model = course.ModelOf(*course.things[static_cast<size_t>(number)]);
    for (size_t i = 0; i < static_cast<size_t>(model.NumMeshes); ++i) {
      if (const int texture = course.data.Materials[model.Meshes[i]->Material].Texture; texture >= 0) wanted.insert(static_cast<size_t>(texture));
    }
  }
  std::vector<games::common::ShapeImage> shapes;
  if (!games::common::ReadShapeFile(files[4], shapes, nullptr, &wanted)) return fail("the menus' pictures are damaged");

  MenuScene scene;
  std::map<int, i32> pictures;
  const auto picture = [&](int number) {
    const auto [found, added] = pictures.try_emplace(number, -1);
    if (added && number >= 0 && static_cast<size_t>(number) < shapes.size() && !shapes[static_cast<size_t>(number)].image.Empty()) {
      found->second = static_cast<i32>(scene.pictures.size());
      scene.pictures.push_back(shapes[static_cast<size_t>(number)].image);
      if (shapes[static_cast<size_t>(number)].storedAlpha) online::WidenAlpha(scene.pictures.back());
    }
    return found->second;
  };
  for (const int id : things) {
    const int number = course.ThingAt({static_cast<unsigned short>(id >> 8), static_cast<unsigned short>(id & 0xFF)});
    if (number < 0) return fail(std::format("the menus have no thing {:#x}", id));
    const game::tInstanceRecord& thing = *course.things[static_cast<size_t>(number)];
    const game::tMdrModelFile& model = course.ModelOf(thing);
    const t4Vector& at = thing.m_fmTransform.Rows[3];
    MenuThing& to = scene.things[id];
    to.at = {at.Vector.X, at.Vector.Y, at.Vector.Z};
    for (size_t i = 0; i < static_cast<size_t>(model.NumMeshes); ++i) {
      if (!AddMesh(model, i, thing.m_fmTransform, picture(course.data.Materials[model.Meshes[i]->Material].Texture), to)) return fail(std::format("the menus' thing {:#x} is damaged", id));
    }
  }
  return scene;
}

}  // namespace ssx::online::ssx1
