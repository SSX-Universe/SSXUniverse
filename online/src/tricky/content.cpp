// SSX Tricky's courses for SSX Online: what the game's own code makes of a course's files (course_files.h, game/) turned
// into an online::Course. What the pieces are drawn, lit and hit by is as in the decomp (render/ps2graphicsman.cpp,
// intersect/intersect.cpp, object/instancenode.cpp, path/) and its port (games/tricky/port/game/graphics_patch.cpp,
// graphics_model.cpp, graphics_light.h).
#include "ssx/core/same_math.h"
#include "ssx/online/board.h"
#include "ssx/online/tricky/content.h"

#include "effect_pictures.h"
#include "../ea/letters.h"
#include "course_files.h"
#include "course_life.h"
#include "course_scripts.h"
#include "course_split.h"
#include "film.h"
#include "intersect/patchrecord.h"
#include "intersect/worldconf.h"
#include "object/animobject.h"
#include "object/animrecord.h"
#include "object/instancerecord.h"
#include "object/railmannode.h"
#include "port/graphics_light.h"
#include "port/graphics_model.h"
#include "render/lightrecord.h"
#include "racesound/race_sounds.h"
#include "riders.h"
#include "stage.h"
#include "bx/core/hashname.h"
#include "ssx/core/log.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "util/surfprop.h"
#include "visualfx/fxloader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <utility>

namespace ssx::online::tricky {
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

constexpr std::string_view kCoursePrefix = "tricky/course/", kRiderPrefix = "tricky/rider/", kBoardPrefix = "tricky/board/";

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

// `number`: which of the file's patches it is.
void AddPatch(const game::tPatchRecord& patch, int number, bool points, Textures& textures, Textures& lightMaps, Course& course) {
  if (patch.m_iFlags < 0 && !points) return;  // only there for showoffs
  float record[0x15][4];  // what the patch program got (the port's draw_grid)
  static_assert(sizeof(record) <= sizeof(patch));
  std::memcpy(record, &patch, sizeof(record));
  std::array<Vec3, 16> curve;
  for (size_t i = 0; i < curve.size(); ++i) curve[i] = Vec3{record[5 + i][0], record[5 + i][1], record[5 + i][2]} * kMetres;
  if (!std::all_of(curve.begin(), curve.end(), Finite)) return;

  if (patch.m_eSurfaceType != game::eST_NoCollision) {
    online::GroundPatch ground{.c = curve, .kind = KindOf(patch.m_eSurfaceType), .resets = patch.m_eSurfaceType == game::eST_Reset, .landing = RidersTurnTo(patch.m_eSurfaceType), .slide = IsSlide(patch.m_eSurfaceType), .known = number};
    course.ground.push_back(ground);
  }

  CourseMaterial material;
  material.texture = textures.Find(patch.m_sTextures[0]);
  material.lightMap = lightMaps.Find(patch.m_sTextures[1]);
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

// --- What moves ---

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

// Where each mesh of a model is while nothing moves it (cPS2GraphicsMan::RenderModel).
std::vector<Spot> StillSpots(const game::tModelRecord& model, const t4Matrix& transform) {
  std::vector<Spot> spots(static_cast<size_t>(model.m_iNumMeshes));
  const game::tModelMesh* mesh = model.m_Meshes;
  for (size_t i = 0; i < spots.size(); ++i, ++mesh) spots[i].place = *mesh->Matrix * (mesh->Parent != -1 ? spots[static_cast<size_t>(mesh->Parent)].place : transform);
  return spots;
}

// A number from 0 to 1 that is a thing's own, where the game takes a random one: it is the same for every player.
float OwnPart(u32 thing) { return static_cast<float>((thing * 2654435761u) >> 16) / 65535.0f; }

// cMeshAnimFrame. An angle that no curve moves the game turns from degrees into radians twice; so it is here.
void ReadCurves(const game::tAnimRecord& record, float size, online::CourseMotion& out) {
  constexpr float kRadians = 3.14159265f / 180.0f;
  const game::tChannelRef* channel = record.m_pChannels;
  int left = record.m_NumChannels;
  for (int k = 0; k < 6; ++k) {
    const float unit = k < 3 ? size * kMetres : -kRadians;
    online::CourseCurve& curve = out.curves[static_cast<size_t>(k)];
    curve.constant = record.StartValues[k] * unit * (k < 3 ? 1.0f : kRadians);
    if ((record.m_ChannelMask >> k & 1) == 0 || left-- <= 0) continue;
    const game::tChannelRecord& from = *(channel++)->Pointer;
    for (int i = 0; i < from.m_NumSegments; ++i) {
      const game::tSegmentRecord& s = from.m_pSegment[i];
      const auto& v = s.m_fvInv;
      if (!std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2]) || !std::isfinite(v[3]) || !std::isfinite(s.m_fStart) || !std::isfinite(s.m_fEnd)) continue;
      if (!curve.pieces.empty() && s.m_fStart < curve.pieces.back().start) continue;
      curve.pieces.push_back({{v[0] * unit, v[1] * unit, v[2] * unit, v[3] * unit}, s.m_fStart, s.m_fEnd});
    }
  }
}

// cAnimObjectNode, from the time alone.
online::CourseMotion MotionOf(const game::tAnimObjectData& data, const game::tModelRecord& model, u32 thing) {
  using Repeat = online::CourseMotion::Repeat;
  constexpr float kFrame = 1.0f / 30.0f;
  online::CourseMotion m;
  m.keyed = true;
  const auto sane = [](float v, float otherwise) { return std::isfinite(v) && std::abs(v) < 1e6f ? v : otherwise; };
  m.from = std::max(sane(data.FromTime, 0.0f), 0.0f) * kFrame;
  const float to = sane(data.ToTime, -1.0f);
  m.to = std::max((to < 0.0f ? sane(model.AnimTime, 0.0f) : to) * kFrame, m.from);
  m.rate = (sane(data.Speed, 0.0f) + sane(data.SpeedRange, 0.0f) * (OwnPart(thing) * 2.0f - 1.0f)) * kFrame;
  if (data.Dir == game::kAnimDir_Backwards) m.rate = -m.rate;
  if (data.RandomStart) m.begin = OwnPart(thing + 1) * (m.to - m.from);
  m.repeat = data.Type == game::kAnimObject_BackAndForth ? Repeat::BackAndForth : data.Type == game::kAnimObject_Again ? Repeat::Loop : Repeat::Once;
  return m;
}

// The same while its script animates it (cAnimObjectNode::drawInstance); none if it can't be.
std::optional<std::vector<Spot>> MovingSpots(const game::tModelRecord& model, const t4Matrix& transform, const online::CourseMotion& how, Course& course) {
  const size_t before = course.motions.size();
  std::vector<Spot> spots(static_cast<size_t>(model.m_iNumMeshes));
  const game::tModelMesh* mesh = model.m_Meshes;
  for (size_t i = 0; i < spots.size(); ++i, ++mesh) {
    const Spot on = mesh->Parent != -1 ? spots[static_cast<size_t>(mesh->Parent)] : Spot{-1, transform};
    const game::tAnimRecord* animation = mesh->Animation;
    if (!animation) {
      spots[i] = {on.motion, *mesh->Matrix * on.place};
      continue;
    }
    // A motion only turns and moves; how large the thing is goes into its curves and its points.
    const Split base(on.place);
    const float size = online::Length(base.rest[0]);
    if (!base.good || !base.Even(size)) {
      course.motions.resize(before);
      return std::nullopt;
    }
    online::CourseMotion motion = how;
    motion.parent = on.motion;
    motion.base = base.place;
    ReadCurves(*animation, size, motion);
    course.motions.push_back(std::move(motion));
    spots[i] = {static_cast<i32>(course.motions.size() - 1), t4Matrix::Identity.scale(t4Vector(size, size, size, 1.0f))};
  }
  if (course.motions.size() == before) return std::nullopt;
  return spots;
}

// What a script does to the pictures of a thing (cUVScrollNode, cTexFlipNode).
struct Slides {
  online::CourseScroll scroll;
  float flips = 0.0f;  // pictures a second
  int first = 0;
  bool backwards = false;
};

