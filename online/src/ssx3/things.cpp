#include "things.h"

#include "script_machine.h"
#include "solids.h"
#include "ssx/core/log.h"

#include "ai/rider.h"
#include "eamath.h"
#include "intersect/intersectinfo.h"
#include "luno/lunotable.h"
#include "object/effectmodifier.h"
#include "object/modifierblock.h"
#include "object/movenode.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace ssx::online::ssx3 {
namespace {

using online::Placement;
using online::Vec3;

constexpr float kMetres = 0.01f, kRadians = 3.14159265f / 180.0f, kTicksPerSecond = 60.0f;
constexpr u32 kNone = 0xFFFFFFFF;
constexpr u32 kMaxMeshes = 256, kMaxPieces = 4096;
constexpr u32 kPrograms = 6, kWhenHit = 2;

// An object's flags (tInstanceRecord): whether it starts out to be seen, is drawn where it stands or by its node, and can be
// met where it stands or where its node has it. The upper half says how all of that is to begin with.
constexpr int kSeen = 1, kStands = 2, kByNode = 4, kMet = 0x60;

// The functions that only ask something, by the game's numbers, and those that name an object somewhere else than first.
enum : u32 {
  kMakeAnimTeeter = 6, kRiderInTunnel = 74, kRail = 35, kAddRail = 48, kAddChild = 18, kAddParent = 17, kMeshAnim = 13, kMakeParticle = 16, kAddParticle = 25, kAddDynamicParticle = 26, kMission = 40, kIsGameMode = 43, kIsGameEvent = 108, kAddHalo = 97,
};

int Reset(int flags) { return (flags & static_cast<int>(0xFFFF0300)) | static_cast<int>(static_cast<u32>(flags) >> 16) | kStands; }

game::t4Matrix Matrix(const Bytes& d, size_t at) {
  game::t4Matrix m = game::t4Matrix::Identity;
  if (!d.Has(at, 64)) return m;
  const auto four = [&](size_t row, float w) {
    const Vec3 v = d.V3(at + row * 16);
    return game::t4Vector(v.x, v.y, v.z, w);
  };
  m.setXAxis(four(0, 0.0f)), m.setYAxis(four(1, 0.0f)), m.setZAxis(four(2, 0.0f)), m.setOffset(four(3, 1.0f));
  return m;
}

Vec3 Three(const game::t4Vector& v) { return {v.x, v.y, v.z}; }
Placement ToPlacement(const game::t4Matrix& m) { return {Three(m.getXAxis()), Three(m.getYAxis()), Three(m.getZAxis()), Three(m.getOffset()) * kMetres}; }
game::t3Vector ThreeOf(const Bytes& d, size_t at) {
  const Vec3 v = d.V3(at);
  return {v.x, v.y, v.z};
}

// Where its script file says what an object's programs are, or 0.
size_t ProgramsAt(const Bytes& d, u32 object) {
  const size_t headers = d.U32(0x1C), records = d.U32(0x40), ofObjects = d.U32(0x48), offsets = d.U32(0x50);
  if (d.U16(0) != 0x1000 || object >= d.U32(0x44) || !d.Has(ofObjects + size_t{object} * 2, 2)) return 0;
  const u32 record = d.U16(ofObjects + size_t{object} * 2);
  if (record >= d.U32(0x4C)) return 0;
  const size_t at = records + d.U32(offsets + size_t{record} * 4);
  const u32 own = d.Has(at, 12) ? d.U32(at + 8) : kNone;
  if (own == kNone) return 0;
  const size_t header = headers + size_t{own >> 8} * 24;
  return d.Has(header, 24) ? header : 0;
}

// Which of a function's arguments are objects that it does something to.
std::vector<u32> ObjectsOf(u32 function) {
  switch (function) {
    case kAddChild: case kAddParent: return {0, 1};
    case kMeshAnim: return {0, 13};
    case kMakeParticle: case kAddParticle: case kAddDynamicParticle: return {54};
    case 0: case 1: case 2: case 3: case 6: case 7: case 15: case 19: case 24: case 28: case 29: case 32: case 33: case 44: case 48: case 52: case 54:
    case 55: case 58: case 69: case 71: case 84: case 87: case 90: case kAddHalo: case 109: return {0};
    default: return {};
  }
}

}  // namespace

