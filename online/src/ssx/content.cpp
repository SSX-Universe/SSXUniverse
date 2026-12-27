// SSX (2000)'s courses for SSX Online: what the game's own code makes of a course's files (course_files.h, game/) turned
// into an online::Course. What the pieces are drawn, lit and hit by is as in the decomp (render/ps2bezierman.cpp,
// render/graphicsman.cpp, render/ps2graphicsman.cpp, intersect/intersect.cpp, path/) and its port
// (games/ssx/port/game/graphics_patch.cpp, graphics_model.cpp, graphics_light.h). SSX Tricky grew out of this game, and its
// reader (../tricky/content.cpp) is this one's neighbour.
#include "ssx/online/ssx/content.h"

#include "course_files.h"
#include "course_life.h"
#include "effect_pictures.h"
#include "course_scripts.h"
#include "course_split.h"
#include "intersect/bxtree.h"
#include "intersect/patchrecord.h"
#include "intersect/worldconf.h"
#include "intersect/worldinttypes.h"
#include "object/instancerecord.h"
#include "object/keyframeanim.h"
#include "object/spline3d.h"
#include "port/graphics_light.h"
#include "port/graphics_model.h"
#include "render/lightrecord.h"
#include "render/mdrmodel.h"
#include "racesound/race_sounds.h"
#include "riders.h"
#include "ssx/core/log.h"
#include "ssx/games/ssx/events.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "util/surfprop.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <map>
#include <optional>
#include <random>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

using game::t3Vector;
using game::t4Matrix;
using game::t4Vector;
using online::Course;
using online::CourseBlend;
using online::CourseMaterial;
using online::CourseMesh;
using online::CourseVertex;
using online::GroundKind;
using online::Placement;
using online::Vec3;

constexpr std::string_view kCoursePrefix = "ssx/course/", kRiderPrefix = "ssx/rider/";

// --- Pictures ---

// The course's textures by the numbers its records use, each added once it is needed.
class Textures {
public:
  Textures(const std::vector<games::common::ShapeImage>& shapes, bool lightMaps, std::vector<Image>& images)
      : shapes_(shapes), lightMaps_(lightMaps), images_(images), index_(shapes.size(), kNew) {}

  i32 Find(int number) {
    if (number < 0 || static_cast<size_t>(number) >= shapes_.size()) return -1;
    i32& at = index_[static_cast<size_t>(number)];
    if (at != kNew) return at;
    const games::common::ShapeImage& shape = shapes_[static_cast<size_t>(number)];
    if (shape.image.Empty()) return at = -1;
    at = static_cast<i32>(images_.size());
    images_.push_back(shape.image);
    if (shape.storedAlpha && !lightMaps_) online::WidenAlpha(images_.back());  // a light map keeps the console's scale, the engine's too
    return at;
  }

private:
  static constexpr i32 kNew = -2;
  const std::vector<games::common::ShapeImage>& shapes_;
  bool lightMaps_;
  std::vector<Image>& images_;
  std::vector<i32> index_;
};

// --- The ground ---

// `number`: which of the course's patches it is.
void AddPatch(const game::tPatchRecord& patch, int number, const game::tWorldMaterial& look, Textures& textures, Textures& lightMaps, Course& course) {
  float record[0x15][4];  // what the patch program got (the port's draw_grid)
  static_assert(sizeof(record) <= sizeof(patch));
  std::memcpy(record, &patch, sizeof(record));
  std::array<Vec3, 16> curve;
  for (size_t i = 0; i < curve.size(); ++i) curve[i] = Vec3{record[5 + i][0], record[5 + i][1], record[5 + i][2]} * kMetres;
  if (!std::all_of(curve.begin(), curve.end(), Finite)) return;

  if (patch.m_eSurfaceType != game::eST_NoCollision) {
    online::GroundPatch ground{.c = curve, .kind = KindOf(patch.m_eSurfaceType), .resets = patch.m_eSurfaceType == game::eST_Reset, .landing = RidersTurnTo(patch.m_eSurfaceType), .known = number};
    course.ground.push_back(ground);
  }

  CourseMaterial material;
  material.texture = textures.Find(look.Texture);
  material.lightMap = lightMaps.Find(patch.Lightmap);
  std::array<Vec2, 4> uv;
  for (size_t i = 0; i < 4; ++i) uv[i] = Vec2(record[1 + i][0], record[1 + i][1]);
  Vec2 start(record[0][0], record[0][1]), size(record[0][2], record[0][3] > 0.0f ? record[0][3] : record[0][2]);
  if (material.lightMap >= 0) {  // half a texel inside its part, so that its neighbours' light stays out
    const Image& map = course.lightMaps[static_cast<size_t>(material.lightMap)];
    const float insetU = 0.5f / static_cast<float>(map.width), insetV = 0.5f / static_cast<float>(map.height);
    if (size.x > 2.0f * insetU) start.x += insetU, size.x -= 2.0f * insetU;
    if (size.y > 2.0f * insetV) start.y += insetV, size.y -= 2.0f * insetV;
  }
  if (patch.m_eSurfaceType != game::eST_NoCollision) {
    course.ground.back().colour = online::GroundColours(material.texture >= 0 ? &course.textures[static_cast<size_t>(material.texture)] : nullptr,
                                                        material.lightMap >= 0 ? &course.lightMaps[static_cast<size_t>(material.lightMap)] : nullptr, start, size);
  }
  online::AddPatchMesh(course.world, curve, uv, start, size, online::MaterialIndex(course, material));
}

// --- Where things are ---

// Where a mesh of a thing belongs: in the space of something that moves, or in the course's. In the game's units.
struct Spot {
  i32 motion = -1;  // in Course::motions
  t4Matrix place;
  i32 thing = -1;  // in Course::things: `place` is only the mesh's size then
  u32 piece = 0;
  Placement stands;  // and where that piece is until something happens
};

// The meshes of something that riders set going, as the pieces of one of Course::things.
std::vector<Spot> ThingSpots(std::vector<Spot> spots, bool shown, Course& course) {
  online::CourseThing thing{.shown = shown};
  for (size_t i = 0; i < spots.size(); ++i) {
    const Split at(spots[i].place);
    Spot& spot = spots[i];
    spot.stands = at.good ? at.place : Placement{};
    spot.thing = static_cast<i32>(course.things.size()), spot.piece = static_cast<u32>(i);
    const auto row = [](Vec3 v) { return t4Vector(v.x, v.y, v.z, 0.0f); };
    if (at.good) spot.place.Rows[0] = row(at.rest[0]), spot.place.Rows[1] = row(at.rest[1]), spot.place.Rows[2] = row(at.rest[2]), spot.place.Rows[3] = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    thing.pieces.push_back(spot.stands);
  }
  course.things.push_back(std::move(thing));
  return spots;
}