Slides SlidesOf(const CourseScripts::Thing& thing, u32 number) {
  constexpr float kTicks = 60.0f;
  Slides out;
  const auto sane = [](float v) { return std::isfinite(v) && std::abs(v) < 1e4f ? v : 0.0f; };
  const game::tMakeUVScrollData* scroll = thing.both ? thing.both : thing.scrolls;
  if (scroll && !(scroll->Life > 0.0f)) {
    using Kind = online::CourseScroll::Kind;
    out.scroll.kind = scroll->Type == game::kUVScroll_Smooth ? Kind::Eased : scroll->Type == game::kUVScroll_BackAndForth ? Kind::BackAndForth : Kind::Steady;
    out.scroll.speed = Vec2(sane(scroll->ScrollU), sane(scroll->ScrollV)) * kTicks;
    out.scroll.on = std::max(sane(scroll->TimeOn), 0.0f), out.scroll.off = std::max(sane(scroll->TimeOff), 0.0f);
  }
  int first = 0;
  if (thing.both) out.flips = sane(thing.both->FlipSpeed), first = thing.both->StartId, out.backwards = thing.both->FlipDir != 0;
  else if (thing.flips) out.flips = sane(thing.flips->Speed), first = thing.flips->StartId, out.backwards = thing.flips->Dir != 0;
  out.flips = std::max(out.flips, 0.0f);
  out.first = first < 0 ? static_cast<int>(OwnPart(number) * 8.0f) : first;
  return out;
}

// --- Models ---

// A model that is a single quad (GetMeshQuad): what the game bends into a grid for a fence or a flag.
struct Quad {
  std::array<Vec3, 4> corners;  // in the model's space, its size included
  Vec3 out;                     // the first corner's normal
  std::array<Vec2, 4> uv;
  std::array<std::array<u8, 4>, 4> colours{};
  u32 material = 0;
};

class Models {
public:
  Models(const ResolvedCourse& file, Textures& textures, Course& course) : file_(file), textures_(textures), course_(course) {}

  // `lights`: the matrices of the light at its place, or null for a model that shines by itself, as `bright` as that.
  void Add(const game::tModelRecord& model, const game::tMaterialBlockRecord& materials, const std::vector<Spot>& spots, const Slides& slides, const t4Matrix* lights,
           u8 bright, bool sky, CourseMesh& mesh, const std::function<std::optional<u32>(int)>& own = nullptr, int look = game::kLook_Own) {
    look_ = static_cast<u8>(look);
    namespace gfx = game::port::gfx;
    const gfx::LightRig rig = lights ? gfx::model_light_rig(lights[0], lights[1]) : gfx::LightRig{};
    const t4Vector scale(model.Scale.Vector.X, model.Scale.Vector.Y, model.Scale.Vector.Z, 1.0f);
    const game::tModelMesh* part = model.m_Meshes;
    for (size_t i = 0; i < spots.size(); ++i, ++part) {
      const game::tPS2Mesh* data = part->MeshLodHi;
      if (!data) continue;
      const t4Matrix place = spots[i].place.scale(scale);
      for (int c = 0; c < data->NumContexts; ++c) {
        const game::tPS2MeshContext* context = data->Contexts[c];
        if (context->MaterialIndex < 0) continue;
        if (own) {
          const std::optional<u32> material = own(context->MaterialIndex);
          const gfx::Context& shape = Decode(context->Data);
          if (material && !shape.batches.empty()) AddContext(shape, *material, place, spots[i], lights ? &rig : nullptr, bright, mesh);
          continue;
        }
        if (context->MaterialIndex >= materials.NumMaterials) continue;
        const game::tMaterialRecord* record = materials.Materials[context->MaterialIndex].m_pMaterial;
        const gfx::Context& shape = Decode(context->Data);
        if (shape.batches.empty()) continue;
        AddContext(shape, MaterialOf(*record, slides, sky, spots[i].thing >= 0), place, spots[i], lights ? &rig : nullptr, bright, mesh);
      }
    }
  }

  // `flat`: lit as if it faced its x axis, as flags are, rather than by its first corner.
  std::optional<Quad> QuadOf(const game::tInstanceRecord& thing, bool flat) {
    namespace gfx = game::port::gfx;
    const game::tModelRecord& model = *thing.m_Model;
    if (model.m_iNumMeshes < 1 || !model.m_Meshes[0].MeshLodHi || thing.m_MaterialBlock->NumMaterials < 1) return std::nullopt;
    const game::tPS2Mesh& mesh = *model.m_Meshes[0].MeshLodHi;
    if (mesh.NumContexts < 1) return std::nullopt;
    const gfx::Context& shape = Decode(mesh.Contexts[0]->Data);
    if (shape.batches.empty() || shape.batches[0].vertices.size() < 4) return std::nullopt;
    Quad quad;
    const auto& v = shape.batches[0].vertices;
    constexpr float kPart = 1.0f / 32767.0f, kTexture = 1.0f / 4096.0f;
    // As it is drawn then, its own size across is never below 1.
    const Vec3 size{std::max(model.Scale.Vector.X, 1.0f), model.Scale.Vector.Y, model.Scale.Vector.Z};
    quad.out = Vec3{static_cast<float>(v[0].normal[0]), static_cast<float>(v[0].normal[1]), static_cast<float>(v[0].normal[2])} * kPart;
    const Vec3 normal = flat ? Vec3{1.0f, 0.0f, 0.0f} : quad.out;  // in its own space, as its lights are (graphics_light.h)
    const gfx::LightRig rig = gfx::model_light_rig(thing.LightMats[0], thing.LightMats[1]);
    const float n[3] = {normal.x, normal.y, normal.z};
    for (size_t i = 0; i < 4; ++i) {
      quad.corners[i] = {v[i].pos[0] * kPart * size.x, v[i].pos[1] * kPart * size.y, v[i].pos[2] * kPart * size.z};
      quad.uv[i] = Vec2(v[i].st[0] * kTexture, v[i].st[1] * kTexture);
      quad.colours[i][3] = 128;
      gfx::light_colour(rig, n, quad.colours[i].data());
      if (!Finite(quad.corners[i])) return std::nullopt;
    }
    if (!Finite(quad.out)) return std::nullopt;
    quad.material = MaterialOf(*thing.m_MaterialBlock->Materials[0].m_pMaterial, {}, false, false);
    return quad;
  }

private:
  const game::port::gfx::Context& Decode(const char* data) {
    const auto [found, added] = decoded_.try_emplace(data);
    if (added && !game::port::gfx::decode(data, file_.BytesFrom(data), found->second)) {
      log::Warn("SSX Tricky: {}: a model's packet can't be read", course_.id);
      found->second.batches.clear();
    }
    return found->second;
  }

  // `turned`: something may turn its pictures over one by one, by their numbers.
  u32 MaterialOf(const game::tMaterialRecord& record, Slides slides, bool sky, bool turned) {
    if (turned) slides.first = 0, slides.backwards = false;
    CourseMaterial material;
    const game::tTextureList* flip = record.TextureFlipList;
    material.texture = textures_.Find(flip && flip->Count > 0 ? flip->Textures[0] & 0xFFFF : record.Textures[0]);
    if (flip && flip->Count > 1 && (turned || slides.flips > 0.0f)) material.flipbook = FlipbookOf(*flip, slides);
    material.scroll = slides.scroll;
    // MATERIAL_SORTED goes by its distance, MATERIAL_BLENDED just after everything else; both are blended by their alpha.
    if ((record.Flags & (game::MATERIAL_SORTED | game::MATERIAL_BLENDED)) != 0) {
      material.blend = CourseBlend::Alpha;
      material.hides = (record.Flags & game::MATERIAL_SORTED) != 0;
    }
    material.alphaCutoff = 1.0f / 255.0f;
    material.clampU = material.clampV = sky;  // or its seams show
    return online::MaterialIndex(course_, material);
  }