online::CourseEmitter EmitterFrom(const ScriptCall& call, const Placement& stands, const std::function<i32(i32)>& picture) {
  const auto turned = [&](u32 index) { return stands.Direction(Vec3{call.F(index), call.F(index + 1), call.F(index + 2)} * kMetres); };
  const auto colour = [&](u32 index, float alpha, float rest) {
    return std::array<float, 4>{call.F(index + 1, rest), call.F(index + 2, rest), call.F(index + 3, rest), call.F(index, alpha)};
  };
  online::CourseEmitter e;
  const i32 first = call.I(49, 16), pictures = std::clamp(call.I(52, 1), 1, 16);
  for (i32 i = 0; i < pictures; ++i) {
    const i32 texture = picture(first + i);
    if (texture >= 0) e.textures.push_back(texture);
  }
  if (e.textures.empty()) return e;
  e.texturesPerSecond = std::max(call.F(53, 20.0f), 0.0f);
  const i32 blend = call.I(50);
  e.blend = blend == 0 ? online::SpriteBlend::Add : blend == 2 ? online::SpriteBlend::Subtract : online::SpriteBlend::Alpha;
  e.count = static_cast<u32>(std::clamp(call.I(0, 1), 0, 1024));
  e.trail = static_cast<u32>(std::clamp(call.I(1), 1, 32));
  e.trailStep = call.F(8);
  e.pace = std::max(call.F(3, 1.0f), 0.01f);
  e.life = call.F(5);
  e.lifeRange = std::min(call.F(7), e.life);
  e.size = call.F(4, 4.0f) * kMetres;
  e.sizeRange = call.F(6) * kMetres;
  e.endSize = call.F(51) * kMetres;
  e.place = stands.Point(Vec3{call.F(9), call.F(10), call.F(11)} * kMetres);
  e.spread = {turned(12), turned(15)};
  e.velocity = turned(18);
  e.velocitySpread = {turned(21), turned(24), turned(27)};
  e.force = Vec3{call.F(30), call.F(31), call.F(32)} * kMetres;
  e.colour = colour(33, 1.0f, 0.0f);
  e.endColour = colour(37, 1.0f, 1.0f);
  e.colourSpread = {colour(41, 1.0f, 0.0f), colour(45, 1.0f, 0.0f)};
  return e;
}

// ---- What never changes

void SceneThings::AddScripts(u32 section, const std::vector<u8>& file) {
  fileOf_[section] = static_cast<u32>(files_.size());
  files_.push_back(file);
  const Bytes d(files_.back());
  constexpr size_t kMission = 84, kUpdate = 76;
  for (u32 i = 0; d.U16(0) == 0x1000 && i < d.U32(0x20) && d.Has(d.U32(0x24) + size_t{i} * kMission, kMission); ++i) {
    const int program = ProgramIn(fileOf_[section], d.U32(d.U32(0x24) + size_t{i} * kMission + kUpdate));
    if (program >= 0) missions_.push_back(program);
  }
}

// In programs_, or -1 for none.
int SceneThings::ProgramOf(u32 id, u32 which) {
  const auto file = fileOf_.find(id & 0xFF);
  if (file == fileOf_.end()) return -1;
  const Bytes d(files_[file->second]);
  const size_t header = ProgramsAt(d, id >> 8);
  return ProgramIn(file->second, header != 0 ? d.U32(header + size_t{which} * 4) : kNone);
}

int SceneThings::ProgramIn(u32 file, u32 program) {
  const Bytes d(files_[file]);
  if (program == kNone || (program >> 8) >= d.U32(0x38)) return -1;
  const auto [known, fresh] = programAt_.try_emplace(u64{file} << 32 | program, static_cast<int>(programs_.size()));
  if (fresh) programs_.push_back({file, d.U32(size_t{d.U32(0x3C)} + size_t{program >> 8} * 4)});
  return known->second;
}

std::array<int, 6> SceneThings::ProgramsOf(u32 id) {
  std::array<int, 6> all;
  for (u32 i = 0; i < kPrograms; ++i) all[i] = ProgramOf(id, i);
  return all;
}