// Where each mesh of a model is while nothing moves it (renderCourse): one that can move has a place of its own on the thing.
std::vector<Spot> StillSpots(const game::tMdrModelFile& model, const t4Matrix& transform) {
  std::vector<Spot> spots(static_cast<size_t>(model.NumMeshes));
  for (size_t i = 0; i < spots.size(); ++i) {
    spots[i].place = transform;
    const game::tAnimRecord* own = model.Meshes[i]->getAnim();
    if (!own || model.AnimLength == 0.0f) continue;
    t4Matrix rest;
    std::memcpy(&rest, own, sizeof(rest));
    spots[i].place = transform * rest;
  }
  return spots;
}

// --- Models ---

class Models {
public:
  // `files`: the course that the materials are of, or null for a model with materials of its own.
  Models(std::string of, const game::cCourseData* files, Textures& textures, Course& course) : of_(std::move(of)), files_(files), textures_(textures), course_(course) {}

  // `lights`: the matrices of the light at its place, or null for a model that shines by itself, as `bright` as that.
  // `flips`: its materials' pictures can change (cTexFlip).
  void Add(const game::tMdrModelFile& model, const game::tWorldMaterial* materials, const std::vector<Spot>& spots, const t4Matrix* lights, u8 bright, bool sky, CourseMesh& mesh, bool flips = false) {
    namespace gfx = game::port::gfx;
    // One thing on Mesablanca has nonsense for its light.
    const float* const lit = lights ? &lights[0].Rows[0].Vector.X : nullptr;
    if (lit && !std::all_of(lit, lit + 32, [](float v) { return std::isfinite(v); })) lights = nullptr, bright = 128;
    const gfx::LightRig rig = lights ? gfx::model_light_rig(lights[0], lights[1]) : gfx::LightRig{};
    const t4Vector scale(model.Scale.Vector.X, model.Scale.Vector.Y, model.Scale.Vector.Z, 1.0f);
    for (size_t i = 0; i < spots.size(); ++i) {
      const game::tMdrMesh& part = *model.Meshes[i];
      const gfx::Context& shape = Decode(part);
      if (shape.batches.empty()) continue;
      t4Matrix place = spots[i].place;
      for (size_t k = 0; k < 4; ++k) place.Rows[k] = place.Rows[k] * (&scale.Vector.X)[k];
      AddContext(shape, MaterialOf(materials[part.Material], sky, flips), place, spots[i], lights ? &rig : nullptr, bright, mesh);
    }
  }

  // What a fence or a flag is drawn as while it is bent.
  std::optional<online::CourseSheet> SheetOf(const game::tMdrModelFile& model, const game::tWorldMaterial* materials, const t4Matrix* lights, u32 number) {
    namespace gfx = game::port::gfx;
    const std::optional<FencePatch> patch = PatchOf(model);
    if (!patch) return std::nullopt;
    online::CourseSheet sheet{.material = MaterialOf(materials[model.Meshes[0]->Material], false, false), .number = number, .points = {}, .uv = patch->uv};
    const gfx::LightRig rig = gfx::model_light_rig(lights[0], lights[1]);
    constexpr float kPart = 1.0f / 32767.0f;
    const float n[3] = {patch->normal[0] * kPart, patch->normal[1] * kPart, patch->normal[2] * kPart};
    for (std::array<u8, 4>& colour : sheet.colours) {
      colour[3] = 128;
      gfx::light_colour(rig, n, colour.data());
    }
    return sheet;
  }

private:
  const game::port::gfx::Context& Decode(const game::tMdrMesh& part) {
    const auto [found, added] = decoded_.try_emplace(&part);
    const char* chain = game::ps2_ptr_cast<const char*>(part.Chain);
    const char* end = game::ps2_ptr_cast<const char*>(part.ChainEnd);
    if (added && !game::port::gfx::decode(chain, static_cast<size_t>(end - chain), found->second)) {
      log::Warn("SSX (2000): {}: a model's packet can't be read", of_);
      found->second.batches.clear();
    }
    return found->second;
  }

  u32 MaterialOf(const game::tWorldMaterial& record, bool sky, bool flips) {
    // Sorted by its distance (0x20), or just after everything else (0x10); both are blended by their alpha.
    constexpr int kBlended = 1, kFirst = 0x10, kSorted = 0x20;
    CourseMaterial material;
    material.texture = textures_.Find(record.Texture);
    if (flips && record.TexFlip >= 0) material.flipbook = FlipbookOf(files_->TexFlips[record.TexFlip]);
    if ((record.Flags & kBlended) != 0 && (record.Flags & (kFirst | kSorted)) != 0) {
      material.blend = CourseBlend::Alpha;
      material.hides = (record.Flags & kSorted) != 0;
    }
    material.alphaCutoff = sky ? 1.0f / 255.0f : 0.08f;
    material.clampU = material.clampV = sky;  // or its seams show
    return online::MaterialIndex(course_, material);
  }

  i32 FlipbookOf(const game::tWorldTexFlip& flip) {
    online::CourseFlipbook book{.perSecond = 0.0f};
    for (int i = 0; i < flip.Count; ++i) {
      book.textures.push_back(textures_.Find(flip.Textures[i]));
      if (book.textures.back() < 0) return -1;
    }
    if (book.textures.empty()) return -1;
    const auto same = std::find_if(course_.flipbooks.begin(), course_.flipbooks.end(), [&](const online::CourseFlipbook& b) { return b.textures == book.textures; });
    if (same != course_.flipbooks.end()) return static_cast<i32>(same - course_.flipbooks.begin());
    course_.flipbooks.push_back(std::move(book));
    return static_cast<i32>(course_.flipbooks.size() - 1);
  }