  i32 FlipbookOf(const game::tTextureList& flip, const Slides& slides) {
    constexpr int kMost = 256;
    const int count = std::min(flip.Count, kMost), first = std::clamp(slides.first, 0, count - 1);
    online::CourseFlipbook book{.perSecond = slides.flips};
    for (int i = 0; i < count; ++i) {
      const i32 texture = textures_.Find(flip.Textures[(slides.backwards ? first + count - i : first + i) % count] & 0xFFFF);
      if (texture < 0) return -1;
      book.textures.push_back(texture);
    }
    const auto same = std::find_if(course_.flipbooks.begin(), course_.flipbooks.end(), [&](const online::CourseFlipbook& b) { return b.perSecond == book.perSecond && b.textures == book.textures; });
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
    mesh.parts.push_back({material, static_cast<u32>(firstIndex), static_cast<u32>(mesh.indices.size() - firstIndex), online::PartCentre(mesh, firstVertex), spot.motion, spot.thing, spot.piece, look_});
  }

  const ResolvedCourse& file_;
  Textures& textures_;
  Course& course_;
  u8 look_ = 0;  // of what is being added
  std::map<const char*, game::port::gfx::Context> decoded_;
};

// --- People and flags ---

std::vector<games::common::ShapeImage> PicturesOf(const std::string& filesDir, const char* file) {
  std::vector<u8> bytes;
  std::vector<games::common::ShapeImage> pictures;
  if (!platform::ReadFile(platform::JoinPath(filesDir, file), bytes) || !games::common::ReadShapeFile(bytes, pictures)) log::Warn("SSX Tricky: {} can't be read", file);
  return pictures;
}

// The crowd's pictures (loadCrowdTextures): one that stands still, and people who each go through the game's own animations.
class Crowd {
public:
  Crowd(const std::string& filesDir, Course& course) : shapes_(PicturesOf(filesDir, "DATA/TEXTURES/CROWD.SSH")), pictures_(shapes_, false, course.textures), course_(course) {}

  u32 Still(u32 number) { return Person(pictures_.Find(static_cast<int>(number % game::NUM_CROWD_TEXTURES)), -1); }

  // Somebody of a box of them (cCrowdBoxNode).
  u32 Cheering(u32 box, size_t block) {
    const size_t set = box % kSets;
    if (books_[set].empty()) Fill(set);
    return Person(-1, books_[set][block]);
  }

private:
  static constexpr size_t kSets = 4;        // boxes that differ
  static constexpr int kPictures = 512;     // 43 seconds, before they start over
  static constexpr float kPerSecond = 12.0f;  // every fifth of the game's ticks

  void Fill(size_t set) {
    constexpr int kExcitement = 5;  // of 7: what somebody riding by makes of them
    game::cCrowdBox box(static_cast<unsigned>(set), kExcitement);
    std::array<online::CourseFlipbook, game::MAX_CROWD_BLOCKS> own;
    for (int i = 0; i < kPictures; ++i, box.updateMaterials()) {
      for (size_t b = 0; b < own.size(); ++b) own[b].textures.push_back(pictures_.Find(box.Materials[b]));
    }
    for (online::CourseFlipbook& book : own) {
      book.perSecond = kPerSecond;
      const bool whole = std::all_of(book.textures.begin(), book.textures.end(), [](i32 t) { return t >= 0; });
      books_[set].push_back(whole ? static_cast<i32>(course_.flipbooks.size()) : -1);
      if (whole) course_.flipbooks.push_back(std::move(book));
    }
  }
  u32 Person(i32 texture, i32 book) {
    CourseMaterial material{.texture = texture};
    material.flipbook = book;
    material.blend = CourseBlend::Alpha;  // MATERIAL_BLENDED
    material.alphaCutoff = 1.0f / 255.0f;
    return online::MaterialIndex(course_, material);
  }

  std::vector<games::common::ShapeImage> shapes_;
  Textures pictures_;
  Course& course_;
  std::array<std::vector<i32>, kSets> books_;  // each block's
};

// The film that runs on a course's screens (cMovieNode), as a flipbook: read once something shows it.
class Film {
public:
  Film(std::string filesDir, std::string name, Course& course) : filesDir_(std::move(filesDir)), name_(std::move(name)), course_(course) {}

  std::optional<u32> Material() {
    if (!read_) Read();
    return material_;
  }

private:
  void Read() {
    read_ = true;
    std::vector<Image> pictures = name_.empty() ? std::vector<Image>{{.width = 1, .height = 1, .rgba = {0, 0, 0, 255}}} : ReadFilm(filesDir_, name_);
    if (pictures.empty()) return log::Warn("SSX Tricky: {}'s film can't be read", course_.id);
    online::CourseFlipbook book{.perSecond = kFilmPerSecond};
    for (Image& picture : pictures) {
      book.textures.push_back(static_cast<i32>(course_.textures.size()));
      course_.textures.push_back(std::move(picture));
    }
    CourseMaterial material{.texture = book.textures[0], .flipbook = static_cast<i32>(course_.flipbooks.size())};
    material.blend = CourseBlend::Alpha, material.hides = true;
    material.alphaCutoff = 1.0f / 255.0f;
    course_.flipbooks.push_back(std::move(book));
    material_ = online::MaterialIndex(course_, material);
  }

  std::string filesDir_, name_;
  Course& course_;
  bool read_ = false;
  std::optional<u32> material_;
};

// cFlagNode, from the time alone: `quad` as the flag hangs.
void AddFlag(const game::tMakeFlagData& data, const t4Matrix& transform, const Quad& quad, u32 number, Course& course) {
  const Split at(transform);
  const auto sane = [](float v) { return std::isfinite(v) && std::abs(v) < 1e4f; };
  if (!at.good || !sane(data.WaveSpeed) || !sane(data.WaveHeight)) return;
  // Its waves run over eight columns as if there were a ninth.
  constexpr float kColumns = static_cast<float>(game::GRID_COLUMNS - 1) / static_cast<float>(game::GRID_COLUMNS);
  const float speed = data.WaveSpeed == -60.0f ? 0.5f + 1.5f * OwnPart(number + 2) : data.WaveSpeed;
  const float height = data.WaveHeight == -1.0f ? (5.0f + 45.0f * OwnPart(number + 1)) / 60.0f : data.WaveHeight;
  online::CourseCloth cloth{.material = quad.material, .place = at.place, .uv = quad.uv, .colours = quad.colours};
  for (size_t i = 0; i < 4; ++i) cloth.corners[i] = at.Rest(quad.corners[i]) * kMetres;
  cloth.firstHeld = data.Type == 0, cloth.lastHeld = !cloth.firstHeld;
  cloth.waves[0] = {speed, height * online::Length(at.rest[0]) * kMetres * kColumns, kColumns, OwnPart(number)};
  cloth.sideways = true;
  cloth.leastWind = 1.0f;
  course.cloths.push_back(cloth);
}

// --- What is solid ---

class Solids {
public:
  Solids(const ResolvedCourse& file, Course& course) : data_(file.Data()), course_(course) {}

  // `number`: which instance it is. `sets`: riders set something off by it. `pushes`: it can push whoever is in it, which the game
  // asks of its shape alone (cControllerNode::intersectInstance).
  void Add(const game::tInstanceRecord& thing, int number, bool sets, bool pushes, const std::vector<Spot>& spots) {
    const game::tInstanceScripts& about = *thing.Scripts;
    const int flags = static_cast<int>(static_cast<u32>(thing.m_iFlags) >> game::INST_START_SHIFT);
    const bool hits = (flags & game::INST_CAN_BE_HIT) != 0 && about.SurfaceType != game::eST_NoCollision;
    if (!hits && !pushes) return;
    const bool ridden = hits && about.SurfaceType != game::eST_Undefined;
    const bool passes = !ridden && (!hits || (flags & game::INST_SOLID) == 0);
    // What nobody bumps into only matters if something comes of it, even if that is only a sound.
    if (passes && !sets && !pushes && (!thing.Audio || !thing.Audio->Data || thing.Audio->Data->CollisionTrigger == 0)) return;
    const game::tModelRecord& model = *thing.m_Model;
    const game::tModelMesh* mesh = model.m_Meshes;
    int which = 0;  // the shapes are those of the meshes that are drawn, one after another
    for (size_t i = 0; i < spots.size(); ++i, ++mesh) {
      if (!mesh->MeshLodHi) continue;
      const Split at(spots[i].place);
      const i32 shape = at.good ? ShapeOf(about, *mesh->MeshLodHi, which, at) : -1;
      ++which;
      if (shape < 0) continue;
      course_.solids.push_back({.shape = static_cast<u32>(shape), .place = online::Combine(at.place, spots[i].stands), .motion = spots[i].motion, .ridden = ridden, .landing = RidersTurnTo(about.SurfaceType), .slide = IsSlide(about.SurfaceType), .kind = KindOf(about.SurfaceType),
                                .bounce = std::isfinite(about.Elasticity) ? std::clamp(about.Elasticity, 0.0f, 1.0f) : 0.0f,
                                .thing = spots[i].thing, .loose = spots[i].thing >= 0, .piece = spots[i].piece, .passes = passes, .known = number});
    }
  }

private:
  using Key = std::pair<const void*, std::array<i32, 10>>;  // which shape, its size to a thousandth and whether it has two sides