void SceneThings::Choose(const SceneScripts& scripts) {
  std::unordered_map<u32, std::vector<u32>> names, carriers;  // what each one's programs name, and what may carry it
  std::unordered_map<u32, std::vector<i32>> effects;
  std::vector<u32> waiting;
  for (const auto& [section, file] : fileOf_) {
    const Bytes d(files_[file]);
    const u32 objects = d.Has(d.U32(0x48), size_t{d.U32(0x44)} * 2) ? d.U32(0x44) : 0;
    for (u32 i = 0; i < objects; ++i) {
      const u32 id = i << 8 | section;
      if (ProgramsAt(d, i) == 0) continue;
      const std::array<int, 6> programs = ProgramsOf(id);
      std::vector<u32>& named = names[id];
      bool needed = false;  // it moves a rail, or takes one away, is a tunnel's, or is there only in some events
      for (const int program : programs) {
        if (program < 0) continue;
        const Program& p = programs_[static_cast<size_t>(program)];
        ScanScript(Bytes(files_[p.file]), p.chunk, [&](u32 function, std::span<const ScriptArgument> arguments) {
          const auto argument = [&](u32 index, i32 standard) {
            for (const ScriptArgument& a : arguments) {
              if (a.index == index && a.value.kind != ScriptValue::Kind::Nil) return ScriptInt(a.value.number);
            }
            return standard;
          };
          needed |= function == kMakeAnimTeeter || function == kRiderInTunnel || function == kRail || function == kAddRail;
          // The course is read once for every event: what asks which one it is decides once it is known (fences that
          // close off a peak's other ways, for one).
          needed |= function == kIsGameMode || function == kIsGameEvent;
          for (const u32 index : ObjectsOf(function)) {
            const u32 other = static_cast<u32>(argument(index, -1));
            if (other == kNone || other == id) continue;
            named.push_back(other);
            if (function == kAddChild && index == 1) carriers[other].push_back(id);
            if (function == kAddParent && index == 1) named.push_back(other);
          }
          if (function == kMakeParticle || function == kAddParticle || function == kAddDynamicParticle) {
            for (i32 k = 0; k < std::clamp(argument(52, 1), 1, 16); ++k) effects[id].push_back(argument(49, 16) + k);
          }
          if (function == kAddHalo) effects[id].push_back(argument(1, 0) + kFirstHaloEffect);
          return ScriptValue{};
        });
      }
      if (programs[kWhenHit] >= 0 || needed) waiting.push_back(id);
    }
  }
  while (!waiting.empty()) {
    const u32 id = waiting.back();
    waiting.pop_back();
    const std::vector<ScriptCall>& calls = scripts.For(id);
    // What goes round on a cable, several at once, keeps to the course's clock.
    if (scripts.Gone(id) || std::any_of(calls.begin(), calls.end(), [](const ScriptCall& c) { return c.function == ScriptFunction::AddMultiSpline; })) continue;
    if (!chosen_.insert(id).second) continue;
    for (const auto* more : {&names, &carriers}) {
      if (const auto found = more->find(id); found != more->end()) waiting.insert(waiting.end(), found->second.begin(), found->second.end());
    }
    if (const auto found = effects.find(id); found != effects.end()) {
      for (const i32 effect : found->second) {
        if (effect >= 0 && static_cast<size_t>(effect) < kEffects) effects_.insert(effect);
      }
    }
  }
}

const SceneThings::Model* SceneThings::ModelOf(u32 id, const Bytes& d) {
  const auto [known, fresh] = models_.try_emplace(id);
  if (!fresh) return known->second.get();
  const u32 count = d.U32(0x4);
  const size_t hierarchy = d.U32(0x8);
  if (count == 0 || count > kMaxMeshes || !d.Has(hierarchy, size_t{count} * 16)) return nullptr;
  auto model = std::make_unique<Model>();
  model->nodes.resize(count), model->meshes.resize(count), model->matrices.resize(count);
  for (u32 i = 0; i < count; ++i) {
    const size_t node = hierarchy + size_t{i} * 16;
    const u32 parent = d.U32(node), mesh = d.U32(node + 4), curves = d.U32(node + 8), matrix = d.U32(node + 12);
    game::tMeshHeirarchyRecord& to = model->nodes[i];
    to.m_iParentID = parent < i ? static_cast<int>(parent) : -1;
    to.m_Mesh.m_pMesh = nullptr, to.m_MeshAnim.m_pAnim = nullptr;
    if (mesh != 0 && d.Has(mesh, 0x24)) {
      model->meshes[i] = {ThreeOf(d, mesh), ThreeOf(d, size_t{mesh} + 12)};
      to.m_Mesh.m_pMesh = &model->meshes[i];
    }
    model->matrices[i] = matrix != 0 && matrix != kNone ? Matrix(d, matrix) : game::t4Matrix::Identity;
    to.m_MeshMatrix.m_pMatrix = &model->matrices[i];

    if (curves == 0 || curves == kNone || !d.Has(curves, 0x24)) continue;
    auto a = std::make_unique<Model::Animation>();
    a->record.m_fvTranslation = ThreeOf(d, curves), a->record.m_fvRotation = ThreeOf(d, size_t{curves} + 12);
    const u32 mask = d.U32(size_t{curves} + 0x18) & 0xFFFF, channels = d.U32(size_t{curves} + 0x1C);
    const size_t ids = d.U32(size_t{curves} + 0x20);
    bool whole = channels == static_cast<u32>(std::popcount(mask)) && d.Has(ids, size_t{channels} * 4);
    for (u32 c = 0; whole && c < channels; ++c) {
      const size_t channel = d.U32(ids + size_t{c} * 4), first = d.U32(channel + 4);
      const u32 pieces = d.U32(channel);
      whole = pieces > 0 && pieces <= kMaxPieces && d.Has(first, size_t{pieces} * 0x18);
      if (!whole) break;
      std::vector<game::tSegmentRecord>& segments = a->segments.emplace_back(pieces);
      for (u32 k = 0; k < pieces; ++k) {
        const size_t p = first + size_t{k} * 0x18;
        segments[k].m_fvInv = {d.F32(p), d.F32(p + 4), d.F32(p + 8), d.F32(p + 12)};
        segments[k].m_fStart = d.F32(p + 16), segments[k].m_fEnd = d.F32(p + 20);
      }
    }
    if (!whole || channels == 0) continue;
    a->channels.resize(channels), a->ids.resize(channels);
    for (u32 c = 0; c < channels; ++c) {
      a->channels[c].m_NumSegments = static_cast<int>(a->segments[c].size());
      a->channels[c].m_Segments.m_pSegment = a->segments[c].data();
      a->ids[c].m_pChannel = &a->channels[c];
    }
    a->record.m_ChannelMask = static_cast<int>(mask), a->record.m_NumChannels = static_cast<int>(channels), a->record.m_pChannels = a->ids.data();
    to.m_MeshAnim.m_pAnim = &a->record;
    model->animations.push_back(std::move(a));
  }
  model->record = {.m_iNumMeshes = static_cast<int>(count), .m_MeshHeirarchy = model->nodes.data(), .m_fAnimTime = d.F32(0x14)};
  known->second = std::move(model);
  return known->second.get();
}