  void AddContext(const game::port::gfx::Context& shape, u32 material, const t4Matrix& place, const Spot& spot, const game::port::gfx::LightRig* rig, u8 bright, CourseMesh& mesh) {
    const size_t firstVertex = mesh.vertices.size(), firstIndex = mesh.indices.size();
    for (const game::port::gfx::Batch& batch : shape.batches) {
      size_t at = 0;
      for (const int length : batch.strips) {
        const u32 first = static_cast<u32>(mesh.vertices.size());
        for (int k = 0; k < length; ++k) {
          const game::port::gfx::ModelVertex& v = batch.vertices[at + static_cast<size_t>(k)];
          constexpr float kPart = 1.0f / 32767.0f, kTexture = 1.0f / 4096.0f;
          CourseVertex out;
          out.position = ToVec3(place * t4Vector(v.pos[0] * kPart, v.pos[1] * kPart, v.pos[2] * kPart, 1.0f)) * kMetres;
          out.uv = Vec2(v.st[0] * kTexture, v.st[1] * kTexture);
          out.colour[0] = out.colour[1] = out.colour[2] = bright;
          if (rig) {
            const float n[3] = {v.normal[0] * kPart, v.normal[1] * kPart, v.normal[2] * kPart};  // as stored: its lights are in its own space (graphics_light.h)
            game::port::gfx::light_colour(*rig, n, out.colour);
          }
          mesh.vertices.push_back(out);
        }
        for (u32 k = 0; k + 2 < static_cast<u32>(length); ++k) {
          for (const u32 corner : {k, k + 1, k + 2}) mesh.indices.push_back(first + corner);
        }
        at += static_cast<size_t>(length);
      }
    }
    const bool good = std::all_of(mesh.vertices.begin() + static_cast<std::ptrdiff_t>(firstVertex), mesh.vertices.end(), [](const CourseVertex& v) { return Finite(v.position); });
    if (!good || mesh.indices.size() == firstIndex) {
      mesh.vertices.resize(firstVertex), mesh.indices.resize(firstIndex);
      return;
    }
    mesh.parts.push_back({material, static_cast<u32>(firstIndex), static_cast<u32>(mesh.indices.size() - firstIndex), online::PartCentre(mesh, firstVertex), spot.motion, spot.thing, spot.piece});
  }

  std::string of_;  // for the log
  const game::cCourseData* files_;
  Textures& textures_;
  Course& course_;
  std::map<const game::tMdrMesh*, game::port::gfx::Context> decoded_;
};

std::vector<games::common::ShapeImage> PicturesOf(const std::string& filesDir, const char* file) {
  std::vector<u8> bytes;
  std::vector<games::common::ShapeImage> pictures;
  if (!platform::ReadFile(platform::JoinPath(filesDir, file), bytes) || !games::common::ReadShapeFile(bytes, pictures)) log::Warn("SSX (2000): {} can't be read", file);
  return pictures;
}

// --- What is solid ---

class Solids {
public:
  Solids(const CourseFiles& files, Course& course) : files_(files), data_(files.data), course_(course) {}

  // `number`: which thing it is. `sets`: riders set something off by it.
  void Add(const game::tInstanceRecord& thing, int number, bool sets, const std::vector<Spot>& spots) {
    const u32 flags = static_cast<u32>(thing.m_iFlags) >> game::INST_START_SHIFT;
    const bool ridden = thing.SurfaceType != game::eST_Undefined;
    if ((flags & game::INST_CAN_BE_HIT) == 0 || thing.SurfaceType == game::eST_NoCollision) return;
    const bool passes = !ridden && (flags & game::INST_SOLID) == 0;
    // What nobody bumps into only matters if something comes of it, even if that is only a sound.
    if (passes && !sets && thing.CollisionSound < 0) return;
    const game::tMdrModelFile& model = files_.ModelOf(thing);
    for (size_t i = 0; i < spots.size(); ++i) {
      const Split at(spots[i].place);
      const i32 shape = at.good ? ShapeOf(thing, *model.Meshes[i], static_cast<int>(i), at) : -1;
      if (shape < 0) continue;
      course_.solids.push_back({.shape = static_cast<u32>(shape), .place = online::Combine(at.place, spots[i].stands), .motion = spots[i].motion, .ridden = ridden, .landing = RidersTurnTo(thing.SurfaceType), .kind = KindOf(thing.SurfaceType),
                                .bounce = std::isfinite(thing.Elasticity) ? std::clamp(thing.Elasticity, 0.0f, 1.0f) : 0.0f,
                                .thing = spots[i].thing, .loose = spots[i].thing >= 0, .piece = spots[i].piece, .passes = passes, .known = number});
    }
  }

private:
  using Key = std::pair<const void*, std::array<i32, 10>>;  // which shape, its size to a thousandth and whether it has two sides

  i32 ShapeOf(const game::tInstanceRecord& about, const game::tMdrMesh& drawn, int number, const Split& at) {
    const game::tPolyModelMesh* faces = nullptr;
    game::bxSphereTree* balls = nullptr;
    const void* own = &drawn;
    if (about.CollisionMethod == game::kCollision_Mesh) {
      const game::tPolyModelMeshList& list = data_.PolyModelMeshes[about.PolyMeshIndex];
      if (number >= list.Count) return -1;
      own = faces = &list.Meshes[number];
    } else if (about.CollisionMethod == game::kCollision_SphereTree) {
      const game::tSphereTreeList& list = data_.SphereTrees[about.CollisionIndex];
      if (number >= list.Count) return -1;
      own = balls = &list.Trees[number];
    } else if (about.CollisionMethod != game::kCollision_Box) {
      return -1;
    }
    Key key{own, {}};
    for (size_t i = 0; i < 9; ++i) {
      const Vec3 axis = at.rest[i / 3];
      key.second[i] = static_cast<i32>(std::lround(std::clamp(i % 3 == 0 ? axis.x : i % 3 == 1 ? axis.y : axis.z, -1e5f, 1e5f) * 1000.0f));
    }
    const bool bothSides = faces && (drawn.Flags & 1) != 0;  // instanceIntersect
    key.second[9] = bothSides;
    const auto [found, added] = shapes_.try_emplace(key, -1);
    if (!added) return found->second;
    online::SolidShape shape;
    shape.bothSides = bothSides;
    if (faces) Faces(*faces, at, shape);
    else if (balls) Balls(*balls, at, shape);
    else Corners(ToVec3(drawn.Min), ToVec3(drawn.Max), at, shape);
    if (!Finite(shape.low) || !Finite(shape.high) || shape.low.x > shape.high.x) return -1;
    course_.solidShapes.push_back(std::move(shape));
    return found->second = static_cast<i32>(course_.solidShapes.size() - 1);
  }

  static void Begin(online::SolidShape& shape) { shape.low = {1e9f, 1e9f, 1e9f}, shape.high = {-1e9f, -1e9f, -1e9f}; }
  static void Reach(online::SolidShape& shape, Vec3 p, float r) {
    shape.low = {std::min(shape.low.x, p.x - r), std::min(shape.low.y, p.y - r), std::min(shape.low.z, p.z - r)};
    shape.high = {std::max(shape.high.x, p.x + r), std::max(shape.high.y, p.y + r), std::max(shape.high.z, p.z + r)};
  }