  i32 ShapeOf(const game::tInstanceScripts& about, const game::tPS2Mesh& drawn, int number, const Split& at) {
    const game::tPolyModelMesh* faces = nullptr;
    game::bxSphereTree* balls = nullptr;
    const void* own = &drawn;
    if (about.Method == game::kIntersect_Meshes) {
      const game::tPolyModelMeshList& list = data_.PolyModelMeshes[about.ModelIndex];
      if (number >= list.Count) return -1;
      own = faces = &list.Meshes[number];
    } else if (about.Method == game::kIntersect_SphereTrees) {
      const game::tSphereTreeList& list = data_.SphereTrees[about.ModelIndex];
      if (number >= list.Count) return -1;
      own = balls = &list.Trees[number];
    } else if (about.Method != game::kIntersect_Boxes) {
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
    shape.bothSides = bothSides, shape.frontOnly = shape.byRails = true;  // cBoarder::checkObjectCollisions
    if (faces) Faces(*faces, at, shape);
    else if (balls) Balls(*balls, at, shape);
    else Corners(ToVec3(drawn.BBoxMin), ToVec3(drawn.BBoxMax), at, shape);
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

  const game::cCourseData& data_;
  Course& course_;
  std::map<Key, i32> shapes_;
};

// --- Rails ---

online::CoursePath PathOf(const game::tResolveFile& file, const game::tSplineRecord& spline) {
  online::CoursePath path;
  const game::cSplineSegment* segment = spline.mpStartSegment;
  for (int k = 0; segment && k < file.NumSplineSegments; ++k, segment = segment->mpNext) {  // so that a ring ends too
    online::CoursePath::Piece piece;
    const t4Vector& across = static_cast<const t4Vector&>(segment->mInv);
    const float along[4] = {across.Vector.X, across.Vector.Y, across.Vector.Z, across.Vector.W};  // of the distance / 100: metres
    for (size_t c = 0; c < 4; ++c) {
      piece.c[c] = ToVec3(segment->mBasisMat.Rows[c]) * kMetres;
      piece.along[c] = along[c];
    }
    piece.start = path.length;
    piece.length = segment->mLength * kMetres;
    if (!(piece.length > 0.0f && piece.length < 1e5f) || !Finite(piece.c[0]) || !Finite(piece.c[1]) || !Finite(piece.c[2]) || !Finite(piece.c[3])) break;
    path.length += piece.length;
    path.pieces.push_back(piece);
    if (segment->mpNext == spline.mpStartSegment) break;
  }
  return path;
}

void AddRails(const game::tResolveFile& file, const CourseScripts& scripts, Course& course) {
  for (int i = 0; i < file.NumSplines; ++i) {
    const game::tSplineRecord& spline = file.Splines[i];
    if (spline.isHidden() || spline.m_eSurfaceType == game::eST_Undefined) continue;
    const bool on = !scripts.RailOff(i);
    if (!on && !scripts.RailSwitches(i)) continue;
    online::CoursePath path = PathOf(file, spline);
    if (path.pieces.empty()) continue;
    course.paths.push_back(std::move(path));
    course.rails.push_back({.path = static_cast<i32>(course.paths.size() - 1), .kind = KindOf(spline.m_eSurfaceType), .known = i, .on = on});
  }
}

// What goes along a way of its own hangs on a wire (cSplineCursor::draw).
void AddWires(const game::tResolveFile& file, const CourseScripts& scripts, Course& course) {
  for (const auto& [spline, colour] : scripts.Wires()) {
    if (spline < 0 || static_cast<size_t>(spline) >= static_cast<size_t>(std::max(file.NumSplines, 0))) continue;
    online::CoursePath path = PathOf(file, file.Splines[spline]);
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

void AddLights(const game::tResolveFile& file, const CourseLampMap& lists, int venue, Course& course) {
  // m: a lamp of the game's never ends, but only what its lists have reaches a place. Without them it has to end somewhere.
  const bool listed = lists.size > 0.0f;
  const float kFurthest = listed ? 9999.0f : 50.0f, kFades = listed ? 1.0f : 0.75f;
  std::vector<i32> lampOf(static_cast<size_t>(std::max(file.NumLights, 0)), -1);  // which lamp each of the lights is
  online::CourseRiderLight light;
  light.sun = {}, light.sun.terms = {};
  light.rim = 0.0f, light.strongestOnly = true;  // getLightsAt: the three strongest, and no edges that glow
  constexpr float kFull = online::kLightOne / 255.0f;  // 1 is a picture as it is, which this engine has at twice that
  // cBoarderRender::updateLights: each course has its own tint for what is around riders, and makes all their light brighter.
  game::cWorldConf all;
  all.initConfigs();
  Vec3 tint, around, steady;
  float amount = 0.0f, bright = 1.0f;
  if (venue >= 0 && venue < game::cWorldConf::kNumConfigs) {
    const auto& conf = all.Configs[venue];
    tint = {conf.RiderTint.R, conf.RiderTint.G, conf.RiderTint.B}, amount = conf.RiderTintAmount, bright = conf.RiderBrightness;
  }
  bool lit = false;
  for (int i = 0; i < file.NumLights; ++i) {
    const game::tLightRecord& l = file.Lights[i];
    const Vec3 colour = ToVec3(l.Colour), direction = ToVec3(l.m_fvDirection), place = ToVec3(l.m_fvWorldPos) * kMetres;
    if (!Finite(colour) || !Finite(direction) || !Finite(place) || !(online::Length(colour) < 1e4f)) continue;
    const bool tints = (l.m_iFlags & game::LIGHT_TINTS_OTHERS) != 0;
    if (tints && l.m_eLightType != game::eNEWLight_Point && l.m_eLightType != game::eNEWLight_Spot) continue;  // only these are asked
    if (l.m_eLightType == game::eNEWLight_Ambient) {
      Vec3& to = (l.m_iFlags & game::LIGHT_NOT_TINTED) ? steady : around;
      to = to + colour;
      lit = true;
    } else if (l.m_eLightType == game::eNEWLight_Directional) {
      online::LightAround::Beam next{online::Normalised(direction * -1.0f), colour * (bright * kFull)};
      const auto sum = [](Vec3 c) { return std::abs(c.x + c.y + c.z); };
      for (online::LightAround::Beam& b : light.beams) {
        if (sum(next.colour) > sum(b.colour)) std::swap(next, b);
      }
      lit = true;
    } else {
      online::CourseLamp lamp{.place = place, .colour = tints ? colour : colour * (bright * kFull), .reach = kFurthest, .fadesFrom = kFurthest * kFades, .falloff = static_cast<u8>(std::clamp(l.DecayRate, 0, 3)), .tints = tints, .tinted = (l.m_iFlags & game::LIGHT_NOT_TINTED) == 0};
      if (l.m_eLightType == game::eNEWLight_Spot) {
        lamp.direction = online::Normalised(direction);
        lamp.inner = lamp.outer = std::isfinite(l.SpotCosine) ? std::clamp(l.SpotCosine, -1.0f, 1.0f) : -1.0f;
        lamp.narrowing = static_cast<u8>(std::isfinite(l.SpotFalloff) ? std::clamp(l.SpotFalloff, 0.0f, 64.0f) : 0.0f);
      }
      lampOf[static_cast<size_t>(i)] = static_cast<i32>(course.lamps.size());
      course.lamps.push_back(lamp);
    }
  }
  if (listed) {
    course.lampMap = {.corner = lists.corner, .size = lists.size, .across = lists.across, .down = lists.down};
    for (size_t square = 0; square + 1 < lists.first.size(); ++square) {
      course.lampMap.first.push_back(static_cast<u32>(course.lampMap.lamps.size()));
      for (u32 k = lists.first[square]; k < lists.first[square + 1]; ++k) {
        if (const i32 lamp = lampOf[lists.lamps[k]]; lamp >= 0) course.lampMap.lamps.push_back(static_cast<u32>(lamp));
      }
    }
    course.lampMap.first.push_back(static_cast<u32>(course.lampMap.lamps.size()));
  }
  if (!lit) return;
  // The lamps that colour the rest come before the course's own tint, which stays as it is.
  light.sun.terms[0] = light.sun.terms[0] + around * ((1.0f - amount) * bright * kFull);
  light.steady = (steady * (1.0f - amount) + tint * amount) * (bright * kFull);
  light.shade = light.inside = light.sun;  // the game doesn't tell them apart
  course.riderLight.values.push_back(light);
}

// A quarter of the picture that glows and the sun are drawn with (FXTEX_LENS).
struct LensPart {
  Vec2 from, to;
};
constexpr LensPart kSmallGlow{{0.0f, 0.0f}, {0.5f, 0.5f}}, kWideGlow{{0.5f, 0.0f}, {1.0f, 0.5f}}, kStreaks{{0.0f, 0.5f}, {0.5f, 1.0f}};

// What some lamps glow with (cLensFXObjNode::placeHalos): two pictures that stay upright and one that turns.
void AddHalos(const game::tResolveFile& file, int venue, i32 lens, Course& course) {
  game::cWorldConf all;
  all.initConfigs();
  if (lens < 0 || venue < 0 || venue >= game::cWorldConf::kNumConfigs) return;
  const game::cCourseConf& conf = all.Configs[venue];
  for (int i = 0; i < file.NumLights; ++i) {
    const game::tLightRecord& l = file.Lights[i];
    float radius = 0.0f, before = 0.0f;  // m
    switch (l.m_iFlags & game::LIGHT_ANY_HALO) {
      case game::LIGHT_SMALL_HALO: radius = 1.0073963f, before = 3.0f; break;
      case game::LIGHT_MEDIUM_HALO: radius = 2.0007841f, before = 5.0f; break;
      case game::LIGHT_LARGE_HALO: radius = 5.0f, before = 8.0f; break;
      default: continue;
    }
    const Vec3 place = ToVec3(l.m_fvWorldPos) * kMetres, colour = online::Normalised(ToVec3(l.Colour) * l.ColourScale);
    if (!Finite(place) || !Finite(colour)) continue;
    online::CourseHalo halo{.texture = lens, .place = place, .radius = radius, .colour = colour, .strength = conf.HaloAlphas[0], .glare = true, .uvFrom = kSmallGlow.from, .uvTo = kSmallGlow.to,
                            .upright = true, .before = before, .furthest = conf.HaloDistance * kMetres,
                            .most = 10 * 3};  // ten lamps (MAX_LENS_HALOS) with three pictures each
    course.halos.push_back(halo);
    halo.radius = radius * conf.HaloSize, halo.grows = radius * 1.0095813f, halo.strength = conf.HaloAlphas[1], halo.uvFrom = kWideGlow.from, halo.uvTo = kWideGlow.to;
    course.halos.push_back(halo);
    halo.radius = radius * conf.TurnedHaloSize, halo.grows = radius * 1.2522545f, halo.strength = conf.HaloAlphas[2], halo.uvFrom = kStreaks.from, halo.uvTo = kStreaks.to, halo.upright = false;
    course.halos.push_back(halo);
  }
}

// cLensFXObjNode::placeSun's kSunRays.
constexpr online::CourseSunRay kSunRays[] = {
    {0.0f, 0.285714f}, {0.261799f, 0.47619f}, {0.453786f, 0.761905f}, {0.541052f, 0.571429f}, {0.698132f, 0.285714f}, {0.959931f, 0.428571f}, {1.169371f, 0.523809f}, {1.343903f, 0.809524f},
    {1.413717f, 0.714286f}, {1.518436f, 0.380952f}, {1.745329f, 0.809524f}, {1.815142f, 0.666667f}, {1.937315f, 0.857143f}, {1.989675f, 0.238095f}, {2.268928f, 0.428571f}, {2.478367f, 0.714286f},
    {2.583087f, 0.809524f}, {2.6529f, 0.571429f}, {2.80998f, 0.285714f}, {3.071779f, 0.190476f}, {3.368485f, 0.333333f}, {3.612831f, 0.714286f}, {3.717551f, 0.619048f}, {3.857177f, 0.714286f},
    {3.961897f, 0.238095f}, {4.24115f, 0.428571f}, {4.450589f, 0.333333f}, {4.694935f, 0.714286f}, {4.799655f, 0.428571f}, {5.009095f, 0.666667f}, {5.131268f, 0.47619f}, {5.323254f, 0.761905f},
    {5.410521f, 0.523809f}, {5.585053f, 0.190476f}, {5.881759f, 0.761905f}, {5.969026f, 0.523809f}, {6.143559f, 0.619048f}};

// What the game's code itself says about each course (cWorldConf). `lens`: the glows' picture; `flake`: the snow's
// (FXTEX_STR2). -1 for one that isn't there.
void AddWeather(int venue, i32 lens, i32 flake, Course& course) {
  game::cWorldConf all;
  all.initConfigs();
  if (venue < 0 || venue >= game::cWorldConf::kNumConfigs) return;
  const game::cCourseConf& conf = all.Configs[venue];
  const auto three = [](int r, int g, int b) { return Vec3{static_cast<float>(r), static_cast<float>(g), static_cast<float>(b)} * (1.0f / 255.0f); };
  if (conf.SunEnabled && lens >= 0) {
    constexpr float kDegrees = 0.0174532925f;
    const float heading = conf.SunHeading * kDegrees, pitch = conf.SunPitch * kDegrees;
    online::CourseSun sun{.texture = lens, .direction = {ssx::same::Cos(heading) * ssx::same::Cos(pitch), ssx::same::Sin(heading) * ssx::same::Cos(pitch), ssx::same::Sin(pitch)},
                          .colour = three(conf.SunRed, conf.SunGreen, conf.SunBlue), .strength = conf.SunAlpha, .size = conf.SunSize / conf.SunDistance,
                          .uvFrom = kWideGlow.from, .uvTo = kWideGlow.to, .zooms = true, .rayTexture = static_cast<i32>(course.textures.size()),
                          // The game gives them as 128 at the most, and without a picture that is half of what there is.
                          .rayColour = three(conf.RayRed, conf.RayGreen, conf.RayBlue) * (128.0f / 255.0f), .rayStrength = conf.RayAlpha};
    course.textures.push_back({.width = 1, .height = 1, .rgba = {255, 255, 255, 255}});
    course.sunRays.assign(std::begin(kSunRays), std::end(kSunRays));
    course.sun.values.push_back(sun);
  }
  // cSnowFallMan's, for which the game also decides by chance how much there is, from 0.05 to 0.2 flakes a cubic metre, and,
  // on one of its courses, whether it falls at all. Here everybody sees it for themselves, however many ride.
  std::random_device chance;
  if (flake >= 0 && conf.SnowChance > 0.0f && std::uniform_real_distribution<float>()(chance) < conf.SnowChance) {
    constexpr float kReach = 7 * 3.5f, kEach = 0.125f;  // m; flakes a cubic metre
    course.flake = flake;
    course.snowfall.values.push_back({.flakes = kEach * 8.0f * kReach * kReach * kReach, .flakeSize = 0.06f, .flakeStrength = 0.1875f, .fall = 3.0f, .reach = kReach, .glows = true});
  }
  const int* colour = all.Configs[venue].ScreenColour;
  online::CourseFog clear;  // no haze: only what is behind the sky, which leaves a hole at the top
  clear.colour = Vec3{static_cast<float>(colour[0]), static_cast<float>(colour[1]), static_cast<float>(colour[2])} * (1.0f / 255.0f);
  course.fog.values.push_back(clear);
}

// Its first model, around the eye.
void AddSky(const CourseFiles& files, Course& course) {
  if (!files.hasSky || files.sky.File().NumModels <= 0) return;
  constexpr u8 kSkyLight = 255;  // the game's ambient light for it, twice full (object/objnodes.cpp)
  Textures textures(files.skyTextures, false, course.textures);
  const game::tModelRecord& model = *static_cast<const game::tModelRecord*>(files.sky.File().ModelPointers[0].get());
  Models(files.sky, textures, course).Add(model, *model.m_MaterialBlock, StillSpots(model, t4Matrix::Identity), {}, nullptr, kSkyLight, true, course.sky);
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
      case game::PE_ResetZoneStart: mark.kind = Kind::ResetFrom; break;
      case game::PE_ResetZoneEnd: mark.kind = Kind::ResetTo; break;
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
  // cBoarder's: only one course has the event for it, and is ridden round three times.
  for (int i = 0; i < paths.NumTrackPaths && route.laps.rounds == 0; ++i) {
    game::cEventPath& path = paths.TrackPaths[i];
    if (const game::tPathEventNode* event = path.findEvent(game::PE_Lap)) {
      route.laps = {.rounds = 3, .line = (path.BaseDistanceLeft - event->ParamStart) * kMetres, .length = paths.getMainPath()->BaseDistanceLeft * kMetres};
    }
  }
  for (int i = 0; i < paths.NumAIPaths; ++i) {
    const game::cAIPath& path = paths.AIPaths[i];
    online::RouteLine& line = route.lines.emplace_back(LineOf(path));
    line.resets = path.IsResetPath != 0;
    line.worth = std::clamp(static_cast<float>(path.PathAttributes) / 100.0f, 0.0f, 1.0f);
  }
  for (int i = 0; i < 6; ++i) {
    game::cAIPath* path = paths.getStartPath(i);
    if (!path) continue;
    const Vec3 heading = ToVec3(path->getPathHeading(0.0f)), level{heading.x, heading.y, 0.0f};
    if (!Finite(level) || !(online::Length(level) > 0.01f)) continue;
    // Pipedream, which the game rides alone, has six at two places of its gate for three.
    const Vec3 place = ToVec3(path->getStart()) * kMetres;
    if (std::any_of(course.starts.begin(), course.starts.end(), [&](const online::Course::Start& s) { return online::Length(s.place - place) < 0.5f; })) continue;
    course.starts.push_back({place, online::Normalised(level)});
  }
  if (course.starts.size() == 2) {
    const online::Course::Start first = course.starts[0];
    course.starts.push_back({first.place + (first.place - course.starts[1].place), first.direction});
  }
  if (online::ValidRoute(route)) course.route = std::move(route);
  else log::Warn("SSX Tricky: {} has a broken way down", course.id);
}

// --- What is seen of a course ---

struct Scenery {
  std::unique_ptr<CourseScripts> scripts;
  std::unique_ptr<Textures> textures;
  std::unique_ptr<Models> models;  // these three point into the files and the course
  std::vector<LifeThing> things;   // those that change
  std::vector<std::vector<Spot>> spots;
  i32 screen = -1;  // what StageThings::screen shows, in Course::textures: the first picture of it
};

// For the place of the game's menus.
struct StageThings {
  std::vector<int> changing;  // the instances there that change by the game's own hand, -1 for none
  int screen = -1;            // which of them shows `film`
  std::string film;           // nothing: it stays black
};

// Its ground and its things. `film`: what runs on its screens.
void AddScenery(CourseFiles& files, const std::string& filmName, bool points, const StageThings* stage, Course& out, Scenery& scenery) {
  const game::tResolveFile& file = files.course.File();

  scenery.textures = std::make_unique<Textures>(files.textures, false, out.textures);
  Textures& textures = *scenery.textures;
  Textures lightMaps(files.lightMaps, true, out.lightMaps);
  for (int i = 0; i < file.NumPatches; ++i) AddPatch(file.Patches[i], i, points, textures, lightMaps, out);
  scenery.scripts = std::make_unique<CourseScripts>(files.course.Data(), files.course.Scripts(), points, stage ? "FEStartScript" : "",
                                                    [&](int i) { return !points && !stage && files.OnlyInShowoffs(i); });
  const CourseScripts& scripts = *scenery.scripts;
  // What scripts change by themselves, or a stage by name.
  const auto changes = [&](int i) { return scripts.Of(i).changes || (stage && std::find(stage->changing.begin(), stage->changing.end(), i) != stage->changing.end()); };
  std::vector<std::vector<Spot>>& spots = scenery.spots;
  spots.resize(static_cast<size_t>(file.NumInstances));
  std::vector<LifeThing>& things = scenery.things;
  for (int i = 0; i < file.NumInstances; ++i) {
    const game::tInstanceRecord& thing = file.Instances[i];
    const CourseScripts::Thing& driven = scripts.Of(i);
    if (driven.gone) continue;
    std::optional<std::vector<Spot>> moving;
    if (changes(i)) {
      const bool shown = ((static_cast<u32>(thing.m_iFlags) >> game::INST_START_SHIFT) & game::INST_VISIBLE) != 0;
      things.push_back({.instance = i, .thing = out.things.size()});
      spots[static_cast<size_t>(i)] = ThingSpots(StillSpots(*thing.m_Model, thing.m_fmTransform), shown, out);
      continue;
    }
    if (driven.animates) moving = MovingSpots(*thing.m_Model, thing.m_fmTransform, MotionOf(*driven.animates, *thing.m_Model, static_cast<u32>(i)), out);
    spots[static_cast<size_t>(i)] = moving ? std::move(*moving) : StillSpots(*thing.m_Model, thing.m_fmTransform);
  }
  scenery.models = std::make_unique<Models>(files.course, textures, out);
  Models& models = *scenery.models;
  Crowd crowd(files.filesDir, out);
  Film film(files.filesDir, stage ? stage->film : filmName, out);
  Solids solids(files.course, out);
  constexpr u8 kAsItIs = 128;  // cFE3DMovieGeometry::render lights every film the same
  for (int i = 0; i < file.NumInstances; ++i) {
    const game::tInstanceRecord& thing = file.Instances[i];
    const CourseScripts::Thing& driven = scripts.Of(i);
    if (driven.gone) continue;
    const u32 number = static_cast<u32>(i);
    const std::optional<Quad> flag = driven.waves && !changes(i) ? models.QuadOf(thing, true) : std::nullopt;
    std::function<std::optional<u32>(int)> people;
    const auto screen = [&film](int) { return film.Material(); };
    const bool plays = stage && stage->screen == i && film.Material();
    if (plays) scenery.screen = out.materials[*film.Material()].texture;
    if ((driven.film && !changes(i)) || plays) {
      people = screen;
    } else if (driven.crowd) {
      const int rows = std::clamp(driven.crowd->NumRows, 0, static_cast<int>(game::MAX_CROWD_BLOCKS)), columns = std::clamp(driven.crowd->NumColumns, 0, static_cast<int>(game::MAX_CROWD_BLOCKS));
      const int blocks = std::min(rows * columns, static_cast<int>(game::MAX_CROWD_BLOCKS));
      people = [&crowd, number, blocks](int block) { return block < blocks ? std::optional(crowd.Cheering(number, static_cast<size_t>(block))) : std::nullopt; };
    } else if ((thing.m_Model->Flags & game::MODEL_CROWD) != 0) {
      people = [&crowd, number](int block) { return std::optional(crowd.Still(static_cast<u32>(OwnPart(number * 31 + static_cast<u32>(block)) * 65535.0f))); };
    }
    if (flag) {
      AddFlag(*driven.waves, thing.m_fmTransform, *flag, number, out);
    } else if (changes(i) || ((static_cast<u32>(thing.m_iFlags) >> game::INST_START_SHIFT) & game::INST_VISIBLE) != 0) {
      const bool asItIs = plays || (scripts.Of(i).along && !scripts.Of(i).animates);  // cSplinePathNode::render has no light for those
      models.Add(*thing.m_Model, *thing.m_MaterialBlock, spots[static_cast<size_t>(i)], SlidesOf(scripts.Of(i), static_cast<u32>(i)), asItIs ? nullptr : thing.LightMats, asItIs ? kAsItIs : 0, false, out.world, changes(i) && driven.crowd ? std::function<std::optional<u32>(int)>() : people);
      // What it is drawn with instead, from the moment its script says so.
      const auto also = [&](game::tNodeLook look, const std::function<std::optional<u32>(int)>& own) {
        models.Add(*thing.m_Model, *thing.m_MaterialBlock, spots[static_cast<size_t>(i)], {}, thing.LightMats, 0, false, out.world, own, look);
      };
      if (driven.changes && driven.films) also(game::kLook_Movie, screen);
      if (driven.changes && driven.cheers) also(game::kLook_Crowd, driven.crowd ? people : [&crowd, number](int block) { return block < game::MAX_CROWD_BLOCKS ? std::optional(crowd.Cheering(number, static_cast<size_t>(block))) : std::nullopt; });
    }
    solids.Add(thing, i, scripts.Of(i).hit, scripts.Of(i).pushes, spots[static_cast<size_t>(i)]);
  }
}

// --- Content ---

class OnlineContent final : public online::Content {
public:
  explicit OnlineContent(std::string filesDir) : filesDir_(std::move(filesDir)) {}
  const char* GameId() const override { return "tricky"; }

  static Announcer AnnouncerOf(std::string_view id) {
    for (const games::tricky::EventCourse& c : games::tricky::EventCourses()) {
      if (id.starts_with(kCoursePrefix) && id.substr(kCoursePrefix.size()) == c.code) return {c.code, c.id};
    }
    return {};
  }
  size_t Players() const override { return online::kMostPlayersHere; }  // the whole course is there, wherever they are
  online::CourseFacts Facts(std::string_view id) const override {
    // By their numbers in the decomp's main/textids.h.
    struct Texts {
      const char* code;
      u32 location, difficulty, drop, length;
    };
    constexpr Texts kTexts[] = {{"gari", 0xF2, 0xEF, 0xF3, 0xF1}, {"snow", 0x20F, 0x20C, 0x210, 0x20E}, {"elysium", 0x2E, 0x2B, 0x2F, 0x2D}, {"mesa", 0x144, 0x141, 0x145, 0x143},
                                  {"merquer", 0x13E, 0x13B, 0x13F, 0x13D}, {"megaple", 0x227, 0x224, 0x228, 0x226}, {"aloha", 0x10, 0xD, 0x11, 0xF}, {"pipe", 0x1F4, 0x1F1, 0x1F5, 0x1F3},
                                  {"untrack", 0x244, 0x241, 0x245, 0x243}, {"alaska", 0xC98, 0xC96, 0xC97, 0xC94}};
    std::vector<u8> language;
    online::CourseFacts out;
    for (const Texts& t : kTexts) {
      if (!id.starts_with(kCoursePrefix) || id.substr(kCoursePrefix.size()) != t.code || !platform::ReadFile(platform::JoinPath(filesDir_, "DATA/LANG/AMERICAN.LOC"), language)) continue;
      const auto text = [&](u32 number) { return online::ea::Narrow(online::ea::LanguageText(language, number)); };
      out = {text(t.location), text(t.difficulty), text(t.drop), text(t.length)};
      out.level = online::ea::LevelOf(out.difficulty);
    }
    out.photo = PhotoOf(id);
    return out;
  }
  // The game has no picture of a course that isn't its emblem, but a film of each to choose it by, which begins with that. So it is
  // one of the film's, picked by eye.
  Image PhotoOf(std::string_view id) const {
    struct Film {
      const char *code, *name;
      size_t picture;
    };
    constexpr Film kFilms[] = {{"gari", "GARI", 108},      {"snow", "SNOW", 84},      {"elysium", "ELYSIUM", 168}, {"mesa", "MESA", 60},       {"merquer", "MERQUER", 48},
                               {"megaple", "MEGAPLE", 48}, {"aloha", "ALOHA", 96}, {"pipe", "PIPE", 48},        {"untrack", "UNTRACK", 84}, {"alaska", "ALASKA", 36}};
    for (const Film& f : kFilms) {
      if (!id.starts_with(kCoursePrefix) || id.substr(kCoursePrefix.size()) != f.code) continue;
      const std::vector<Image> film = ReadFilm(filesDir_, f.name);
      if (f.picture < film.size()) return Scaled(film[f.picture], film[f.picture].height * 4 / 3, film[f.picture].height);  // as the screen it fills
    }
    return {};
  }
  bool LoadCourse(std::string_view id, Course& out, std::string* error) const override { return LoadCourseFor(id, online::EventKind::Race, out, error); }

  // The game's own races and showoffs differ in their paths, and in some of the ground.
  bool LoadCourseFor(std::string_view id, online::EventKind kind, Course& out, std::string* error) const override {
    const std::string_view code = id.starts_with(kCoursePrefix) ? id.substr(kCoursePrefix.size()) : std::string_view();
    const auto& courses = games::tricky::EventCourses();
    const auto known = std::find_if(courses.begin(), courses.end(), [&](const games::tricky::EventCourse& c) { return code == c.code; });
    if (known == courses.end()) {
      if (error) *error = std::format("SSX Tricky has no course {}", id);
      return false;
    }
    const bool points = kind == online::EventKind::Slopestyle;
    const auto kept = std::make_shared<CourseFiles>();  // for as long as the course is there: what its things do reads them
    CourseFiles& files = *kept;
    if (!files.Load(filesDir_, code, points, error)) return false;
    files.venue = known->id;
    out = {};
    out.id = id;
    out.name = known->name;
    Scenery scenery;
    AddScenery(files, FilmOf(known->id), points, nullptr, out, scenery);
    const game::tResolveFile& file = files.course.File();
    const CourseScripts& scripts = *scenery.scripts;
    std::vector<LifeThing>& things = scenery.things;
    AddRails(file, scripts, out);
    AddWires(file, scripts, out);
    const auto effectShapes = PicturesOf(filesDir_, "DATA/TEXTURES/PARTICLE.SSH");
    Textures effectTextures(effectShapes, false, out.textures);
    const i32 lens = effectTextures.Find(EffectNamed(effectShapes, "lens"));
    AddLights(file, files.lightLists, known->id, out);
    AddHalos(file, known->id, lens, out);
    AddRoute(files.paths, out);
    AddWeather(known->id, lens, effectTextures.Find(EffectNamed(effectShapes, "str2")), out);
    out.look.shadow = kRiderShadow, out.look.ridersNearer = kRidersNearer;
    if (!out.starts.empty()) {
      out.start = out.starts[0].place, out.startDirection = out.starts[0].direction;
    } else {
      if (error) *error = std::format("{} has no start", id);
      return false;
    }
    AddSky(files, out);
    for (LifeThing& t : things) {
      const std::optional<Quad> quad = scripts.Of(t.instance).bends ? scenery.models->QuadOf(file.Instances[t.instance], scripts.Of(t.instance).flat) : std::nullopt;
      if (quad) t.bends = online::CourseSheet{.material = quad->material, .number = static_cast<u32>(t.thing), .uv = quad->uv, .colours = quad->colours}, t.corners = quad->corners, t.out = quad->out;
    }
    std::vector<i32> effects(std::size(game::kParticleTextures), -1);
    for (const int e : scripts.Effects()) {
      if (e < 0 || static_cast<size_t>(e) >= effects.size()) continue;
      effects[static_cast<size_t>(e)] = effectTextures.Find(EffectNamed(effectShapes, game::kParticleTextures[e]));
    }
    log::Debug("SSX Tricky: {}: {} patches, {} things of which {} change, {} solid shapes, {} rails, {} lamps, {} glows, {} motions, {} ways, {} lines, {} wires", out.id, file.NumPatches, file.NumInstances, things.size(),
               out.solidShapes.size(), out.rails.size(), out.lamps.size(), out.halos.size() / 3, out.motions.size(), out.route.ways.size(), out.route.lines.size(), out.cables.size());
    files.textures = {}, files.lightMaps = {}, files.skyTextures = {};  // in the course now
    out.details = MakeCourseDetails(kept, std::move(things), std::move(effects), scripts.WhenNear());
    return true;
  }

  bool LoadSky(std::string_view courseId, Course& out, std::string* error) const override {
    const std::string_view code = courseId.starts_with(kCoursePrefix) ? courseId.substr(kCoursePrefix.size()) : std::string_view();
    const auto& courses = games::tricky::EventCourses();
    const auto known = std::find_if(courses.begin(), courses.end(), [&](const games::tricky::EventCourse& c) { return code == c.code; });
    if (known == courses.end()) {
      if (error) *error = std::format("SSX Tricky has no course {}", courseId);
      return false;
    }
    CourseFiles files;
    if (!files.LoadSky(filesDir_, code, error)) return false;
    out = {};
    out.id = std::format("tricky/sky/{}", code), out.name = known->name;
    AddSky(files, out);
    const auto effectShapes = PicturesOf(filesDir_, "DATA/TEXTURES/PARTICLE.SSH");
    AddWeather(known->id, Textures(effectShapes, false, out.textures).Find(EffectNamed(effectShapes, "lens")), -1, out);
    if (out.sky.parts.empty()) {
      if (error) *error = std::format("{} has no sky", courseId);
      return false;
    }
    return online::ValidCourse(out, error);
  }

  bool LoadCharacter(std::string_view id, std::string_view outfit, online::Character& out, std::string* error) const override {
    const std::string_view key = id.starts_with(kRiderPrefix) ? id.substr(kRiderPrefix.size()) : id.empty() ? std::string_view("mac") : std::string_view();
    out = {};
    out.id = OnlineRiderId(key);
    return LoadRider(filesDir_, key, outfit, out, error, nullptr, modOutfits_, modBoards_);
  }
  void SetModOutfits(std::vector<online::ModOutfit> outfits) override { modOutfits_ = std::move(outfits); }
  void SetModBoards(std::vector<online::ModBoard> boards) override { modBoards_ = std::move(boards); }
  bool CanPaint() const override { return true; }
  u8 PaintWhite() const override { return 128; }  // the most in any of the 319 textures of its riders
  bool LoadPainted(std::string_view id, std::string_view /*clothes*/, const std::map<std::string, Image>& paint, online::Character& out, std::vector<online::OutfitTexture>& textures, std::string* error) const override {
    const std::string_view key = id.starts_with(kRiderPrefix) ? id.substr(kRiderPrefix.size()) : std::string_view();
    out = {}, textures.clear();
    out.id = OnlineRiderId(key);
    const online::Painting painting{paint, textures};
    return LoadRider(filesDir_, key, {}, out, error, &painting);
  }
  std::vector<online::BoardType> BoardTypes() const override {
    std::vector<online::BoardType> types;
    for (const auto& [code, name] : kBoardTypes) types.push_back({std::string(kBoardPrefix) + code, name});
    return types;
  }
  bool LoadBoard(std::string_view typeId, const std::map<std::string, Image>& paint, online::Figure& out, std::vector<online::OutfitTexture>& textures, std::string* error) const override {
    out = {}, textures.clear();
    for (size_t kind = 0; kind < std::size(kBoardTypes); ++kind) {
      if (typeId.starts_with(kBoardPrefix) && typeId.substr(kBoardPrefix.size()) == kBoardTypes[kind].first) return tricky::LoadBoard(filesDir_, static_cast<int>(kind), {paint, textures, true}, out, error);
    }
    if (error) *error = std::format("SSX Tricky has no boards called {}", typeId);
    return false;
  }
  std::unique_ptr<online::Wardrobe> OpenWardrobe(std::string_view id, std::string_view outfit, std::string* error) const override {
    return tricky::OpenWardrobe(filesDir_, id.starts_with(kRiderPrefix) ? id.substr(kRiderPrefix.size()) : std::string_view(), outfit, error, modOutfits_, modBoards_, BoardGames());
  }
  std::vector<online::RidersBoards> Boards() const override {
    std::vector<online::RidersBoards> all = online::BoardsForOthers(EveryonesBoards(filesDir_), kBoardTypes);
    if (std::optional<online::RidersBoards> mods = online::ModBoardsForOthers(modBoards_, BoardTypes())) all.push_back(std::move(*mods));
    return all;
  }
  bool LoadRiderBoard(std::string_view id, online::Figure& out, std::string* error) const override {
    // Under somebody who takes it as they would another rider's of this game, or a mod's.
    const std::string text = std::format("@{}", id);
    std::string_view cut = text;
    const Outfit under{.other = online::CutOtherBoard(cut, kBoardTypes)};
    const std::optional<Outfit> there = Outfit::Read(under.Text());
    const online::OtherBoard& other = under.other;
    if (!other.guest.empty() || !there || there->other.None() || (!other.mod.empty() && std::none_of(modBoards_.begin(), modBoards_.end(), [&](const online::ModBoard& m) { return m.id == other.mod && m.type == other.type; }))) {
      if (error) *error = "there is no such board";
      return false;
    }
    online::Character rider;
    if (!LoadRider(filesDir_, "mac", under.Text(), rider, error, nullptr, {}, modBoards_)) return false;
    out = online::BoardOf(rider.figure);
    if (rider.anatomy.goofy) online::TurnBoard(out);
    return true;
  }
  std::unique_ptr<online::Standing> Stand(const online::Character& character, std::string* error) const override { return StandRider(filesDir_, character, error); }
  bool LoadWaitingRoom(std::string_view courseId, online::WaitingRoom& out, std::string* error) const override { return LoadVenueRing(filesDir_, courseId, out, error); }
  std::unique_ptr<online::RiderVoices> LoadVoices(std::span<const std::string> riders, std::string_view course, std::string* error) const override {
    return LoadRiderVoices(filesDir_, riders, AnnouncerOf(course), error);
  }
  bool HasDressingRoom() const override { return true; }
  std::unique_ptr<online::DressingRoom> LoadDressingRoom(std::string_view id, std::string* error) const override {
    return OpenDressingRoom(filesDir_, id.starts_with(kRiderPrefix) ? id.substr(kRiderPrefix.size()) : std::string_view(), error);
  }

private:
  std::string filesDir_;
  std::vector<online::ModOutfit> modOutfits_;
  std::vector<online::ModBoard> modBoards_;
};

}  // namespace

bool LoadStage(const std::string& filesDir, std::span<const char* const> named, Stage& out, std::string* error, const StageFilm& film) {
  const auto kept = std::make_shared<CourseFiles>();
  if (!kept->LoadStage(filesDir, error)) return false;
  out = {};
  out.course.id = "tricky/stage";
  auto& find = kept->course.Play().Resolver.RefMan;
  const game::tResolveFile& file = kept->course.File();
  StageThings stage;
  std::vector<int>& instances = stage.changing;
  for (const char* name : named) {
    const auto* thing = game::ps2_ptr_cast<const game::tInstanceRecord*>(find.findInstanceByHash(game::bxStringHash(name)));
    instances.push_back(thing ? static_cast<int>(thing - static_cast<const game::tInstanceRecord*>(file.Instances)) : -1);
    if (!thing) log::Warn("SSX Tricky: the menus' stage has no {}", name);
  }
  if (film.on < instances.size()) stage.screen = instances[film.on], stage.film = film.name;
  Scenery scenery;
  AddScenery(*kept, {}, false, &stage, out.course, scenery);
  out.screen = scenery.screen;
  out.course.ground.clear();  // nobody rides there
  out.course.solids.clear();
  out.course.solidShapes.clear();
  for (const int i : instances) {
    const auto at = std::find_if(scenery.things.begin(), scenery.things.end(), [&](const LifeThing& t) { return t.instance == i; });
    out.things.push_back(at == scenery.things.end() ? -1 : static_cast<i32>(at->thing));
    out.places.push_back(i < 0 ? Vec3{} : ToVec3(file.Instances[i].m_fmTransform.Rows[3]) * kMetres);
  }
  kept->textures = {}, kept->lightMaps = {};
  out.files = kept;
  return true;
}

std::string OnlineCourseId(std::string_view code) { return std::string(kCoursePrefix) + std::string(code); }

std::string OnlineRiderId(std::string_view key) { return std::string(kRiderPrefix) + std::string(key); }

std::unique_ptr<online::Content> MakeOnlineContent(std::string filesDir) { return std::make_unique<OnlineContent>(std::move(filesDir)); }

}  // namespace ssx::online::tricky