bool SceneThings::Add(u32 index, u32 id, const Bytes& d, u32 modelId, const Bytes& model, const SceneScripts& scripts, const Bytes& shapes) {
  while (things_.size() <= index) things_.push_back(std::make_unique<Thing>());
  Thing& thing = *things_[index];
  const Model* shape = ModelOf(modelId, model);
  if (!shape || !d.Has(0, 0xA0)) return false;
  const size_t count = shape->nodes.size();
  const Bytes tested(scripts.CollisionRecord(id));

  thing.collide.Method = static_cast<int>(tested.U32(0));
  for (size_t i = 0; i < count; ++i) {
    const size_t at = 16 + i * 12;
    game::tMeshCollideRecord& mesh = thing.collide.Meshes.emplace_back();
    mesh = {.Mass = tested.F32(at), .Elasticity = std::clamp(tested.F32(at + 4), 0.0f, 1.0f), .Flags = static_cast<short>(tested.I16(at + 8)), .SurfaceType = static_cast<short>(tested.I16(at + 10))};
    if (!tested.Has(at, 12)) mesh.Flags = 0, mesh.SurfaceType = -1;
    if (mesh.SurfaceType < -1 || mesh.SurfaceType >= game::eST_Num) mesh.SurfaceType = -1;
  }
  thing.collide.Trees.resize(count, game::bxSphereTree{});
  if (thing.collide.Method == 3) {
    std::vector<size_t> starts;
    const std::vector<online::SolidShape> balls = ReadSolidShapes(shapes, &starts);
    for (size_t i = 0, next = 0; i < count && next < balls.size(); ++i) {
      if (!shape->nodes[i].m_Mesh.m_pMesh) continue;
      const size_t at = starts[next], levels = at + 0x70, last = shapes.U32(at + 12);
      auto tree = std::make_unique<game::tSphTreeInfo>();
      tree->rootCenter = ThreeOf(shapes, at + 0x10), tree->centerOfMass = ThreeOf(shapes, at + 0x1C);
      for (size_t k = 0; k < 9; ++k) tree->invMomentOfInertia[k] = shapes.F32(at + 0x4C + k * 4);
      tree->rootRadius = shapes.F32(levels), tree->leafRadius = shapes.F32(levels + last * 12);
      for (const online::Ball& ball : balls[next].balls) tree->leaves.push_back({ball.centre.x / kMetres, ball.centre.y / kMetres, ball.centre.z / kMetres, ball.radius / kMetres});
      ++next;
      if (tree->leaves.empty()) continue;
      thing.collide.Trees[i].treeInfo = tree.get();
      trees_.push_back(std::move(tree));
    }
  }

  game::tInstanceRecord& r = thing.record;
  r = {};
  r.m_iFlags = static_cast<int>(tested.Has(4, 4) ? tested.U32(4) : 0x10000);
  r.m_fmTransform = Matrix(d, 0x10);
  r.m_fvMin = ThreeOf(d, 0x60), r.m_fvMax = ThreeOf(d, 0x6C);
  r.m_RID = game::tResourceID(id);
  r.m_pModel = const_cast<game::tModelRecord*>(&shape->record);  // the game's code only reads it
  r.m_fScale = d.F32(0x84);
  thing.programs = ProgramsOf(id);
  thing.counts = std::isfinite(online::Length(Three(r.m_fmTransform.getOffset()))) && r.m_fScale > 0.0f;
  if (thing.counts) thingAt_[id] = index;
  return thing.counts;
}