  static void Faces(const game::tPolyModelMesh& mesh, const Split& at, online::SolidShape& shape) {
    Begin(shape);
    for (int i = 0; i < mesh.NumVertices; ++i) {
      shape.points.push_back(at.Rest(ToVec3(mesh.Vertex[i])) * kMetres);
      Reach(shape, shape.points.back(), 0.0f);
    }
    for (int i = 0; i < mesh.NumFaces; ++i) {
      const int* f = mesh.Face[i];
      std::array<u32, 3> face{static_cast<u32>(f[0]), static_cast<u32>(f[1]), static_cast<u32>(f[2])};
      // Which way is out is what the game's own normal says.
      const Vec3 a = ToVec3(mesh.Vertex[f[0]]), out = online::Cross(ToVec3(mesh.Vertex[f[1]]) - a, ToVec3(mesh.Vertex[f[2]]) - a);
      if ((online::Dot(out, ToVec3(mesh.Normal[i])) < 0.0f) != at.mirrored) std::swap(face[1], face[2]);
      shape.faces.push_back(face);
    }
    if (shape.faces.empty()) shape.low.x = 1.0f, shape.high.x = -1.0f;
  }

  static void Balls(game::bxSphereTree& tree, const Split& at, online::SolidShape& shape) {
    constexpr int kMost = 1 << 18;  // more than the checked trees have
    constexpr size_t kMostBalls = 8192;
    game::tSphTreeInfo& info = *tree.treeInfo;
    std::vector<unsigned char> unpacked;
    const unsigned char* bits = info.bitTree;
    int size = tree.PlainSize;
    if (info.isCompressed) {
      unpacked.resize(static_cast<size_t>(kMost));
      size = game::sphTreeUnRLE(unpacked.data(), info.cmpTree, kMost);
      bits = unpacked.data();
    }
    Begin(shape);
    struct Taking {
      const Split& at;
      online::SolidShape& shape;
    } taking{at, shape};
    const auto leaf = [](void* context, const t4Vector& centre, float radius) {
      Taking& t = *static_cast<Taking*>(context);
      const online::Ball ball{t.at.Rest(ToVec3(centre)) * kMetres, radius * t.at.Largest() * kMetres};
      if (t.shape.balls.size() >= kMostBalls || !Finite(ball.centre) || !(ball.radius > 0.0f && ball.radius < 1e4f)) return;
      t.shape.balls.push_back(ball);
      Reach(t.shape, ball.centre, ball.radius);
    };
    tree.drawLeaves(info.depth, tree.transCenter, 0, 0, size, bits, leaf, &taking);
  }

  static void Corners(Vec3 low, Vec3 high, const Split& at, online::SolidShape& shape) {
    Begin(shape);
    for (int i = 0; i < 8; ++i) Reach(shape, at.Rest({(i & 1) ? high.x : low.x, (i & 2) ? high.y : low.y, (i & 4) ? high.z : low.z}) * kMetres, 0.0f);
  }

  const CourseFiles& files_;
  const game::cCourseData& data_;
  Course& course_;
  std::map<Key, i32> shapes_;
};

// --- Crowds ---

// The people of a crowd are put together anew twelve times a second from the few things that they can be drawn as
// (cCrowdBoxNode). Each of those is here once for every way in which crowds are lit.
LifeCrowds AddCrowds(const CourseFiles& files, const CourseScripts& scripts, Models& models, Course& course) {
  constexpr size_t kMostLooks = 8;  // beyond that a crowd gets the nearest
  struct Look {
    std::array<t4Matrix, 2> lights;
    std::array<Vec3, 3> rest;
    std::array<float, 3> colour;
  };
  std::vector<Look> looks;
  LifeCrowds crowds;
  if (scripts.People().empty()) return crowds;
  for (size_t i = 0; i < files.things.size(); ++i) {
    if (!scripts.Of(i).cheers) continue;
    const game::tInstanceRecord& thing = *files.things[i];
    const Split at(CrowdTransform(thing));
    if (!at.good) continue;
    Look look{.lights = {thing.LightMats, thing.LightColours}, .rest = at.rest, .colour = {}};
    // They stand the other way round.
    for (size_t row = 0; row < 3; ++row) look.lights[0].Rows[row].Vector.X *= -1.0f, look.lights[0].Rows[row].Vector.Z *= -1.0f;
    const float* const lit = &look.lights[0].Rows[0].Vector.X;
    if (std::all_of(lit, lit + 32, [](float v) { return std::isfinite(v); })) {
      u8 colour[4] = {};
      const float ahead[3] = {0.0f, 0.0f, 1.0f};
      game::port::gfx::light_colour(game::port::gfx::model_light_rig(look.lights[0], look.lights[1]), ahead, colour);
      look.colour = {static_cast<float>(colour[0]), static_cast<float>(colour[1]), static_cast<float>(colour[2])};
    }
    size_t best = looks.size();
    float least = 1e9f;
    for (size_t k = 0; k < looks.size(); ++k) {
      float apart = 0.0f;
      for (size_t c = 0; c < 3; ++c) apart = std::max({apart, std::abs(looks[k].colour[c] - look.colour[c]), online::Length(looks[k].rest[c] - look.rest[c]) * 1000.0f});
      if (apart < least) least = apart, best = k;
    }
    constexpr float kSame = 12.0f;  // of 255
    if (least > kSame && looks.size() < kMostLooks) best = looks.size(), looks.push_back(look);
    crowds.looks[static_cast<int>(i)] = best;
  }
  for (size_t k = 0; k < looks.size(); ++k) {
    for (const int person : scripts.People()) {
      const game::tMdrModelFile& model = files.ModelOf(*files.things[static_cast<size_t>(person)]);
      std::vector<Spot> spots(static_cast<size_t>(model.NumMeshes));
      online::CourseThing thing{.pieces = std::vector<Placement>(spots.size()), .shown = false};
      for (size_t m = 0; m < spots.size(); ++m) {
        for (size_t row = 0; row < 3; ++row) spots[m].place.Rows[row] = t4Vector(looks[k].rest[row].x, looks[k].rest[row].y, looks[k].rest[row].z, 0.0f);
        spots[m].place.Rows[3] = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
        spots[m].thing = static_cast<i32>(course.things.size()), spots[m].piece = static_cast<u32>(m);
      }
      if (spots.empty()) continue;
      crowds.people[{k, person}] = course.things.size();
      models.Add(model, files.data.Materials, spots, looks[k].lights.data(), 0, false, course.world, true);
      course.things.push_back(std::move(thing));
    }
  }
  return crowds;
}

// --- Rails ---

online::CoursePath PathOf(CourseFiles& files, const game::tSplineRecord& spline) {
  size_t most = 1;  // so that a ring ends too
  for (int g = 0; g < files.data.NumGroups; ++g) most += files.data.getGroup(g) ? static_cast<size_t>(files.data.getGroup(g)->Header->NumSegments) : 0;
  online::CoursePath path;
  if (spline.NumSegments <= 0) return path;
  const auto at = [&](int ref) { return static_cast<u32>(ref & 0xFFFF) == 0xFFFFu ? nullptr : game::getSplineSegment(&files.data, &ref); };
  const game::cSplineSegment* const first = at(spline.Segment);
  const game::cSplineSegment* segment = first;
  for (size_t k = 0; segment && k < most; ++k) {
    online::CoursePath::Piece piece;
    const auto& across = segment->DistanceToT.Vector;
    const float along[4] = {across.X * 1e6f, across.Y * 1e4f, across.Z * 1e2f, across.W};  // of the distance in centimetres
    for (size_t c = 0; c < 4; ++c) {
      piece.c[c] = ToVec3(segment->Curve.Rows[c]) * kMetres;
      piece.along[c] = along[c];
    }
    piece.start = path.length;
    piece.length = segment->Length * kMetres;
    if (!(piece.length > 0.0f && piece.length < 1e5f) || !Finite(piece.c[0]) || !Finite(piece.c[1]) || !Finite(piece.c[2]) || !Finite(piece.c[3])) break;
    path.length += piece.length;
    path.pieces.push_back(piece);
    segment = segment->isLast() ? nullptr : at(segment->Next);
    if (segment == first) break;
  }
  return path;
}

void AddRails(CourseFiles& files, const CourseScripts& scripts, Course& course) {
  for (size_t i = 0; i < files.rails.size(); ++i) {
    const game::tSplineRecord& spline = *files.rails[i];
    const int surface = static_cast<i16>(spline.SurfaceType);
    if (surface == game::eST_Undefined || ((spline.Flags & game::RAIL_ON) == 0 && !scripts.RailSwitches(static_cast<int>(i)))) continue;
    online::CoursePath path = PathOf(files, spline);
    if (path.pieces.empty()) continue;
    course.paths.push_back(std::move(path));
    course.rails.push_back({.path = static_cast<i32>(course.paths.size() - 1), .kind = KindOf(surface), .known = static_cast<i32>(i)});
  }
}

// What goes along a way of its own hangs on a wire (cSplineCursor::draw).
void AddWires(CourseFiles& files, const CourseScripts& scripts, Course& course) {
  for (const auto& [spline, colour] : scripts.Wires()) {
    if (spline < 0 || static_cast<size_t>(spline) >= files.rails.size()) continue;
    online::CoursePath path = PathOf(files, *files.rails[static_cast<size_t>(spline)]);
    if (path.pieces.empty()) continue;
    course.paths.push_back(std::move(path));
    online::CourseCable cable{.path = static_cast<i32>(course.paths.size() - 1), .material = online::MaterialIndex(course, {})};
    for (size_t c = 0; c < 3; ++c) cable.colour[c] = static_cast<u8>((std::isfinite(colour[c]) ? std::clamp(colour[c], 0.0f, 1.0f) : 0.0f) * online::kLightOne);
    cable.colour[3] = online::kLightOne;
    course.cables.push_back(cable);
  }
}

// Which of the effects' pictures has that name; -1 if none.
int EffectNamed(const std::vector<games::common::ShapeImage>& shapes, std::string_view name) {
  const auto named = std::find_if(shapes.begin(), shapes.end(), [&](const games::common::ShapeImage& s) { return s.shortName == name; });
  return named != shapes.end() ? static_cast<int>(named - shapes.begin()) : -1;
}

// --- Light ---

void AddLights(const CourseFiles& files, Course& course) {
  constexpr float kFurthest = 9999.0f;  // m: a lamp of the game's never ends, but only what a square's list has reaches a place
  constexpr float kFull = online::kLightOne / 255.0f;  // 1 is a picture as it is, which this engine has at twice that
  std::vector<i32> lampOf(files.lights.size(), -1);  // which lamp each of the lights is
  online::CourseRiderLight light;
  light.sun = {}, light.sun.terms = {};
  light.rim = 0.0f, light.strongestOnly = true;  // getCourseLight: the three strongest, and no edges that glow
  Vec3 around;
  bool lit = false;
  for (size_t i = 0; i < files.lights.size(); ++i) {
    enum { kDirectional, kSpot, kPoint, kAmbient };  // tLightRecord::m_eLightType
    const game::tLightRecord& l = *files.lights[i];
    const Vec3 colour = ToVec3(l.Colour), direction = ToVec3(l.m_fvDirection), place = ToVec3(l.m_fvWorldPos) * kMetres;
    if (!Finite(colour) || !Finite(direction) || !Finite(place) || !(online::Length(colour) < 1e4f)) continue;
    if (l.m_eLightType == kAmbient) {  // each course has one of these and one direction, for every place on it
      around = around + colour;
      lit = true;
    } else if (l.m_eLightType == kDirectional) {
      online::LightAround::Beam next{online::Normalised(direction * -1.0f), colour * kFull};
      const auto sum = [](Vec3 c) { return std::abs(c.x + c.y + c.z); };
      for (online::LightAround::Beam& b : light.beams) {
        if (sum(next.colour) > sum(b.colour)) std::swap(next, b);
      }
      lit = true;
    } else if (l.m_eLightType == kPoint || l.m_eLightType == kSpot) {
      online::CourseLamp lamp{.place = place, .colour = colour * kFull, .reach = kFurthest, .fadesFrom = kFurthest, .falloff = static_cast<u8>(std::clamp(l.Falloff, 0, 3))};
      if (l.m_eLightType == kSpot) {
        lamp.direction = online::Normalised(direction);
        lamp.inner = lamp.outer = std::isfinite(l.Cone) ? std::clamp(l.Cone, -1.0f, 1.0f) : -1.0f;
        lamp.narrows = std::isfinite(l.Sharpness) ? std::clamp(l.Sharpness, 0.0f, 64.0f) : 0.0f;
      }
      lampOf[i] = static_cast<i32>(course.lamps.size());
      course.lamps.push_back(lamp);
    }
  }
  const online::CourseLampMap& lists = files.lightLists;
  course.lampMap = {.corner = lists.corner, .size = lists.size, .across = lists.across, .down = lists.down};
  for (size_t square = 0; square + 1 < lists.first.size(); ++square) {
    course.lampMap.first.push_back(static_cast<u32>(course.lampMap.lamps.size()));
    for (u32 k = lists.first[square]; k < lists.first[square + 1]; ++k) {
      if (const i32 lamp = lampOf[lists.lamps[k]]; lamp >= 0) course.lampMap.lamps.push_back(static_cast<u32>(lamp));
    }
  }
  course.lampMap.first.push_back(static_cast<u32>(course.lampMap.lamps.size()));
  if (!lit) return;
  light.sun.terms[0] = around * kFull;
  light.shade = light.inside = light.sun;  // the game doesn't tell them apart
  course.riderLight.values.push_back(light);
}