void SceneThings::AddSolid(u32 mesh, online::CourseSolid solid, const online::SolidShape& shape) {
  solid.shape = static_cast<u32>(shapes_.size());
  shapes_.push_back(shape);
  solids_.push_back(solid);
  solidOf_.push_back({static_cast<u32>(things_.size() - 1), mesh});
}

void SceneThings::AddPath(u32 id, const std::vector<u8>& data, SceneScripts::Spline about) {
  constexpr size_t kHeader = 0x30, kPiece = 0x90;
  const Bytes d(data);
  const u32 count = d.U32(0x20);
  if (count == 0 || !d.Has(kHeader, size_t{count} * kPiece)) return;
  auto path = std::make_unique<Path>();
  path->segments.resize(count);
  for (u32 i = 0; i < count; ++i) {
    const size_t at = kHeader + size_t{i} * kPiece;
    game::cSplineSegment& to = path->segments[i];
    to.mLength = d.F32(at + 0xC);
    std::array<float, 16> basis;
    static_assert(sizeof(basis) == sizeof(to.mBasisMat));
    for (size_t k = 0; k < 16; ++k) basis[k] = d.F32(at + 0x10 + k * 4);
    std::memcpy(&to.mBasisMat, basis.data(), sizeof(basis));
    to.mInv = {d.F32(at + 0x50), d.F32(at + 0x54), d.F32(at + 0x58), d.F32(at + 0x5C)};
    to.mpPrevious = i > 0 ? &path->segments[i - 1] : nullptr;
    to.mpNext = i + 1 < count ? &path->segments[i + 1] : nullptr;
    to.mpSpline = &path->record;
    to.mBoxMin = ThreeOf(d, at + 0x6C), to.mBoxMax = ThreeOf(d, at + 0x78);
    to.mDistance = d.F32(at + 0x84);
  }
  path->record = {.m_RID = game::tResourceID(id), .mBoxMin = ThreeOf(d, 4), .mBoxMax = ThreeOf(d, 0x10), .m_iFlags = static_cast<int>(about.flags),
                  .mNumSegments = static_cast<int>(count), .mpStartSegment = path->segments.data(), .m_eSurfaceType = static_cast<int>(about.surface)};
  paths_[id] = std::move(path);
}

// ---- A race's

// cCameraTriggerList::loadFromBuffer and what it calls.
void SceneThings::AddCameraZones(const std::vector<u8>& file) {
  constexpr u32 kVersion = 7, kDuringPlay = 2, kSwitch = 0, kBounded = 1, kSpline = 2, kNothing = 3, kLine = 2, kPoint = 3;
  const Bytes d(file);
  if (d.U32(0) != kVersion) return;
  const u32 count = d.U32(8);
  size_t at = 16;
  const auto read = [&](game::cCTAction& action) {
    const u32 type = d.U32(at);
    at += 4;
    action = {.None = true, .SwitchType = 0, .BlendTime = 0.0f};
    if (type == kSwitch) action = {.None = false, .SwitchType = d.I32(at + 4), .BlendTime = std::max(d.F32(at), 0.0f)}, at += 8;
    else if (type == kSpline) at += 5 * 4 + 21 * 4;
    else if (type == kBounded) {
      at += 10 * 4;
      const u32 bound = d.U32(at);
      at += 4 + (bound == kPoint ? 12u : bound == kLine ? 60u : 36u);
    } else if (type != kNothing) return false;
    return d.Has(at, 0) && std::isfinite(action.BlendTime);
  };
  for (u32 i = 0; i < count && d.Has(at, 48); ++i) {
    const u32 when = d.U32(at + 4), shape = d.U32(at + 8);
    game::tCameraTrigger zone{.TriggerID = static_cast<unsigned>(zones_.size()),
                              .Volume = {.Type = static_cast<game::eCTVolumeType>(shape), .Pos = ThreeOf(d, at + 12), .Scale = ThreeOf(d, at + 24),
                                         .Heading = d.F32(at + 36), .Pitch = d.F32(at + 40), .Roll = d.F32(at + 44)},
                              .EnterAction = {}, .ExitAction = {}};
    at += 48;
    if (shape > game::eCTVolumeBox || !read(zone.EnterAction) || !read(zone.ExitAction)) return;
    const game::cCTVolume& v = zone.Volume;
    const bool sound = std::isfinite(v.Pos.x + v.Pos.y + v.Pos.z + v.Scale.x + v.Scale.y + v.Scale.z + v.Heading + v.Pitch + v.Roll) && std::min({v.Scale.x, v.Scale.y, v.Scale.z}) > 0.0f;
    if ((when & kDuringPlay) != 0 && sound) zones_.push_back(zone);
  }
}

LiveThings::LiveThings(const SceneThings& scene, size_t rails)
    : scene_(scene), near_(scene.things_.size()), shownFlags_(scene.things_.size()), solidsOf_(scene.things_.size()), railsGone_(rails),
      solids_({}, scene.shapes_, scene.solids_) {
  Random.seed(1);  // everybody's are the same to begin with
  things_.reserve(scene.things_.size()), collides_.reserve(scene.things_.size());
  now_.things.resize(scene.things_.size());
  for (const std::unique_ptr<SceneThings::Thing>& from : scene.things_) {
    collides_.push_back(from->collide);
    game::tInstanceRecord& to = things_.emplace_back(from->record);
    to.m_pCollideRecord = &collides_.back();
    for (u32 i = 0; i < kPrograms; ++i) to.Programs[i] = from->counts ? from->programs[i] : -1;
    to.m_iFlags = Reset(to.m_iFlags);
  }
  for (u32 i = 0; i < scene.solidOf_.size(); ++i) solidsOf_[scene.solidOf_[i].thing].push_back(i);
}

LiveThings::~LiveThings() {
  starting_ = true;
  for (game::tInstanceRecord& thing : things_) delete thing.m_pActiveNode;
}

void LiveThings::Begin() {
  for (const int stage : {0, 1}) {  // when it is loaded, then when a rider comes near
    for (game::tInstanceRecord& thing : things_) {
      if (stage == 0) game::cWScriptMan::TheWScriptMan->doOnInitScript(&thing);
      else game::cWScriptMan::TheWScriptMan->upFocusScript(&thing);
    }
  }
  for (const int program : scene_.missions_) run(program);  // each puts its own gates and banners away (updateWorld)
  game::SSXApp->Buckets->mergeBucket(1);
  starting_ = false;
  for (u32 i = 0; i < things_.size(); ++i) Show(i);
  Settle();
}

// cGame::update's part for them.
void LiveThings::Update() {
  Focus();
  game::cBucketMan& buckets = *game::SSXApp->Buckets;
  buckets.mergeBucket(1);
  for (const int bucket : {1, 5, 6}) buckets.updateBucket(bucket);
  buckets.applyBucket(1);
  Settle();
}

// The game forgets what happened to a thing once all riders are far from it, and sets it up again when one comes back. Here
// it is set up again at once, as everything is seen from far away.
void LiveThings::Focus() {
  constexpr float kNear = 15000.0f;
  constexpr int kEvery = 20;
  if (ticks_++ % kEvery != 0) return;
  const game::cAI& ai = *game::SSXApp->getGame()->getAI();
  for (u32 i = 0; i < things_.size(); ++i) {
    game::tInstanceRecord& thing = things_[i];
    bool near = false;
    for (int k = 0; k < ai.getNumRiders() && !near; ++k) {
      const game::cRider* rider = ai.getRider(k);
      if (!rider) continue;
      const game::t4Vector& at = rider->Orientation.P;
      near = at.x + kNear > thing.m_fvMin.x && at.x - kNear < thing.m_fvMax.x && at.y + kNear > thing.m_fvMin.y && at.y - kNear < thing.m_fvMax.y &&
             at.z + kNear > thing.m_fvMin.z && at.z - kNear < thing.m_fvMax.z;
    }
    const bool left = near_[i] && !near;
    near_[i] = near;
    if (!left || !thing.Touched) continue;
    starting_ = true;
    game::cWScriptMan::TheWScriptMan->downFocusScript(&thing);
    game::cWScriptMan::TheWScriptMan->upFocusScript(&thing);
    starting_ = false;
    thing.Touched = false;
  }
}

void LiveThings::Settle() {
  busy_.clear();
  for (u32 i = 0; i < things_.size(); ++i) {
    const game::tInstanceRecord& thing = things_[i];
    constexpr int kHasNode = 0x8000;  // nothing of the game's
    const int flags = (thing.m_iFlags & ~kHasNode) | (thing.m_pActiveNode ? kHasNode : 0);
    if (thing.m_pActiveNode) busy_.push_back(i);
    if (!thing.m_pActiveNode && flags == shownFlags_[i]) continue;
    shownFlags_[i] = flags;
    Show(i);
  }
  ShowEffects();
}