// What the game's code itself says about a course (cWorldConf).
std::optional<game::cCourseConf> SettingsOf(int venue) {
  const auto all = std::make_unique<game::cWorldConf>();
  game::initCourseConfigs(all.get());
  if (venue < 0 || static_cast<size_t>(venue) >= std::size(all->Configs)) return std::nullopt;
  return *all->getConfig(venue);
}

// A quarter of the picture that glows and the sun are drawn with (its effects' "lens").
struct LensPart {
  Vec2 from, to;
};
constexpr LensPart kSmallGlow{{0.0f, 0.0f}, {0.5f, 0.5f}}, kWideGlow{{0.5f, 0.0f}, {1.0f, 0.5f}}, kStreaks{{0.0f, 0.5f}, {0.5f, 1.0f}};

// What some lamps glow with (SetUpFlares): two pictures that stay upright and one that turns.
void AddHalos(const CourseFiles& files, i32 lens, Course& course) {
  const std::optional<game::cCourseConf> about = SettingsOf(files.venue);
  if (lens < 0 || !about) return;
  const game::cCourseConf& conf = *about;
  for (const game::tLightRecord* const light : files.lights) {
    const game::tLightRecord& l = *light;
    constexpr float kRadii[] = {0.0f, 1.0073963f, 2.0007842f, 3.0f};  // m
    if (l.FlareSize < 1 || l.FlareSize > 3) continue;
    const float radius = kRadii[l.FlareSize], before = static_cast<float>(std::max<int>(l.FlareDepthOffset, 0)) + 0.5f;
    const Vec3 place = ToVec3(l.m_fvWorldPos) * kMetres, colour = online::Normalised(ToVec3(l.Colour));
    if (!Finite(place) || !Finite(colour)) continue;
    online::CourseHalo halo{.texture = lens, .place = place, .radius = radius, .colour = colour, .strength = conf.HaloAlphas[0], .glare = true, .uvFrom = kSmallGlow.from, .uvTo = kSmallGlow.to,
                            .upright = true, .before = before, .furthest = conf.HaloDistance * kMetres};
    course.halos.push_back(halo);
    halo.radius = radius * conf.HaloSize, halo.grows = radius * 1.0095813f, halo.strength = conf.HaloAlphas[1], halo.uvFrom = kWideGlow.from, halo.uvTo = kWideGlow.to;
    course.halos.push_back(halo);
    halo.radius = radius * conf.TurnedHaloSize, halo.grows = radius * 1.2522545f, halo.strength = conf.HaloAlphas[2], halo.uvFrom = kStreaks.from, halo.uvTo = kStreaks.to, halo.upright = false;
    course.halos.push_back(halo);
  }
}

// SetUpSunFlare's kSunRayAngles and kSunRayBrightness.
constexpr online::CourseSunRay kSunRays[] = {
    {0.0f, 0.285714f}, {0.261799f, 0.47619f}, {0.453786f, 0.761905f}, {0.541052f, 0.571429f}, {0.698132f, 0.285714f}, {0.959931f, 0.428571f}, {1.169371f, 0.523809f}, {1.343903f, 0.809524f},
    {1.413717f, 0.714286f}, {1.518436f, 0.380952f}, {1.745329f, 0.809524f}, {1.815142f, 0.666667f}, {1.937315f, 0.857143f}, {1.989675f, 0.238095f}, {2.268928f, 0.428571f}, {2.478367f, 0.714286f},
    {2.583087f, 0.809524f}, {2.6529f, 0.571429f}, {2.80998f, 0.285714f}, {3.071779f, 0.190476f}, {3.368485f, 0.333333f}, {3.612831f, 0.714286f}, {3.717551f, 0.619048f}, {3.857177f, 0.714286f},
    {3.961897f, 0.238095f}, {4.24115f, 0.428571f}, {4.450589f, 0.333333f}, {4.694935f, 0.714286f}, {4.799655f, 0.428571f}, {5.009095f, 0.666667f}, {5.131268f, 0.47619f}, {5.323254f, 0.761905f},
    {5.410521f, 0.523809f}, {5.585053f, 0.190476f}, {5.881759f, 0.761905f}, {5.969026f, 0.523809f}, {6.143559f, 0.619048f}};

// `lens`: the glows' picture; `flake`: the snow's. -1 for one that isn't there.
void AddWeather(int venue, i32 lens, i32 flake, Course& course) {
  const std::optional<game::cCourseConf> about = SettingsOf(venue);
  if (!about) return;
  const game::cCourseConf& conf = *about;
  const auto three = [](int r, int g, int b) { return Vec3{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)} * (1.0f / 255.0f); };
  if (conf.SunEnabled && lens >= 0) {
    constexpr float kDegrees = 0.0174532925f;
    const float heading = conf.SunHeading * kDegrees, pitch = conf.SunPitch * kDegrees;
    online::CourseSun sun{.texture = lens, .direction = {std::cos(heading) * std::cos(pitch), std::sin(heading) * std::cos(pitch), std::sin(pitch)},
                          .colour = three(conf.SunRed, conf.SunGreen, conf.SunBlue), .strength = conf.SunAlpha, .size = conf.SunSize / conf.SunDistance,
                          .uvFrom = kWideGlow.from, .uvTo = kWideGlow.to, .zooms = true, .rayTexture = static_cast<i32>(course.textures.size()),
                          .rayColour = three(conf.RayRed, conf.RayGreen, conf.RayBlue), .rayStrength = conf.RayAlpha};
    course.textures.push_back({.width = 1, .height = 1, .rgba = {255, 255, 255, 255}});
    course.sunRays.assign(std::begin(kSunRays), std::end(kSunRays));
    course.sun.values.push_back(sun);
  }
  // cSnowFallMan's, for which the game also decides by chance how much there is, from 0.05 to 0.2 flakes a cubic metre, and
  // whether it falls at all. Here everybody sees it for themselves, however many ride.
  std::random_device chance;
  if (flake >= 0 && conf.SnowChance > 0.0f && std::uniform_real_distribution<float>()(chance) < conf.SnowChance) {
    constexpr float kReach = 7 * 3.5f, kEach = 0.125f;  // m; flakes a cubic metre
    course.flake = flake;
    course.snowfall.values.push_back({.flakes = kEach * 8.0f * kReach * kReach * kReach, .flakeSize = 0.06f, .flakeStrength = 0.1875f, .fall = 3.0f, .reach = kReach, .glows = true});
  }
  const int* colour = conf.ScreenColour;
  online::CourseFog clear;  // no haze: only what is behind the sky, which leaves a hole at the top
  clear.colour = Vec3{static_cast<float>(colour[0]), static_cast<float>(colour[1]), static_cast<float>(colour[2])} * (1.0f / 255.0f);
  course.fog.values.push_back(clear);
}

// Its model, around the eye (cSkyBoxObjNode).
void AddSky(const CourseFiles& files, Course& course) {
  if (!files.sky.Model()) return;
  constexpr u8 kAsItIs = 128;  // clearLightMats
  Textures textures(files.skyTextures, false, course.textures);
  Models(files.code + "'s sky", nullptr, textures, course).Add(*files.sky.Model(), files.sky.Materials(), StillSpots(*files.sky.Model(), t4Matrix::Identity), nullptr, kAsItIs, true, course.sky);
}

// --- The way down ---

online::RouteLine LineOf(const game::cPath& path) {
  using Kind = online::RouteMark::Kind;
  constexpr float kKmh = 1.0f / 3.6f;
  online::RouteLine line;
  Vec3 place = ToVec3(path.Start) * kMetres;
  line.points.push_back(place);
  line.along.push_back(0.0f);
  for (int i = 0; i < path.NumNodes; ++i) {
    const float length = path.Nodes[i].Len * kMetres;
    line.points.push_back(place = place + ToVec3(path.Nodes[i].Dir) * length);
    line.along.push_back(line.along.back() + length);
  }
  for (int i = 0; i < path.NumEvents; ++i) {
    const game::tPathEventNode& event = path.Events[i];
    online::RouteMark mark{.from = event.ParamStart * kMetres, .to = event.ParamEnd * kMetres};
    switch (event.Type) {
      case game::PE_Jump:  // cComputer's: the speed over a bit for a spin and one for a flip
        mark.kind = Kind::Jump, mark.speed = static_cast<float>(event.Arg >> 2) * kKmh, mark.spins = (event.Arg & 2) != 0, mark.flips = (event.Arg & 1) != 0;
        break;
      case game::PE_SpeedZone: mark.kind = Kind::Speed, mark.speed = static_cast<float>(event.Arg) * kKmh; break;
      case game::PE_Railslide: mark.kind = Kind::Rail; break;
      case game::PE_ResetZone: mark.kind = event.Arg == 0 ? Kind::ResetTo : Kind::ResetFrom; break;  // cAIPath::getResetPos
      case game::PE_Fork: mark.kind = Kind::Fork; break;
      case game::PE_Checkpoint: mark.kind = Kind::Checkpoint, mark.seconds = std::clamp(static_cast<float>(event.Arg), 0.0f, 3600.0f); break;
      case game::PE_Lap: mark.kind = Kind::Lap; break;
      case game::PE_FinishLine: mark.kind = Kind::Finish; break;
      default: continue;
    }
    line.marks.push_back(mark);
  }
  return line;
}

void AddRoute(game::cPathSys& paths, Course& course) {
  online::CourseRoute route;
  for (int i = 0; i < paths.NumTrackPaths; ++i) {
    route.ways.push_back(LineOf(paths.TrackPaths[i]));
    route.ways.back().left = paths.TrackPaths[i].BaseDistanceLeft * kMetres;
  }
  // cBoarder::initAlways: only one course has the event for it, and is ridden round three times.
  for (int i = 0; i < paths.NumTrackPaths && route.laps.rounds == 0; ++i) {
    game::cEventPath& path = paths.TrackPaths[i];
    if (const game::tPathEventNode* event = path.findEvent(game::PE_Lap)) {
      route.laps = {.rounds = 3, .line = (path.BaseDistanceLeft - event->ParamStart) * kMetres, .length = paths.getMainPath()->BaseDistanceLeft * kMetres};
    }
  }
  for (int i = 0; i < paths.NumAIPaths; ++i) {
    const game::cAIPath& path = paths.AIPaths[i];
    online::RouteLine& line = route.lines.emplace_back(LineOf(path));
    line.worth = std::clamp(static_cast<float>(path.PathAttributes) / 100.0f, 0.0f, 1.0f);
  }
  for (int i = 0; i < 8; ++i) {
    game::cAIPath* path = paths.getStartPath(i);
    if (!path) continue;
    const Vec3 heading = ToVec3(path->getPathHeading(0.0f)), level{heading.x, heading.y, 0.0f};
    if (!Finite(level) || !(online::Length(level) > 0.01f)) continue;
    course.starts.push_back({ToVec3(path->getStart()) * kMetres, online::Normalised(level)});
  }
  if (online::ValidRoute(route)) course.route = std::move(route);
  else log::Warn("SSX (2000): {} has a broken way down", course.id);
}

// --- Content ---

class OnlineContent final : public online::Content {
public:
  explicit OnlineContent(std::string filesDir) : filesDir_(std::move(filesDir)) {}
  const char* GameId() const override { return "ssx"; }

  bool LoadCourse(std::string_view id, Course& out, std::string* error) const override { return LoadCourseFor(id, online::EventKind::Race, out, error); }