// Where it is now, to be seen and to be met.
void LiveThings::Show(u32 index) {
  const game::tInstanceRecord& thing = things_[index];
  online::ThingNow& now = now_.things[index];
  now.shown = scene_.things_[index]->counts;
  if (!now.shown) return;
  const size_t count = static_cast<size_t>(thing.m_pModel->m_iNumMeshes);
  mats_.resize(count);
  game::cInstanceNode* node = thing.m_pActiveNode;
  const bool met = (thing.m_iFlags & kMet) != 0 && !(node && node->hasIntersect());
  const auto standing = [&] {
    const game::t4Vector scale(thing.m_fScale, thing.m_fScale, thing.m_fScale, 1.0f);
    for (size_t i = 0; i < count; ++i) {
      const game::tMeshHeirarchyRecord& mesh = thing.m_pModel->m_MeshHeirarchy[i];
      mats_[i] = game::animscalemult(mesh.m_iParentID >= 0 ? mats_[static_cast<size_t>(mesh.m_iParentID)] : thing.m_fmTransform, *mesh.m_MeshMatrix.m_pMatrix, scale);
    }
  };
  float fade = 1.0f;
  if (node) node->cInstanceNode::pose(mats_.data(), fade);
  else standing();
  for (const u32 solid : solidsOf_[index]) solids_.Put(solid, met, ToPlacement(mats_[scene_.solidOf_[solid].mesh]));

  if (node && (thing.m_iFlags & kByNode) != 0) {
    now.shown = node->pose(mats_.data(), fade);
  } else {
    now.shown = (thing.m_iFlags & (kSeen | kStands)) == (kSeen | kStands);
    if (node) standing();
  }
  now.strength = std::clamp(fade, 0.0f, 1.0f);
  now.pieces.resize(count);
  if (!now.shown) return;
  for (size_t i = 0; i < count; ++i) now.pieces[i] = ToPlacement(mats_[i]);
}

void LiveThings::ShowEffects() {
  now_.halos.clear(), now_.bursts.clear();
  std::unordered_map<int, online::CourseEmitter> before;
  std::swap(before, emitters_);
  const auto picture = [&](i32 number) { return number >= 0 && static_cast<size_t>(number) < kEffects ? scene_.pictures_[static_cast<size_t>(number)] : -1; };
  // Asked for once, and then again for as long as it is there.
  const auto emitter = [&](int number, const game::tParticleData& data, const Placement& stands) -> const online::CourseEmitter& {
    const auto [known, fresh] = emitters_.try_emplace(number);
    if (!fresh) return known->second;
    if (const auto old = before.find(number); old != before.end()) return known->second = std::move(old->second);
    constexpr u32 kNumbers = 54;
    static_assert(sizeof(game::tParticleData) >= kNumbers * 4);
    ScriptCall call;
    for (u32 i = 0; i < kNumbers; ++i) {
      const char* at = reinterpret_cast<const char*>(&data) + i * 4;
      i32 whole;
      float real;
      std::memcpy(&whole, at, 4), std::memcpy(&real, at, 4);
      const bool counts = i <= 1 || i == 49 || i == 50 || i == 52;
      call.arguments.push_back({i, counts ? static_cast<double>(whole) : static_cast<double>(real)});
    }
    return known->second = EmitterFrom(call, stands, picture);
  };
  const auto burst = [&](const game::tNotedEmitter& from, const game::tParticleData& data, const Placement& stands) -> online::CourseBurst* {
    const online::CourseEmitter& e = emitter(from.Number, data, stands);
    if (e.textures.empty()) return nullptr;
    return &now_.bursts.emplace_back(online::CourseBurst{.emitter = e, .age = from.Age, .lasts = data.Duration, .number = static_cast<u32>(from.Number), .stopped = from.Stopped});
  };
  for (const u32 i : busy_) {
    game::cInstanceNode* node = things_[i].m_pActiveNode;
    if (!node || !node->isMoveNode()) continue;
    const game::tModifierBlock* block = static_cast<game::cMoveNode*>(node)->ModifierBlock;
    if (!block) continue;
    for (game::cEffectLink* link = block->Effect.getNext(); link; link = link->getNext()) {
      switch (link->getType()) {
        case 1: {
          const auto& particles = *static_cast<game::cParticleModifier*>(link);
          if (!particles.Complete) burst(particles.Emitter, particles.ParticleData, ToPlacement(particles.Transform));
          break;
        }
        case 2: {
          const auto& particles = *static_cast<game::cDynamicParticleModifier*>(link);
          if (particles.Complete) break;
          online::CourseBurst* to = burst(particles.Emitter, particles.ParticleData, {});
          if (!to) break;
          to->emitter.place = Three(particles.Pos) * kMetres, to->emitter.velocity = Three(particles.Vel) * kMetres;
          to->every = 1.0f / kTicksPerSecond;
          to->past.reserve(particles.Past.size());
          for (const auto& then : particles.Past) to->past.push_back({Three(then.Pos) * kMetres, Three(then.Vel) * kMetres});
          break;
        }
        case 3: {
          const auto& shine = *static_cast<game::cHaloModifier*>(link);
          game::t4Matrix at = *node->getRootTransform();
          if (shine.Mesh >= 0 && shine.Mesh < things_[i].m_pModel->m_iNumMeshes) game::cInstanceNode::buildMeshMat(&things_[i], shine.Mesh, at);
          online::CourseHalo halo{.texture = picture(shine.Type + kFirstHaloEffect), .place = Three(at.getOffset()) * kMetres, .radius = shine.Radius * kMetres,
                                  .colour = Three(shine.Color), .strength = std::clamp(shine.Color.w, 0.0f, 4.0f)};
          halo.spin = static_cast<float>(shine.Speed) * kTicksPerSecond * kRadians;
          halo.twin = halo.spin != 0.0f && (shine.Type == 1 || shine.Type == 4);
          if (halo.texture >= 0) now_.halos.push_back(halo);
          break;
        }
        default: break;
      }
    }
  }
}