  // The game's showoffs have some things that its races do without: what gives riders points.
  bool LoadCourseFor(std::string_view id, online::EventKind kind, Course& out, std::string* error) const override {
    const games::ssx::EventCourse* known = Known(id, error);
    if (!known) return false;
    const bool points = kind == online::EventKind::Slopestyle;
    const auto kept = std::make_shared<CourseFiles>();  // for as long as the course is there: what its things do reads them
    CourseFiles& files = *kept;
    if (!files.Load(filesDir_, known->code, error)) return false;
    files.venue = known->id;
    out = {};
    out.id = id;
    out.name = known->name;
    Textures textures(files.textures, false, out.textures), lightMaps(files.lightMaps, true, out.lightMaps);
    for (size_t i = 0; i < files.patches.size(); ++i) AddPatch(*files.patches[i], static_cast<int>(i), files.data.Materials[files.patches[i]->Material], textures, lightMaps, out);
    Models models(files.code, &files.data, textures, out);
    const CourseScripts scripts(files);
    std::vector<LifeThing> changing;
    Solids solids(files, out);
    for (size_t i = 0; i < files.things.size(); ++i) {
      const game::tInstanceRecord& thing = *files.things[i];
      if (files.onlyInShowoffs[i] && !points) continue;
      const game::tMdrModelFile& model = files.ModelOf(thing);
      const CourseScripts::Thing& does = scripts.Of(i);
      std::vector<Spot> spots = StillSpots(model, thing.m_fmTransform);
      const u32 flags = static_cast<u32>(thing.m_iFlags) >> game::INST_START_SHIFT;
      constexpr int kDrawnByNode = 1;  // tMdrModelFile::Flags
      const bool shown = (flags & game::INST_VISIBLE) != 0 && (model.Flags & kDrawnByNode) == 0;
      if (does.changes) {
        LifeThing& change = changing.emplace_back(LifeThing{.number = static_cast<int>(i), .thing = out.things.size(), .bends = std::nullopt});
        spots = ThingSpots(std::move(spots), shown, out);
        if (does.bends) change.bends = models.SheetOf(model, files.data.Materials, &thing.LightMats, static_cast<u32>(change.thing));
      }
      // cSplinePathNode::render has no light for what goes along a way, but as bright as it is.
      constexpr u8 kAsItIs = 128;
      if (does.changes || shown) models.Add(model, files.data.Materials, spots, does.along && !does.animates ? nullptr : &thing.LightMats, kAsItIs, false, out.world, does.flips);
      solids.Add(thing, static_cast<int>(i), does.hit, spots);
    }
    LifeCrowds crowds = AddCrowds(files, scripts, models, out);
    AddRails(files, scripts, out);
    AddWires(files, scripts, out);
    const auto effectShapes = PicturesOf(filesDir_, kEffects);
    Textures effectTextures(effectShapes, false, out.textures);
    const i32 lens = effectTextures.Find(EffectNamed(effectShapes, "lens"));
    AddLights(files, out);
    AddHalos(files, lens, out);
    AddRoute(files.paths, out);
    AddWeather(known->id, lens, effectTextures.Find(EffectNamed(effectShapes, "str2")), out);
    if (out.starts.empty()) {
      if (error) *error = std::format("{} has no start", id);
      return false;
    }
    out.look.shadow = kRiderShadow, out.look.ridersNearer = kRidersNearer;
    out.start = out.starts[0].place, out.startDirection = out.starts[0].direction;
    AddSky(files, out);
    std::vector<i32> effects(std::size(kParticleTextures), -1);
    for (const int e : scripts.Effects()) {
      if (e >= 0 && static_cast<size_t>(e) < effects.size()) effects[static_cast<size_t>(e)] = effectTextures.Find(EffectNamed(effectShapes, kParticleTextures[e]));
    }
    out.details = MakeCourseDetails(kept, std::move(changing), std::move(crowds), std::move(effects), scripts.WhenNear());
    log::Debug("SSX (2000): {}: {} patches, {} things of which {} change, {} solid shapes, {} rails, {} lamps, {} glows, {} ways, {} lines, {} wires", out.id, files.patches.size(), files.things.size(), out.things.size(), out.solidShapes.size(),
               out.rails.size(), out.lamps.size(), out.halos.size() / 3, out.route.ways.size(), out.route.lines.size(), out.cables.size());
    return true;
  }

  bool LoadSky(std::string_view courseId, Course& out, std::string* error) const override {
    const games::ssx::EventCourse* known = Known(courseId, error);
    CourseFiles files;
    if (!known || !files.LoadSky(filesDir_, known->code, error)) return false;
    out = {};
    out.id = std::format("ssx/sky/{}", known->code), out.name = known->name;
    AddSky(files, out);
    const auto effectShapes = PicturesOf(filesDir_, kEffects);
    AddWeather(known->id, Textures(effectShapes, false, out.textures).Find(EffectNamed(effectShapes, "lens")), -1, out);
    if (out.sky.parts.empty()) {
      if (error) *error = std::format("{} has no sky", courseId);
      return false;
    }
    return online::ValidCourse(out, error);
  }

  bool LoadCharacter(std::string_view id, std::string_view outfit, online::Character& out, std::string* error) const override {
    const std::string_view key = id.empty() ? std::string_view("mac") : KeyOf(id);
    out = {};
    out.id = OnlineRiderId(key);
    return LoadRider(filesDir_, key, outfit, out, error);
  }
  std::unique_ptr<online::Wardrobe> OpenWardrobe(std::string_view id, std::string_view outfit, std::string* error) const override {
    return ssx1::OpenWardrobe(filesDir_, KeyOf(id), outfit, error);
  }
  std::unique_ptr<online::Standing> Stand(const online::Character& character, std::string* error) const override { return StandRider(filesDir_, character, error); }
  bool HasDressingRoom() const override { return true; }
  std::unique_ptr<online::DressingRoom> LoadDressingRoom(std::string_view id, std::string* error) const override { return OpenDressingRoom(filesDir_, KeyOf(id), error); }
  std::unique_ptr<online::RiderVoices> LoadVoices(std::span<const std::string> riders, std::string* error) const override { return LoadRiderVoices(filesDir_, riders, error); }

private:
  static constexpr const char* kEffects = "DATA/TEXTURES/PARTICLE.SSH";

  static const games::ssx::EventCourse* Known(std::string_view id, std::string* error) {
    const std::string_view code = id.starts_with(kCoursePrefix) ? id.substr(kCoursePrefix.size()) : std::string_view();
    for (const games::ssx::EventCourse& c : games::ssx::EventCourses()) {
      if (code == c.code) return &c;
    }
    if (error) *error = std::format("SSX (2000) has no course {}", id);
    return nullptr;
  }
  static std::string_view KeyOf(std::string_view id) { return id.starts_with(kRiderPrefix) ? id.substr(kRiderPrefix.size()) : std::string_view(); }

  std::string filesDir_;
};

}  // namespace

std::string OnlineCourseId(std::string_view code) { return std::string(kCoursePrefix) + std::string(code); }

std::string OnlineRiderId(std::string_view key) { return std::string(kRiderPrefix) + std::string(key); }

std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir) { return std::make_unique<OnlineContent>(std::move(filesDir)); }

}  // namespace ssx::online::ssx1