void LiveThings::EnableRail(u32 pathId, bool on) {
  const auto rail = scene_.rails_.find(pathId);
  if (rail != scene_.rails_.end() && rail->second < railsGone_.size()) railsGone_[rail->second] = on ? u8{0} : u8{1};
}

game::tInstanceRecord* LiveThings::getInstanceResource(game::tResourceID id) {
  const auto found = scene_.thingAt_.find(id.m_ID);
  if (found == scene_.thingAt_.end()) return nullptr;
  game::tInstanceRecord& thing = things_[found->second];
  if (!starting_) thing.Touched = true;
  return &thing;
}

// A damaged course can name one that isn't there: that is one which goes nowhere.
game::tSplineRecord* LiveThings::getSplineResource(game::tResourceID id) {
  const auto found = scene_.paths_.find(id.m_ID);
  if (found != scene_.paths_.end()) return &found->second->record;
  static SceneThings::Path* const kNowhere = [] {
    auto* path = new SceneThings::Path;
    path->segments.resize(1);
    game::cSplineSegment& only = path->segments[0];
    only = {};
    only.mLength = 1.0f, only.mBasisMat = game::t4Matrix::Identity, only.mpSpline = &path->record;
    path->record = {};
    path->record.m_RID = game::tResourceID::Invalid(), path->record.mNumSegments = 1, path->record.mpStartSegment = &only;
    return path;
  }();
  return &kNowhere->record;
}

// What the script that runs now is told of the game's mode (a script function can't be told whose it is).
thread_local int tGameMode = 0, tGameEvent = 0;

void LiveThings::run(int program) {
  constexpr int kDeepest = 16;  // programs that set off others
  if (program < 0 || depth_ >= kDeepest) return;
  const SceneThings::Program& p = scene_.programs_[static_cast<size_t>(program)];
  const game::cWScriptMan& scripts = *game::cWScriptMan::TheWScriptMan;
  if (depth_ == 0 && scripts.CollideInfo && scripts.Inst) {
    const Vec3 at = Three(scripts.CollideInfo->Pos) * kMetres;
    log::Debug("SSX 3: step {}: rider {} sets off {:x} at {:.1f} {:.1f} {:.1f}", ticks_, scripts.Being, scripts.Inst->m_RID.m_ID, at.x, at.y, at.z);
  }
  ++depth_;
  tGameMode = mode_, tGameEvent = event_;
  RunScript(Bytes(scene_.files_[p.file]), p.chunk, [](u32 function, std::span<const ScriptArgument> given) {
    const auto first = [&](i32 standard) {
      for (const ScriptArgument& a : given) {
        if (a.index == 0) return ScriptInt(a.value.number);
      }
      return standard;
    };
    if (function == kIsGameMode) return ScriptValue::Bool(first(-1) == tGameMode);
    if (function == kIsGameEvent) return ScriptValue::Bool(first(-1) == tGameEvent);
    if (function == kMission) return ScriptValue::Int(0);                   // nobody is on one, or has done it
    std::vector<game::luno::cLunoCArg> arguments(given.size());
    for (size_t i = 0; i < given.size(); ++i) {
      arguments[i].Index = static_cast<int>(std::min(given[i].index, u32{0xFFFF}));
      if (given[i].value.kind == ScriptValue::Kind::Float) arguments[i].Arg = game::luno::cLunoVar(static_cast<float>(given[i].value.number));
      else if (given[i].value.kind == ScriptValue::Kind::Int) arguments[i].Arg = game::luno::cLunoVar(ScriptInt(given[i].value.number));
    }
    const game::luno::cLunoVar answer = game::callScriptFunc(function, static_cast<int>(arguments.size()), arguments.data());
    switch (answer.Type) {
      case game::luno::kLunoVarInt: return ScriptValue::Int(answer.Int);
      case game::luno::kLunoVarFloat: return ScriptValue::Float(answer.Float);
      default: return ScriptValue{};
    }
  });
  --depth_;
}

}  // namespace ssx::online::ssx3
