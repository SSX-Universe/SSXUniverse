#include "ssx/core/same_math.h"
#include "race_stage.h"

#include "ai/boarderanim.h"
#include "ai/boarderhandler.h"
#include "ai/boardspray.h"
#include "ai/computer.h"
#include "ai/player.h"
#include "ai/trickname.h"
#include "camera/camera.h"
#include "camera/camfile.h"
#include "input/input.h"
#include "input/padcache.h"
#include "intersect/worldboarder.h"
#include "intersect/worldline.h"
#include "main/gametable.h"
#include "outside.h"
#include "thrown.h"
#include "render/lightrecord.h"
#include "show.h"

#include "../course_split.h"
#include "ssx/core/log.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <cstring>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

constexpr float kBoostMedium = 0.3336f, kBoostHigh = 0.666f;  // BoostWarp where the streamers change their colour (updateStreamers)
constexpr size_t kMostBones = 50;  // cBoarder::DefaultBones
constexpr float kResetHeight = 101.46069f;  // cm: cBoarder::update

using ride::t4Matrix;
using ride::t4Vector;

t4Vector Place4(Vec3 v) { return {v.x * 100.0f, v.y * 100.0f, v.z * 100.0f, 1.0f}; }
t4Vector Way4(Vec3 v, float times = 1.0f) { return {v.x * times, v.y * times, v.z * times, 0.0f}; }

// What the ground of any course is to this game, for one that isn't its own.
int SurfaceOf(GroundKind kind, bool resets, bool slide = false) {
  if (resets) return ride::eST_Reset;
  if (slide) return ride::eST_Slide;
  switch (kind) {
    case GroundKind::LooseSnow: return ride::eST_Snow_Loose;
    case GroundKind::Powder: return ride::eST_Snow_Powder;
    case GroundKind::DeepPowder: case GroundKind::OffTrack: return ride::eST_Snow_DeepPowder;
    case GroundKind::Ice: case GroundKind::BlackIce: return ride::eST_Ice_Surface;
    case GroundKind::Slush: return 7;
    case GroundKind::Water: return 11;
    case GroundKind::Rock: case GroundKind::Gravel: case GroundKind::Pavement: case GroundKind::Concrete: return ride::eST_Rock_Surface;
    case GroundKind::Hazard: return ride::eST_Rock_WipeOut;
    case GroundKind::Wood: return ride::eST_Wood_Surface;
    case GroundKind::Metal: return ride::eST_Metal_Surface;
    case GroundKind::Glass: return ride::eST_Glass_Surface;
    default: return ride::eST_Snow_Packed;
  }
}

// Answers the game's questions about the course (intersect/intersect.cpp) from the online engine's ground.
class CourseHere final : public ride::cCourseData {
public:
  CourseHere(const Ground& ground, const std::optional<OwnCourse>& own) : ground_(ground), own_(own) {
    for (u32 i = 0; i < ground.PatchCount(); ++i) {
      const auto& c = ground.Patch(i).c;
      for (const float u : {0.0f, 1.0f}) {
        for (const float v : {0.0f, 1.0f}) {
          std::array<float, 4> p;
          for (size_t k = 0; k < 4; ++k) p[k] = ((c[4 * k].z * u + c[4 * k + 1].z) * u + c[4 * k + 2].z) * u + c[4 * k + 3].z;
          const float z = ((p[0] * v + p[1]) * v + p[2]) * v + p[3];
          const auto [square, added] = lowest_.try_emplace(SquareOf({c[15].x, c[15].y, z}), z);
          if (!added) square->second = std::min(square->second, z);
          low_ = std::min(low_, z);
        }
      }
    }
  }
  float bottomAt(const t4Vector& position) const override {
    float low = 1e9f;
    if (!own_) {
      const auto [x, y] = SquareOf(ToVec3(position) * kMetres);
      for (i32 i = 0; i < 9; ++i) {
        if (const auto near = lowest_.find({x + i % 3 - 1, y + i / 3 - 1}); near != lowest_.end()) low = std::min(low, near->second);
      }
    }
    if (low > 1e8f) low = low_;
    return low < 1e8f ? low * 100.0f : -1e10f;
  }
  void Meet(CourseLife* life) { life_ = life; }

  float hitTerrain(const ride::cWorldIntersectType& test, ride::tIntersectInfo& info) override {
    if (const auto* line = dynamic_cast<const ride::cWorldLine*>(&test)) {
      GroundHit hit;
      if (!ground_.Nearest(ToVec3(line->p0) * kMetres, ToVec3(line->p0 + line->dp) * kMetres, line->idealParam, hit)) return -1.0f;
      Found(hit.place, hit.normal, hit.solid, ride::kHITTYPE_TERRAIN, info);
      info.Stype = Surface(hit.patch, hit.solid);
      return hit.along;
    }
    const auto* rider = dynamic_cast<const ride::cWorldBoarder*>(&test);
    if (!rider || !Finite(ToVec3(rider->st->boundCen))) return -1.0f;
    // The game's terrainIntersect.
    const float ideal = rider->GetIdealParam();  // below 0 the first hit will do
    float best = 1.0e20f;                        // no hit yet
    ride::cWorldBoarder body = *rider;
    t4Vector point, normal;
    float t = 0.0f;
    const auto better = [&] { return std::abs(t - ideal) < std::abs(best - ideal) && !body.IsIgnored(normal, t); };
    near_.clear();
    ground_.PatchesNear(ToVec3(rider->boxMin) * kMetres, ToVec3(rider->boxMax) * kMetres, near_);
    for (const u32 patch : near_) {
      if (!body.IsPatchInt(ground_.PatchPoints(patch), point, normal, t) || !better()) continue;
      Found(ToVec3(point) * kMetres, ToVec3(normal), -1, ride::kHITTYPE_TERRAIN, info);
      info.Stype = Surface(patch, -1);
      if (ideal < 0.0f) return t;
      best = t;
    }
    near_.clear();
    ground_.SolidsNear(ToVec3(rider->boxMin) * kMetres, ToVec3(rider->boxMax) * kMetres, true, near_);
    for (const u32 solid : near_) {
      if (!body.IsSolidInt(ground_.Shape(solid), ground_.PlaceNow(solid), ground_.Solid(static_cast<i32>(solid)).size, point, normal, t) || !better()) continue;
      Found(ToVec3(point) * kMetres, ToVec3(normal), static_cast<i32>(solid), ride::kHITTYPE_TERRAIN, info);
      info.Stype = Surface(ground_.GroundOf(solid), static_cast<i32>(solid));
      if (ideal < 0.0f) return t;
      best = t;
    }
    return best == 1.0e20f ? -1.0f : best;
  }

  float hitObject(const ride::cWorldIntersectType& test, ride::tIntersectInfo& info) override {
    if (const auto* line = dynamic_cast<const ride::cWorldLine*>(&test)) {
      hits_.clear();
      ground_.HitsThings(ToVec3(line->p0) * kMetres, ToVec3(line->p0 + line->dp) * kMetres, hits_);
      const auto away = [&](const GroundHit& h) { return std::abs(h.along - line->idealParam); };
      const auto hit = std::min_element(hits_.begin(), hits_.end(), [&](const GroundHit& a, const GroundHit& b) { return away(a) < away(b); });
      if (hit == hits_.end()) return -1.0f;
      Found(hit->place, hit->normal, hit->solid, ride::kHITTYPE_MODEL, info);
      return hit->along;
    }
    const auto* rider = dynamic_cast<const ride::cWorldBoarder*>(&test);
    if (!rider || !Finite(ToVec3(rider->st->boundCen))) return -1.0f;
    // The game's staticObjectIntersect: the first one that is hit.
    t4Vector point, normal;
    float t = 0.0f;
    near_.clear();
    ground_.SolidsNear(ToVec3(rider->boxMin) * kMetres, ToVec3(rider->boxMax) * kMetres, false, near_);
    for (const u32 solid : near_) {
      const CourseSolid& is = ground_.Solid(static_cast<i32>(solid));
      if (!rider->IsSolidInt(ground_.Shape(solid), ground_.PlaceNow(solid), is.size, point, normal, t)) continue;
      Found(ToVec3(point) * kMetres, ToVec3(normal), static_cast<i32>(solid), ride::kHITTYPE_MODEL, info);
      depth_ = t * kMetres;
      return t;
    }
    return -1.0f;
  }

  bool findRail(const t4Vector& position, ride::tIntersectInfo& info) override {
    constexpr float kReach = 3.0f;  // metres
    RailHit hit;
    if (!ground_.NearestRail(ToVec3(position) * kMetres, kReach, hit)) return false;
    Found(hit.place, hit.direction, -1, ride::kHITTYPE_TERRAIN, info);
    const int known = own_ && hit.rail < own_->rails.size() ? own_->rails[hit.rail] : -1;
    info.Stype = Good(known) ? known : SurfaceOf(ground_.Rail(hit.rail).kind, false);
    info.Reach = ground_.Rail(hit.rail).reach * 100.0f;
    return true;
  }

  bool findLights(const t4Vector& point, std::vector<const ride::tLightRecord*>& lights, ride::tBoarderRenderVector& ambient, ride::tBoarderRenderVector& colour, t4Vector& direction) override {
    if (own_) {
      if (own_->lightLists && own_->lightLists->size > 0.0f) {
        for (const u32 light : own_->lightLists->At(ToVec3(point) * kMetres)) {
          if (light < own_->lights.size() && own_->lights[light]) lights.push_back(own_->lights[light]);
        }
        return true;
      }
      // Without the course's lists a lamp ends where riders' light has it end (AddLights).
      constexpr float kFurthest = 5000.0f;  // cm
      for (const ride::tLightRecord* l : own_->lights) {
        if (!l) continue;
        const bool lamp = l->m_eLightType == 1 || l->m_eLightType == 2;  // a spot, or from a point
        const float away = lamp ? ~(t4Vector(l->m_fvWorldPos, 1.0f) - point) : 1.0f;
        if (away > 1.0f - 1e-3f && away < kFurthest) lights.push_back(l);
      }
      return true;
    }
    // Half of what the ground shows from everywhere, half from a sun.
    GroundKind kind;
    Vec3 seen{1, 1, 1};
    (void)ground_.Under(ToVec3(point) * kMetres, kind, seen);
    const auto half = [&](ride::tBoarderRenderVector& to, float alpha) { to.Values[0] = alpha, to.Values[1] = seen.x * 0.5f, to.Values[2] = seen.y * 0.5f, to.Values[3] = seen.z * 0.5f; };
    half(ambient, 1.0f), half(colour, 0.0f);
    direction = !t4Vector(0.5f, 0.3f, 0.8f, 0.0f);
    return false;
  }

  void meetObject(ride::cBoarder& rider, ride::tInstanceRecord& inst, const ride::tCollideInfo& hit) override {
    if (!life_) return;
    const LifeAnswer answer = life_->Met({.rider = static_cast<size_t>(rider.AIIndex), .solid = inst.Solid, .place = ToVec3(hit.Pos) * kMetres, .normal = ToVec3(hit.Reflect), .depth = depth_,
                                          .velocity = ToVec3(rider.Velocity) * kMetres});
    inst.Mass = answer.mass;
    inst.IsSolid = answer.there;
    inst.Rebounds = !answer.givesWay;
  }

private:
  // Of 256 metres of the map a side.
  static std::pair<i32, i32> SquareOf(Vec3 place) {
    const auto along = [](float v) { return static_cast<i32>(std::floor(std::clamp(v, -1e6f, 1e6f) / 256.0f)); };
    return {along(place.x), along(place.y)};
  }
  static bool Good(int surface) { return surface >= 0 && surface < ride::eST_Num && surface != ride::eST_NoCollision; }
  int Surface(u32 patch, i32 solid) const {
    int known = -1;
    if (own_ && solid >= 0 && static_cast<size_t>(solid) < own_->solids.size()) known = own_->solids[static_cast<size_t>(solid)];
    else if (own_ && patch < own_->patches.size()) known = own_->patches[patch];
    if (Good(known)) return known;
    const GroundPatch& of = ground_.Patch(patch);
    return SurfaceOf(of.kind, of.resets, of.slide);
  }
  void Found(Vec3 place, Vec3 normal, i32 solid, ride::eHitType type, ride::tIntersectInfo& info) {
    info.HitType = type;
    info.Ipos = Place4(place), info.Inorm = Way4(normal);
    info.Stype = ride::eST_Undefined;
    info.Inst = nullptr;
    if (solid < 0) return;
    // They are asked about right after they were found: a few at a time are enough.
    ride::tInstanceRecord& inst = found_[next_++ % found_.size()];
    inst = {.Solid = solid, .Mass = 1000.0f, .Elasticity = ground_.Solid(solid).bounce, .IsSolid = true, .Rebounds = true};
    info.Inst = &inst;
  }
  const Ground& ground_;
  const std::optional<OwnCourse>& own_;
  CourseLife* life_ = nullptr;
  std::map<std::pair<i32, i32>, float> lowest_;  // the ground of each square
  float low_ = 1e9f;                             // and of them all
  std::vector<GroundHit> hits_;
  std::vector<u32> near_;
  std::array<ride::tInstanceRecord, 32> found_{};
  size_t next_ = 0;
  float depth_ = 0.0f;
};

// The way down of another game's course, as this game's paths.
struct MadePaths {
  std::vector<std::vector<ride::cPath::tPathNode>> nodes;
  std::vector<std::vector<ride::tPathEventNode>> events;
  std::vector<ride::cEventPath> ways;
  std::vector<ride::cAIPath> lines;
  ride::cPathSys paths{};
  bool finishes = false;  // whether the finish is marked on it

  MadePaths(const CourseRoute& route, std::span<const StageRider> riders) {
    std::vector<RouteLine> all = route.ways, down = route.lines;
    if (all.empty()) {  // straight ahead from where they start, for a long way
      const Vec3 from = riders.empty() ? Vec3{} : riders[0].start, way = riders.empty() ? Vec3{0, 1, 0} : riders[0].direction;
      constexpr float kFar = 1e5f;
      all.push_back({.points = {from, from + way * kFar}, .along = {0.0f, kFar}});
    }
    if (down.empty()) down = all;
    nodes.resize(all.size() + down.size()), events.resize(nodes.size());
    ways.resize(all.size()), lines.resize(down.size());
    for (size_t i = 0; i < all.size(); ++i) {
      Fill(all[i], ways[i], i);
      ways[i].BaseDistanceLeft = (all[i].left > 0.0f ? all[i].left : LengthOf(all[i])) * 100.0f;
    }
    for (size_t i = 0; i < down.size(); ++i) {
      Fill(down[i], lines[i], all.size() + i);
      lines[i].PathAttributes = static_cast<int>(std::lround(down[i].worth * 100.0f));
    }
    paths.NumTrackPaths = static_cast<int>(ways.size()), paths.TrackPaths = ways.data();
    paths.NumAIPaths = static_cast<int>(lines.size()), paths.AIPaths = lines.data();
    paths.MainPath = &*std::max_element(ways.begin(), ways.end(), [](const auto& a, const auto& b) { return a.BaseDistanceLeft < b.BaseDistanceLeft; });
    // Where the commentator says how a rider does: on nearly all of the game's own courses a little after the start. The course can
    // be in pieces, some side by side.
    float left = paths.MainPath->BaseDistanceLeft, aside = 1e9f;
    for (size_t i = 0; !riders.empty() && i < all.size(); ++i) {
      const NearestOnLine near = FindNearest(all[i], riders[0].start);
      if (near.aside < aside) aside = near.aside, left = ways[i].BaseDistanceLeft - near.along * 100.0f;
    }
    left *= 0.96f;
    for (size_t i = 0; route.Known() && i < ways.size(); ++i) {
      const float at = ways[i].BaseDistanceLeft - left;
      if (at < 0.0f || at >= LengthOf(all[i]) * 100.0f) continue;
      events[i].push_back({ride::PE_StandingRemark, 0, at, at});
      ways[i].NumEvents = static_cast<int>(events[i].size()), ways[i].Events = events[i].data();
    }
    for (const RouteLine& way : all) finishes |= std::any_of(way.marks.begin(), way.marks.end(), [](const RouteMark& m) { return m.kind == RouteMark::Kind::Finish; });
    for (ride::cAIPath*& start : paths.StartPaths) start = lines.data();
  }

private:
  void Fill(const RouteLine& line, ride::cPath& path, size_t index) {
    using Kind = RouteMark::Kind;
    Vec3 low = line.points.front(), high = low;
    const std::vector<RouteStep> steps = StepsOf(line);
    float whole = 0.0f;  // cPath::getLength
    for (size_t i = 1; i < line.points.size(); ++i) {
      const Vec3 b = line.points[i], way = steps[i - 1].way;
      const float length = steps[i - 1].length;
      auto& node = nodes[index].emplace_back();
      node.Dir = ride::t3Vector(way.x, way.y, way.z), whole += node.Len = length * 100.0f;
      low = {std::min(low.x, b.x), std::min(low.y, b.y), std::min(low.z, b.z)};
      high = {std::max(high.x, b.x), std::max(high.y, b.y), std::max(high.z, b.z)};
    }
    for (const RouteMark& mark : line.marks) {
      ride::tPathEventNode event{ride::PE_Null, 0, mark.from * 100.0f, MarkEnd(line, mark, 100.0f, whole)};
      const int kmh = static_cast<int>(std::lround(std::clamp(mark.speed, 0.0f, 1000.0f) * 3.6f));
      switch (mark.kind) {
        case Kind::Jump: event.Type = ride::PE_Jump, event.Arg = kmh << 2 | (mark.spins ? 2 : 0) | (mark.flips ? 1 : 0); break;
        case Kind::Speed: event.Type = ride::PE_SpeedZone, event.Arg = kmh; break;
        case Kind::Rail: event.Type = ride::PE_Railslide; break;
        case Kind::ResetFrom: event.Type = ride::PE_ResetZone, event.Arg = 1; break;  // cAIPath::getResetPos
        case Kind::ResetTo: event.Type = ride::PE_ResetZone, event.Arg = 0; break;
        case Kind::Fork: event.Type = ride::PE_Fork; break;
        case Kind::Checkpoint: event.Type = ride::PE_Checkpoint, event.Arg = static_cast<int>(std::lround(mark.seconds)); break;
        case Kind::Lap: event.Type = ride::PE_Lap; break;
        case Kind::Finish: event.Type = ride::PE_FinishLine; break;
        default: continue;
      }
      events[index].push_back(event);
    }
    const auto three = [](Vec3 v) { return ride::t3Vector(v.x * 100.0f, v.y * 100.0f, v.z * 100.0f); };
    path.NumNodes = static_cast<int>(nodes[index].size()), path.Nodes = nodes[index].data();
    path.NumEvents = static_cast<int>(events[index].size()), path.Events = events[index].data();
    path.Start = three(line.points.front());
    path.MinBound = three(low), path.MaxBound = three(high);
  }
};

std::shared_ptr<const PathMarks> MarksOf(ride::cPathSys& paths, int laps) {
  auto marks = std::make_shared<PathMarks>();
  marks->laps = laps;
  marks->length = paths.getMainPath()->BaseDistanceLeft;
  for (int i = 0; i < paths.NumTrackPaths; ++i) {
    const ride::cEventPath& path = paths.TrackPaths[i];
    PathMarks::Path& to = marks->paths.emplace_back();
    to.left = path.BaseDistanceLeft;
    for (int k = 0; k < path.NumEvents; ++k) {
      const ride::tPathEventNode& event = path.Events[k];
      if (event.Type == ride::PE_Checkpoint || event.Type == ride::PE_Lap) to.marks.push_back({static_cast<int>(event.Type), event.ParamStart});
    }
  }
  return marks;
}

}  // namespace

std::vector<RouteStep> StepsOf(const RouteLine& line) {
  std::vector<RouteStep> steps;
  for (size_t i = 1; i < std::min(line.points.size(), line.along.size()); ++i) {
    const float length = std::max(line.along[i] - line.along[i - 1], 1e-4f);
    steps.push_back({(line.points[i] - line.points[i - 1]) * (1.0f / length), length});
  }
  return steps;
}

int PadButtons(const RideInput& in) {
  constexpr std::pair<PadButton, int> kButtons[] = {
      {PadButton::South, ride::PAD_X}, {PadButton::East, ride::PAD_CIRCLE}, {PadButton::West, ride::PAD_SQUARE}, {PadButton::North, ride::PAD_TRIANGLE},
      {PadButton::LeftShoulder, ride::PAD_LSHIFT}, {PadButton::RightShoulder, ride::PAD_RSHIFT}, {PadButton::Up, ride::PAD_DPAD_UP}, {PadButton::Down, ride::PAD_DPAD_DOWN},
      {PadButton::Left, ride::PAD_DPAD_LEFT}, {PadButton::Right, ride::PAD_DPAD_RIGHT}, {PadButton::Back, ride::PAD_SELECT}, {PadButton::LeftStick, ride::PAD_LJOY}, {PadButton::RightStick, ride::PAD_RJOY}};
  constexpr float kPulled = 0.25f;
  int held = 0;
  for (const auto& [from, to] : kButtons) held |= (in.buttons >> static_cast<u32>(from) & 1u) != 0 ? to : 0;
  return held | (in.leftTrigger > kPulled ? ride::PAD_LSHIFT2 : 0) | (in.rightTrigger > kPulled ? ride::PAD_RSHIFT2 : 0);
}

std::vector<int> BanksFor(const RiderParts& parts) {
  // main/game's lists of what a race has loaded, and by its rider what is for the start and the finish.
  std::vector<int> banks{ride::kAnimBank_Common, ride::kAnimBank_BX, ride::kAnimBank_EX, ride::kAnimBank_FR, ride::kAnimBank_GenericFL, ride::kAnimBank_GenericSG};
  constexpr std::pair<int, int> kOwn[] = {{ride::kAnimBank_HrSG, ride::kAnimBank_HrFL}, {ride::kAnimBank_KrSG, ride::kAnimBank_KrFL}, {ride::kAnimBank_JgSG, ride::kAnimBank_JgFL},
                                          {ride::kAnimBank_McSG, ride::kAnimBank_McFL}, {ride::kAnimBank_MbSG, ride::kAnimBank_MbFL}, {ride::kAnimBank_ZSG, ride::kAnimBank_ZFL},
                                          {ride::kAnimBank_JpSG, ride::kAnimBank_JpFL}, {ride::kAnimBank_ElSG, ride::kAnimBank_ElFL}};
  if (parts.rider >= 0 && static_cast<size_t>(parts.rider) < std::size(kOwn)) banks.push_back(kOwn[parts.rider].first), banks.push_back(kOwn[parts.rider].second);
  // Whose hair moves by itself (initAnimation).
  if (parts.rider == ride::kRiderElise) banks.push_back(ride::kAnimBank_El2);
  if (parts.rider == ride::kRiderKaori) banks.push_back(ride::kAnimBank_Kr2);
  if (parts.rider == ride::kRiderZoe) banks.push_back(ride::kAnimBank_Z2);
  return banks;
}

bool IsHairBank(int bank) { return bank == ride::kAnimBank_El2 || bank == ride::kAnimBank_Kr2 || bank == ride::kAnimBank_Z2; }

std::string BankFile(int bank) {
  if (bank < 0 || bank >= ride::kNumAnimBanks) return "";
  const std::string_view path = ride::kAnimationFiles[bank];
  return std::string(path.substr(path.rfind('/') + 1));
}

bool CanRide(const RiderParts& parts) {
  if (parts.rider < 0 || static_cast<size_t>(parts.rider) >= std::size(ride::gRiderRecords) || parts.rides < 0 || static_cast<size_t>(parts.rides) >= std::size(ride::gBoardInfo[0].Boards) || parts.bones > kMostBones) return false;
  if (!(parts.size > 0.1f && parts.size < 10.0f)) return false;
  // The game counts on the body and the board being where they always are.
  constexpr size_t kBodyBones = 19;
  if (parts.parts.size() < 2 || parts.parts.size() > ride::NUM_MODEL_PARTS || parts.parts[0].id != kPartBody || parts.parts[1].id != kPartBoard) return false;
  if (parts.parts[0].at.size() != kBodyBones || parts.parts[1].at.size() != 1 || parts.parts[1].spots.size() < 2) return false;
  std::array<bool, ride::NUM_MODEL_PARTS> there{};
  size_t bones = 0;
  for (const RiderParts::Part& p : parts.parts) {
    if (p.id >= there.size() || std::exchange(there[p.id], true) || p.firstBone != bones || p.parents.size() != p.at.size()) return false;
    for (size_t b = 0; b < p.at.size(); ++b) {
      if (p.parents[b] >= static_cast<i32>(p.firstBone + b) || (p.parents[b] < 0 && bones + b != 0 && p.id != kPartBoard)) return false;
    }
    for (const RiderParts::Spot& s : p.spots) {
      if (s.bone < 0 || static_cast<size_t>(s.bone) >= p.at.size()) return false;
    }
    bones += p.at.size();
  }
  return bones == parts.bones;
}

std::optional<double> ShowoffSeconds(int venue) {
  if (venue < 0 || venue >= static_cast<int>(std::size(ride::gVenueRecords)) || ride::gVenueRecords[venue].ShowoffTime <= 0) return std::nullopt;
  return ride::gVenueRecords[venue].ShowoffTime / 100.0;
}

// A player who can be told what to do.
class Told final : public ride::cPlayer {
public:
  void getControlCmd(ride::tControlCmd* cmd) override {
    cPlayer::getControlCmd(cmd);
    if (command) std::memcpy(static_cast<void*>(cmd), &*command, sizeof(u32));
  }
  std::optional<u32> command;
};

struct RaceStage::Set {
  struct Riding {
    StageRider setup;
    float size = 1.0f;  // times what their bones are given in
    std::unique_ptr<ride::cBoarderHandler> rider;
    Told* player = nullptr;  // the same, for one who has a controller
    ride::cInput input;
    ride::cPadDevice pad;
    t4Vector good = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);  // where they last were
    bool there = true;
    std::vector<RiderWord::Call> calls;  // heard of them elsewhere
    bool wasInAir = false, wasOnRail = false;
    float since = 1e9f;
    Vec3 turnedAt;
    bool putBack = false;     // is being
    int again = 0;            // times in a row at the same place
    float putBackLeft = 0.0f;  // cm to the finish
    ride::cAIPath* from = nullptr;  // the path they set off on
    int laps = 0;                   // and how many rounds were before them
    bool setsOff = false;           // is being put back there, or somewhere else:
    Vec3 goesTo, goesAlong;         // where, and which way
  };

  ride::cRace race;
  std::optional<OwnCourse> own;
  std::optional<MadePaths> made;
  CourseHere course;
  ride::cAnimBankMan banks;
  ride::cPadConfigParser buttons;
  bool hasButtons = false;
  std::vector<std::unique_ptr<Riding>> riders;
  std::vector<std::unique_ptr<Riding>> before;  // as whom those who were taken over rode until then: something of the game's may still look at them
  std::vector<LifeGift> gifts;
  StageRules rules;
  int gate;  // CourseRoute::gate, as the game's code takes it
  bool begun = false;
  // Untracked's paths have no marks for its announcer, as the game holds no races there: where the first rider set off, and
  // whether what a mark after the start and one at the finish have him say is still to come.
  float setOffAt = 0.0f;
  bool remarkStart = false, remarkFinish = false;
  std::vector<Hit> punches;  // got since the last step
  StageCameras cameras;
  // Of each player here, by the game's number for their view (cBoarder::ViewIndex). There is always one, if only to look on.
  struct Seen {
    size_t rider = 0, watched = 0;
  };
  std::vector<Seen> views;
  std::shared_ptr<const PathMarks> marks;  // for the race display
  ride::tThrown thrown;                    // kept for its room

  Set(const Ground& ground, const CourseRoute& route, std::optional<OwnCourse> of, std::span<const StageRider> who, std::span<const StageBank> data, StageCameras files, const std::string& map, const StageRules& r)
      : own(std::move(of)), course(ground, own), rules(r), gate(route.gate), cameras(std::move(files)) {
    race.enter();
    if (!own || !own->paths || own->paths->NumTrackPaths <= 0 || own->paths->NumAIPaths <= 0 || !own->paths->getMainPath()) made.emplace(route, who);
    race.Paths = made ? &made->paths : own->paths;
    race.Course = &course;
    remarkFinish = made && !made->finishes;
    if (own && own->venue == ride::kVenueUntracked && !made) {
      const auto marked = [&](int kind) {
        for (int i = 0; i < race.Paths->NumTrackPaths; ++i) {
          const ride::cEventPath& way = race.Paths->TrackPaths[i];
          if (std::any_of(way.Events, way.Events + way.NumEvents, [&](const ride::tPathEventNode& e) { return e.Type == kind; })) return true;
        }
        return false;
      };
      remarkStart = !marked(ride::PE_StandingRemark), remarkFinish = !marked(ride::PE_FinishLine);
    }
    // Gold, silver and bronze of a showoff (main/raceprogress.cpp). On another game's course those of the easiest here.
    constexpr std::array<int, 3> kMedals[] = {{100000, 50000, 10000}, {90000, 60000, 30000}, {}, {150000, 100000, 75000}, {120000, 80000, 50000}, {150000, 100000, 50000}, {}, {}, {90000, 60000, 40000}};
    const std::array<int, 3>& medals = own && own->venue >= 0 && static_cast<size_t>(own->venue) < std::size(kMedals) ? kMedals[own->venue] : kMedals[ride::kVenueSnowdream];
    std::copy(medals.begin(), medals.end(), race.MedalPoints);
    race.FXRandom.seed(rules.seed);
    race.Mirrored = rules.mirrored;
    race.Rules.Boost = static_cast<int>(rules.modifiers.boost), race.Rules.Speed = rules.modifiers.noTopSpeed, race.Rules.AirGravity = rules.modifiers.airGravity, race.Rules.Size = rules.modifiers.size;
    const int laps = route.laps.rounds;
    marks = MarksOf(*race.Paths, std::max(laps, 1));
    race.Banks = &banks;
    for (const StageBank& b : data) banks.add(b.number, std::shared_ptr<const void>(std::shared_ptr<const void>(), b.data.data()));
    if (!map.empty()) hasButtons = buttons.load(map.c_str(), static_cast<int>(map.size())) != 0;
    race.Random.seed(rules.seed), race.AIRandom.seed(rules.seed);

    const size_t count = std::min(who.size(), static_cast<size_t>(ride::kMaxRiders));
    ride::tRaceRoster& roster = race.GameData.Roster;
    roster.NumPlayers = static_cast<int>(count);
    roster.Laps = std::max(laps, 1);
    roster.Track = static_cast<ride::tVenue>(own ? own->venue : ride::kVenueSnowdream);
    roster.Mode = rules.kind == EventKind::Slopestyle ? ride::kGameModePracticeShowoff : rules.kind == EventKind::Freeride ? ride::kGameModePracticeFreeride
                  : rules.kind == EventKind::Knockdown ? ride::kGameModePracticeKnockdown : ride::kGameModePracticeRace;
    race.NoContact = !rules.collides;
    roster.RandomSeed = roster.AIRandomSeed = static_cast<int>(rules.seed);
    roster.HeatAndCourse = 0;
    roster.Difficulty = std::clamp(rules.difficulty, 0, 2);
    race.AI.NumberOfRidersAllocated = static_cast<int>(count);
    for (size_t i = 0; i < count; ++i) {
      Riding& me = *riders.emplace_back(std::make_unique<Riding>());
      me.setup = who[i];
      Make(i);
      if (who[i].by == MovedBy::Player && views.size() < kMostPlayers) {
        if (views.empty()) race.Game.FocusRider = static_cast<int>(i);
        me.rider->setViewIndex(static_cast<int>(views.size()));
        race.Game.Views[race.Game.NumPlayers++].Rider = static_cast<int>(i);
        views.push_back({i, i});
      }
      Load(me);
    }
    for (const auto& r2 : riders) PutAtStart(*r2);
    for (std::vector<u8>* f : {&cameras.course, &cameras.common}) {
      if (f->empty()) f->assign(sizeof(ride::tCamFileHeader), 0xFF);  // a file with nothing in it
    }
    race.Cameras.Track = cameras.course.data(), race.Cameras.Common = cameras.common.data();
    static_assert(kMostPlayers == ride::cGame::kMostViews);
    if (views.empty() && !riders.empty()) views.push_back({});
    for (size_t v = 0; v < views.size(); ++v) {
      race.addView(static_cast<int>(v));
      ride::cBxCamera* camera = race.Game.getView(static_cast<int>(v))->Camera;
      ride::setCameraRider(camera, riders[views[v].rider]->rider.get()), ride::restartView(camera);
    }
    StepCameras();
  }

  // riders[i], as who moves them has it.
  void Make(size_t i) {
    Riding& me = *riders[i];
    ride::tRaceRoster& roster = race.GameData.Roster;
    const bool computer = me.setup.by == MovedBy::Computer;
    const RiderParts& parts = *me.setup.parts;
    (computer ? race.AI.NumberOfComputersAllocated : race.AI.NumberOfPlayersAllocated) += 1;
    if (computer || rules.plain) race.GameData.setupRacePlayer(static_cast<int>(i), &ride::gRiderRecords[parts.rider]);
    else race.GameData.setupRacePlayer(static_cast<int>(i), &ride::gRiderRecords[parts.rider], parts.rides, std::clamp(rules.abilities, 0.0f, 1.0f), rules.levelBoards);
    ride::tRosterEntry& entry = roster.Players[i];
    entry.Goofy = parts.goofy ? ride::kStanceGoofy : ride::kStanceRegular;
    entry.BoardKind = static_cast<ride::tBoardKind>(parts.kind);  // which every rider here has chosen, the computer's too
    entry.HeadModelId = parts.rider <= ride::kRiderElise ? parts.rider : -1;  // only for whose hair moves by itself
    entry.Scale = me.size = parts.size * rules.modifiers.size;  // another game's rider is as large as they are, whoever they ride as
    if (rules.kind == EventKind::TimeChallenge) entry.StartBoost = 1.0f;  // as SSX Tricky has it; nothing is left of this game's own
    entry.WalksWithoutBoard = rules.running ? ride::kTrue : ride::kFalse;
    if (computer) {
      me.rider = std::make_unique<ride::cComputer>();
    } else {
      auto player = std::make_unique<Told>();
      me.player = player.get();
      me.rider = std::move(player);
    }
    race.AI.Boarders[i] = me.rider.get();
    me.rider->Elsewhere = me.setup.by == MovedBy::Elsewhere;
    me.rider->setEntry(static_cast<int>(i), &entry);
    if (me.player) {
      ride::setDefaults(&me.input, &me.pad);
      me.player->setInput(&me.input, hasButtons ? &buttons : nullptr);
    }
  }

  void Load(Riding& me) {
    const RiderParts& from = *me.setup.parts;
    std::vector<ride::cBoarderModelPart> parts;
    for (const RiderParts::Part& p : from.parts) {
      ride::cBoarderModelPart& to = parts.emplace_back();
      to.IsBlended = p.placed;
      to.Header = {.NumBones = static_cast<int>(p.at.size()), .NumHotSpots = static_cast<int>(p.spots.size()), .PartId = p.id};
      for (size_t b = 0; b < p.at.size(); ++b) {
        ride::tModelBone& bone = to.Bones.emplace_back();
        bone.Part = p.id, bone.Parent = -1;
        bone.Position = ride::t3Vector(p.at[b].x, p.at[b].y, p.at[b].z);
        for (const RiderParts::Part& on : from.parts) {
          const i64 at = static_cast<i64>(p.parents[b]) - static_cast<i64>(on.firstBone);
          if (p.parents[b] >= 0 && at >= 0 && at < static_cast<i64>(on.at.size())) bone.Part = on.id, bone.Parent = static_cast<short>(at);
        }
      }
      for (const RiderParts::Spot& s : p.spots) to.HotSpots.push_back({s.place.x, s.place.y, s.place.z, s.bone});
    }
    static_assert(std::extent_v<decltype(me.rider->DefaultBones)> == kMostBones);
    me.rider->Model.load(parts, me.rider->DefaultBones, me.size);
    ride::initAnimation(me.rider.get());
  }

  // cAI::resetRace, and the end of cPreRaceHandler::OnUpdate.
  void PutAtStart(Riding& me) {
    ride::cBoarder& r = *me.rider;
    constexpr float kClose = 100.0f;  // cm: who starts where the game starts somebody
    const t4Vector at = Place4(me.setup.start);
    ride::cAIPath* path = nullptr;
    float nearest = kClose;
    for (int i = 0; i < 8 && !made; ++i) {
      ride::cAIPath* start = race.Paths->getStartPath(i);
      if (!start) continue;
      const float away = ~(start->getStart() - at);
      if (away < nearest) nearest = away, path = start;
    }
    const bool atGate = path != nullptr;
    if (!path) {
      ride::cAIPath* near[1] = {};
      path = race.Paths->getNearestAIPaths(at, near, 1) > 0 ? near[0] : race.Paths->AIPaths;
    }
    r.setPaths(race.Paths->getMainPath(), path);
    me.from = path;
    r.initAlways();
    if (!atGate) {
      r.putAt(at, t4Vector(0.0f, 0.0f, 0.0f, 0.0f), ssx::same::Atan2(me.setup.direction.y, me.setup.direction.x), 0.0f, 0);
      r.PathParam = r.PrevPathParam = path->intersectPath(r.Position, &r.PathPos, &r.PathDistXY);
      r.setMotionState(ride::MS_Static);
    }
    r.putAtGate(gate);
    r.waitAtGate(gate);
    me.laps = r.LapsLeft;
    r.updateAnimation();
    r.updateSkeleton();
    r.updateCollideInfo();
  }

  // What cAI::updateRace does with the player's view buttons, and what cGame does with the camera in a step.
  void StepCameras() {
    for (size_t v = 0; v < views.size(); ++v) StepCamera(views[v], *race.Game.getView(static_cast<int>(v))->Camera);
  }
  void StepCamera(const Seen& view, ride::cBxCamera& camera) {
    if (Riding& me = *riders[view.rider]; me.player && view.watched == view.rider && race.AI.CurrentAIState == ride::AIS_Race) {
      if (ride::inputCheckExactPressed(&me.input, ride::kIS_CameraToggle)) camera.changeMode();
      camera.setReverseView(ride::inputCheckExact(&me.input, ride::kIS_CameraReverse) ? 1 : 0);
    }
    camera.update();
    if (Finite(ToVec3(camera.Shot.Position)) && std::isfinite(camera.Shot.Yaw + camera.Shot.Pitch + camera.Shot.Roll + camera.Shot.FieldOfView)) return;
    log::Warn("SSX (2000): the camera was nowhere, and starts anew");
    camera.reset();
  }

  // What somebody throws up and trails, as the engine draws it.
  std::shared_ptr<const RiderSpray> Thrown(ride::cBoarderHandler& rider) {
    thrown.Puffs.clear(), thrown.Edges.clear(), thrown.Ribbons.clear();
    race.Graphics.drawTo(&thrown);
    rider.renderEffects();
    race.Graphics.drawTo(nullptr);
    return SprayOf(thrown);
  }

  int ViewOf(size_t rider) const {  // below 0 for none
    const auto found = std::find_if(views.begin(), views.end(), [&](const Seen& v) { return v.rider == rider; });
    return found == views.end() ? -1 : static_cast<int>(found - views.begin());
  }

  bool Mine(const Riding& r) const { return r.setup.by != MovedBy::Elsewhere; }

  void Give(const LifeGift& gift) {
    using Kind = LifeGift::Kind;
    if (gift.rider >= riders.size()) return;
    if (!Mine(*riders[gift.rider])) {  // theirs is worked out elsewhere, but more time is everybody's
      if (gift.kind == Kind::Time || gift.kind == Kind::Checkpoint) race.AI.EventTimer += std::clamp(gift.amount, 0.0f, 3600.0f);
      return;
    }
    ride::cBoarder& r = *riders[gift.rider]->rider;
    if (gift.kind == Kind::Checkpoint) return r.flagEventCheckpointTime(static_cast<int>(std::clamp(gift.amount, 0.0f, 3600.0f)));
    if (r.ControlState == ride::CS_ResetWait) return;
    switch (gift.kind) {
      case Kind::Push:
        r.Velocity += Way4(gift.by, 100.0f);
        if (gift.fallenToo && r.MotionState == ride::MS_Wipeout) riders[gift.rider]->rider->setBodyV(r.Velocity);  // cLapBoostNode::update
        if (r.MotionState == ride::MS_Air) r.AirPredictor.startLaunchIntoAir();
        break;
      case Kind::Upright:  // cZBoostNode::update
        if (r.MotionState == ride::MS_Wipeout) r.putAt(t4Vector(r.Position), t4Vector(r.Velocity), r.Heading, 0.0f, 0);
        break;
      case Kind::Shift: r.Position += Way4(gift.by, 100.0f), r.moveFromCollision(Way4(gift.by, 100.0f)); break;
      case Kind::Move: r.putAt(Place4(gift.place.offset), t4Vector(0.0f, 0.0f, 0.0f, 0.0f), ssx::same::Atan2(gift.place.y.y, gift.place.y.x), 0.0f, 0); break;
      case Kind::Reset: r.resetToPath(kResetHeight); break;
      case Kind::Points: r.flagEventAddPoints(static_cast<int>(gift.amount)); break;
      case Kind::Multiplier: r.flagEventTrickMultiplier(gift.amount); break;
      case Kind::Boost: r.flagEventBoostPowerUp(gift.amount); break;
      case Kind::SpeedBoost: r.extendSpeedBoost(gift.amount), race.Audio.SaySpeedBoost(&r); break;
      case Kind::TrickBoost: r.extendTrickBoost(gift.amount), race.Audio.SayTrickBoost(&r); break;
      case Kind::Shake: break;  // this game's courses don't shake its cameras
      case Kind::Checkpoint: break;  // above
      case Kind::Time: r.flagEventTimeBonus(std::clamp(gift.amount, 0.0f, 3600.0f)); break;  // the event has it already: this shows it
    }
  }

  // What checkOpponentCollisions does for a punch, of which another machine has worked out how hard it is.
  void Punch(const Hit& hit) {
    if (hit.from >= riders.size() || hit.to >= riders.size() || Mine(*riders[hit.from]) || !Mine(*riders[hit.to]) || !riders[hit.from]->there) return;
    ride::cBoarder &from = *riders[hit.from]->rider, &to = *riders[hit.to]->rider;
    constexpr float kReach = 1000.0f;  // cm: what is seen of the others is a little off
    constexpr int kShove = 20, kHits = 6;  // steps, and how often a shove hits in them at most: every third while the arm is out
    ride::tOpponentInfo& last = to.Slots[from.AIIndex];
    if (~(from.Position - to.Position) > kReach) return;
    if (last.FeltTick < race.AI.Tick - kShove) last.FeltTick = race.AI.Tick, last.NumFelt = 0;
    if (++last.NumFelt > kHits) return;
    last.CollideTick = race.AI.Tick;
    const bool punches = std::exchange(from.ElsewherePunches, true);
    if (to.doOpponentCollision(&from, &last, Way4(hit.way), hit.impulse)) to.recordWipeout();
    race.Audio.Punch(&from, &to);
    race.Audio.SayPunch(&to);
    from.ElsewherePunches = punches;
  }

  // Fades out as whoever is lost does (cBoarder::resetToPath), wherever they are.
  void SetOff(Riding& me, Vec3 place, Vec3 direction) {
    if (!Mine(me) || !me.from) return;
    me.setsOff = true, me.goesTo = place, me.goesAlong = direction;
    if (me.rider->ControlState == ride::CS_ResetWait) return;
    me.rider->setMotionState(ride::MS_Static);
    me.rider->setControlState(ride::CS_ResetWait);
  }

  // Once the game has put them on their path again, that is where they are to set off instead: at the start, from where the whole
  // course is before them, or somewhere else on it, on the path nearest to there.
  void BackAtStart(Riding& me) {
    if (!me.setsOff || me.rider->ControlState == ride::CS_ResetWait) return;
    me.setsOff = false;
    ride::cBoarder& r = *me.rider;
    const t4Vector at = Place4(me.goesTo);
    ride::cAIPath* path = me.from;
    if (Length(me.goesTo - me.setup.start) > 0.01f) {
      ride::cAIPath* near[1] = {};
      if (race.Paths->getNearestAIPaths(at, near, 1) > 0) path = near[0];
    }
    r.setPaths(race.Paths->getMainPath(), path);
    r.DistanceLeft = r.MinDistanceLeft = r.TrackPath->BaseDistanceLeft;
    r.LapsLeft = me.laps;
    const float heading = ssx::same::Atan2(me.goesAlong.y, me.goesAlong.x);
    constexpr float kSpeed = 833.33331f;  // cm/s, as cBoarder::putAtPath has it
    const t4Vector way(ssx::same::Cos(heading) * kSpeed, ssx::same::Sin(heading) * kSpeed, 0.0f, 0.0f);
    r.putAt(at, way, heading, kResetHeight, 0);
    r.PathParam = r.PrevPathParam = path->intersectPath(r.Position, &r.PathPos, &r.PathDistXY);
    if (r.ViewIndex >= 0) ride::stopScript(race.Game.getView(r.ViewIndex)->Camera), ride::restartView(race.Game.getView(r.ViewIndex)->Camera);  // the finish has a camera of its own
  }

  // Who was only shown until now is made anew as a computer rider, as those are of another kind in the game (cComputer), and put
  // where they were.
  void TakeOver(size_t i, const TakenOver& from) {
    before.push_back(std::exchange(riders[i], std::make_unique<Riding>()));
    Riding& me = *riders[i];
    me.setup = before.back()->setup;
    me.setup.by = MovedBy::Computer;
    --race.AI.NumberOfPlayersAllocated;
    Make(i);
    Load(me);
    PutAtStart(me);
    if (!begun) return;  // they wait at the gate with everybody
    if (!from.at) return me.rider->launchFromGate();
    ride::cBoarder& r = *me.rider;
    const t4Vector at = Place4(from.at->board.offset), way = Way4(from.at->velocity, 100.0f);
    ride::cAIPath* path = me.from;
    ride::cAIPath* near[1] = {};
    if (race.Paths->getNearestAIPaths(at, near, 1) > 0) path = near[0];
    r.setPaths(race.Paths->getMainPath(), path);
    r.DistanceLeft = r.MinDistanceLeft = r.TrackPath->BaseDistanceLeft;
    r.LapsLeft = std::clamp(from.laps, 0, me.laps);
    const Vec3 faces = Length(from.at->velocity) > 1.0f ? from.at->velocity : from.at->board.y;
    const float heading = ssx::same::Atan2(faces.y, faces.x);
    r.putAt(at, way, heading, 0.0f, 0);
    r.PathParam = r.PrevPathParam = path->intersectPath(r.Position, &r.PathPos, &r.PathDistXY);
    if (rules.kind == EventKind::Knockdown) {
      const Knocks knocks = Knocks::Of(from.points);
      r.RiderMetrix.NumFrags = knocks.hits, r.RiderMetrix.NumDeaths = knocks.falls;
    } else {
      r.RiderMetrix.TotalPoints = static_cast<int>(std::min<u32>(from.points, 0x7FFFFFFF));
    }
    r.updateAnimation();
    r.updateSkeleton();
    r.updateCollideInfo();
    me.good = r.Position;
  }

  // Another game's course may have a gap that its own riders are always fast enough for. Who is put back before the same
  // one over and over is put past it: a bit further ahead every time, as this game does for those who lag behind. Not for
  // pressing the reset button, which would take them down the course without riding.
  void HelpPast(Riding& me) {
    constexpr float kSame = 8000.0f, kFurther = 3000.0f;  // cm
    constexpr int kTries = 2;
    ride::cBoarderHandler& r = *me.rider;
    if (own || std::exchange(me.putBack, r.ControlState == ride::CS_ResetWait) || !me.putBack) return;
    if (me.player && ride::inputCheckExactPressed(me.player->Input, ride::kIS_Reset)) return;
    me.again = std::abs(r.DistanceLeft - me.putBackLeft) < kSame ? me.again + 1 : 0;
    if (me.again == 0) me.putBackLeft = r.DistanceLeft;
    if (me.again > kTries) r.cResetWaitControlState::ResetDistanceLeft = std::max(r.DistanceLeft - kFurther * static_cast<float>(me.again - kTries), 0.0f);
  }

  // What a showoff counts down from. Whoever finishes with none of it left has no points (doFinishEvent), so on another game's
  // course it has to be that event's own, and not that of the course which the roster names in its place.
  double ShowoffTime() const {
    constexpr double kNoLimit = 36000.0;
    return (own ? ShowoffSeconds(race.GameData.Roster.Track) : rules.seconds).value_or(kNoLimit);
  }

  // cCountdownHandler and cRaceHandler.
  void StepRace(RidePhase phase, float waits) {
    ride::cAI& ai = race.AI;
    const bool showoff = race.GameData.Roster.Mode == ride::kGameModePracticeShowoff;
    if (!begun) {
      if (phase == RidePhase::Waiting) {
        ai.CurrentAIState = ride::AIS_Countdown;
        ai.EventTimer = -120.0f * std::max(waits, 0.0f);  // goes up by 2 a tick
      } else {
        begun = true;
        ai.CurrentAIState = ride::AIS_Race;
        ai.EventTimer = showoff ? static_cast<float>(ShowoffTime()) : 0.0f;
        ai.Tick = 0;
        race.Random.seed(rules.seed), race.AIRandom.seed(rules.seed);
        for (const auto& r : riders) r->rider->launchFromGate();
      }
    } else {
      for (const auto& r : riders) {
        if (Mine(*r)) r->rider->updateBoost();
      }
      ride::UpdateGroupAI(ai);
      ride::UpdateRankingPlacement(ai);
      ai.EventTimer = std::max(ai.EventTimer + (showoff ? -1.0f : 1.0f) / 60.0f, 0.0f);
    }
    ++ai.Tick;
  }
};

RaceStage::RaceStage(const Ground& ground, const CourseRoute& route, std::optional<OwnCourse> own, std::span<const StageRider> riders, std::span<const StageBank> banks, StageCameras cameras, const std::string& buttons, const StageRules& rules)
    : set_(std::make_unique<Set>(ground, route, std::move(own), riders, banks, std::move(cameras), buttons, rules)) {}

RaceStage::~RaceStage() {
  set_->race.enter();
  set_->riders.clear();
}

size_t RaceStage::Count() const { return set_->riders.size(); }
void RaceStage::SetButtons(const std::string& buttons) {
  ride::cPadConfigParser read;
  if (buttons.empty() || read.load(buttons.c_str(), static_cast<int>(buttons.size())) == 0) return;
  set_->race.enter();
  set_->buttons = read, set_->hasButtons = true;
  for (const auto& r : set_->riders) {
    if (r->player) r->player->setInput(&r->input, &set_->buttons);
  }
}

void RaceStage::Meet(CourseLife* life) { set_->course.Meet(life); }
void RaceStage::SetOff(size_t rider, Vec3 place, Vec3 direction) {
  set_->race.enter();
  if (rider < set_->riders.size()) set_->SetOff(*set_->riders[rider], place, direction);
}
void RaceStage::Correct(size_t rider, const Correction& to) {
  Set& s = *set_;
  s.race.enter();
  if (rider >= s.riders.size() || !s.Mine(*s.riders[rider])) return;
  ride::cBoarder& r = *s.riders[rider]->rider;
  if (r.ControlState == ride::CS_ResetWait || r.MotionState == ride::MS_Static) return;
  t4Vector by = Way4(to.by, 100.0f), velocity = Way4(to.velocity, 100.0f);
  const float heading = ssx::same::Hypot(to.velocity.x, to.velocity.y) > 1.0f ? ssx::same::Atan2(to.velocity.y, to.velocity.x) : r.Heading;
  if (to.far || (r.MotionState == ride::MS_Wipeout && !to.fallen)) {  // on their feet, as cZBoostNode::update
    if (to.far) ride::resetHandlerEffects(s.riders[rider]->rider.get());
    return r.putAt(r.Position + by, velocity, 0, heading, 0.0f);
  }
  // On the snow it is the ground that says how high they are: lifted off it by a hair they would take off and land every other step.
  constexpr float kOnGround = 30.0f;  // cm
  if (const t4Vector up = r.GroundNormal; r.MotionState == ride::MS_Ground && !to.inAir && std::abs(by * up) < kOnGround) {
    by -= up * (by * up);
    velocity -= up * ((velocity - r.Velocity) * up);
  }
  // And who is in the air but was on the snow comes down to it.
  constexpr float kComesDown = 100.0f;  // cm
  if (r.MotionState == ride::MS_Air && !to.inAir && !to.onRail && std::abs(to.by.z * 100.0f) < kComesDown) {
    by -= Way4({0.0f, 0.0f, to.by.z}, 100.0f);
    velocity += Way4({0.0f, 0.0f, std::min(ToVec3(r.Velocity).z - ToVec3(velocity).z, 0.0f)});
  }
  const float off = ~by, faster = ~(velocity - r.Velocity);
  r.Position += by;
  r.moveFromCollision(by);
  r.Velocity = velocity;
  if (r.MotionState == ride::MS_Wipeout) return s.riders[rider]->rider->moveBody(by), s.riders[rider]->rider->setBodyV(velocity);  // which tumbles by itself
  if (to.turn > 0.0f) r.rotateOrientation(Way4(to.axis), to.turn);
  // A flight goes on from where it was foreseen.
  if (constexpr float kOff = 5.0f, kFaster = 50.0f; r.MotionState == ride::MS_Air && (off > kOff || faster > kFaster)) r.AirPredictor.startLaunchIntoAir();
}

void RaceStage::TakeOver(size_t rider, const TakenOver& from) {
  Set& s = *set_;
  s.race.enter();
  if (rider >= s.riders.size() || s.Mine(*s.riders[rider])) return;
  s.TakeOver(rider, from);
  for (Set::Seen& view : s.views) {
    if (view.watched != rider) continue;
    view.watched = s.riders.size();  // or there is nothing new for Watch
    Watch(rider, view.rider);
  }
}

void RaceStage::Take(const LifeGift& gift) { set_->gifts.push_back(gift); }

// A step of the game's race: cGame::updateBuckets.
void RaceStage::Step(std::span<const RideInput> inputs) {
  Set& s = *set_;
  s.race.enter();
  s.race.Audio.Heard.clear();
  s.race.Audio.Tricks.clear();
  s.race.Blows.clear();
  for (size_t i = 0; i < s.riders.size(); ++i) {
    for (const RiderWord::Call& c : std::exchange(s.riders[i]->calls, {})) s.race.Audio.Heard.push_back({static_cast<ride::eHeard>(c.what), static_cast<int>(i), c.amount, c.number, -1});
  }
  for (const LifeGift& gift : std::exchange(s.gifts, {})) s.Give(gift);
  for (const Hit& hit : std::exchange(s.punches, {})) s.Punch(hit);
  for (const auto& r : s.riders) {
    if (s.Mine(*r)) r->rider->expireAnimation();
  }
  const auto input = [&](size_t i) { return i < inputs.size() ? inputs[i] : RideInput{}; };
  s.StepRace(input(0).phase, input(0).waits);
  for (size_t i = 0; i < s.riders.size(); ++i) {
    Set::Riding& me = *s.riders[i];
    if (!s.Mine(me)) continue;
    const RideInput in = input(i);
    if (me.player) me.pad.read(PadButtons(in), in.left.x, -in.left.y, in.right.x, -in.right.y);
    if (s.begun && in.phase == RidePhase::Finished && me.rider->FinishTime < 0) {
      // cRaceHandler: the announcer calls the time.
      if (i == 0 && s.race.GameData.Roster.Mode == ride::kGameModePracticeShowoff && s.race.AI.EventTimer <= 0.0f) s.race.Audio.SayTimeUp();
      me.rider->doFinishEvent();
      // What the mark at the finish has them say, on a course that has none.
      if (i == 0 && s.remarkFinish && s.race.GameData.Roster.Mode == ride::kGameModePracticeRace) s.race.Audio.SayPathRemark(ride::PE_FinishLine);
    }
    me.rider->update();
    if (i == 0 && s.remarkStart && s.begun && s.race.GameData.Roster.Mode == ride::kGameModePracticeRace) {
      const float left = me.rider->getDistanceLeft();
      s.setOffAt = std::max(s.setOffAt, left);
      if (left < s.setOffAt * 0.96f) s.remarkStart = false, s.race.Audio.SayPathRemark(ride::PE_StandingRemark);
    }
    s.BackAtStart(me);
    s.HelpPast(me);
    // Nothing should make a place out of nothing, but a race shouldn't end by it either.
    if (Finite(ToVec3(me.rider->Position)) && Finite(ToVec3(me.rider->Velocity)) && Finite(ToVec3(me.rider->Forward))) {
      me.good = me.rider->Position;
    } else {
      log::Warn("SSX (2000): rider {} was nowhere (motion {}, control {}), and is put back", i, static_cast<int>(me.rider->MotionState), static_cast<int>(me.rider->ControlState));
      me.rider->putAt(me.good, t4Vector(0.0f, 0.0f, 0.0f, 0.0f), 0.0f, kResetHeight, 0);
    }
  }
  for (const auto& r : s.riders) {
    if (!s.Mine(*r)) continue;
    r->rider->updateAnimation();
    r->rider->updateSkeleton();
    r->rider->updateCollideInfo();
    r->rider->savePrevGridCell();
  }
  for (const auto& r : s.riders) {
    if (!s.Mine(*r) && r->there) r->rider->ride::cBoarderRender::update();
  }
  s.StepCameras();
}

void RaceStage::Place(size_t rider, const RiderState* state, const RiderWord* word) {
  Set& s = *set_;
  if (rider >= s.riders.size() || s.Mine(*s.riders[rider])) return;
  Set::Riding& me = *s.riders[rider];
  ride::cBoarder& r = *me.rider;
  me.there = state != nullptr;
  const t4Vector at = state ? Place4(state->board.offset) : t4Vector(0.0f, 0.0f, 1e7f, 1.0f);  // out of everybody's way
  const t4Vector by = at - r.Position;
  r.Position = at;
  r.SphereTree.ApplyOffset(by);
  constexpr float kJump = 1000.0f;  // cm: further than anybody comes in a step
  if (!state || ~by > kJump) ride::resetHandlerEffects(me.rider.get());
  if (!state) return;
  r.Velocity = Way4(state->velocity, 100.0f), r.Speed = ~r.Velocity;  // what they throw up goes by it
  r.RiderMatrix.Rows[3] = r.BoardMatrix.Rows[3] = r.SurfacePos = at;  // what the camera goes by
  const RiderParts& parts = *me.setup.parts;
  r.DefaultBones[0].Rows[3] = r.DefaultBones[parts.board].Rows[3] = at;
  const bool posed = parts.bones > 0 && state->bones.size() == parts.bones;
  for (size_t b = 0; b < parts.bones && posed; ++b) {  // Show the other way round
    const Placement& from = state->bones[b];
    t4Matrix& to = r.DefaultBones[b];
    const float back = 1.0f / me.size;
    to.Rows[0] = Way4(from.x, back), to.Rows[1] = Way4(from.y, back), to.Rows[2] = Way4(from.z, back), to.Rows[3] = Place4(from.offset);
  }
  if (posed && r.Entry->WalksWithoutBoard) {  // who carries it: where it would lie under them
    r.BoardMatrix.Rows[0] = Way4(state->board.y), r.BoardMatrix.Rows[1] = Way4(state->board.z), r.BoardMatrix.Rows[2] = Way4(state->board.x), r.BoardMatrix.Rows[3] = at;
  } else if (posed) {
    r.BoardMatrix = r.DefaultBones[parts.board];
  }
  if (posed) r.updateCollideInfo();  // for whoever runs into them or shoves them
  r.updateBoardCorners();
  r.Heading = ssx::same::Atan2(-state->board.y.x, state->board.y.y);
  r.Side = Way4(state->board.x), r.Forward = Way4(state->board.y), r.Up = Way4(state->board.z);
  s.race.enter();
  r.updateTrackPath();
  if (s.race.GameData.Roster.Mode == ride::kGameModePracticeKnockdown) {
    const Knocks knocks = Knocks::Of(state->points);
    r.RiderMetrix.NumFrags = knocks.hits, r.RiderMetrix.NumDeaths = knocks.falls;
  } else {
    r.RiderMetrix.TotalPoints = static_cast<int>(std::min(state->points, 99999999u));
  }
  if (!word) return;
  r.MotionState = static_cast<ride::eMotionState>(word->motion);
  r.HitType = word->motion == ride::MS_Air || word->sinceTouch > 0.05f ? ride::kHITTYPE_NONE : ride::kHITTYPE_TERRAIN;
  r.GroundNormal = Way4(state->board.z);
  r.HasTrickBoost = posed && word->trickBoost, r.ElsewhereSpins = word->spins;
  constexpr float kBoosts[] = {0.0f, 0.5f * kBoostMedium, 0.5f * (kBoostMedium + kBoostHigh), 1.0f};
  r.BoostWarp = posed ? kBoosts[std::clamp(word->boosts, 0, 3)] : 0.0f;
  r.Brake.set(static_cast<float>(word->brakes));
  r.ElsewherePunches = word->punches, r.ElsewhereWaits = word->waits;
  if (word->finished && r.FinishTime < 0) r.FinishTime = s.race.AI.Tick;
  r.SurfaceType = word->surface;
  r.SlipDir = t4Vector(ssx::same::Cos(word->slip), ssx::same::Sin(word->slip), 0.0f, 0.0f);
  r.DigForce = word->dig, r.Lean.X = word->lean, r.LastLandSpeed = word->landSpeed;
  me.rider->setInAirSec(word->sinceTouch);
  me.calls = word->calls;
  if (!word->shows) return;
  const RiderWord::Display& d = word->display;
  r.BoostPowerBar = d.boost, r.IsRidingFakie = d.fakie;
  static_assert(std::tuple_size_v<decltype(d.events)> == std::extent_v<decltype(ride::cRiderMetrix::Messages)>);
  for (size_t i = 0; i < d.events.size(); ++i) {
    ride::tScoreMessage& e = r.RiderMetrix.Messages[i];
    e.set(d.events[i].type, d.events[i].value, d.events[i].lasts);
    e.Time = d.events[i].since;
  }
  std::snprintf(r.RiderMetrix.Text, sizeof(r.RiderMetrix.Text), "%s", d.trick.c_str());
}

bool RaceStage::Here(size_t rider) const { return rider < set_->riders.size() && set_->Mine(*set_->riders[rider]); }

RiderWord RaceStage::Word(size_t rider) const {
  Set& s = *set_;
  s.race.enter();
  ride::cBoarderHandler& r = *s.riders[rider]->rider;
  RiderWord w;
  w.motion = r.MotionState;
  w.finished = r.FinishTime >= 0, w.waits = r.hasFinishedWaiting() != 0, w.punches = r.isPunching();
  w.trickBoost = r.HasTrickBoost != 0, w.spins = r.ControlState == ride::CS_Spin;
  w.boosts = r.SpeedBoostSec > 0.0f || r.BoostWarp > kBoostHigh ? 3 : r.BoostWarp > kBoostMedium ? 2 : r.BoostWarp > 0.0f ? 1 : 0;
  w.brakes = r.Brake.X > 0.7f ? 1 : r.Brake.X < -0.7f ? -1 : 0;
  w.surface = r.SurfaceType;
  w.slip = ssx::same::Atan2(r.SlipDir.Vector.Y, r.SlipDir.Vector.X), w.dig = r.DigForce, w.lean = r.Lean.X, w.landSpeed = r.LastLandSpeed;
  w.sinceTouch = r.getInAirSec();
  for (const ride::tHeard& h : s.race.Audio.Heard) {
    if (h.Rider == static_cast<int>(rider)) w.calls.push_back({static_cast<int>(h.What), h.Number, h.Amount});
  }
  RiderWord::Display& d = w.display;
  d.boost = r.BoostPowerBar, d.fakie = r.IsRidingFakie;
  for (size_t i = 0; i < d.events.size(); ++i) {
    const ride::tScoreMessage& e = r.RiderMetrix.Messages[i];
    d.events[i] = {e.Type, e.Value, e.Duration, e.Time};
  }
  d.trick.assign(r.RiderMetrix.Text, strnlen(r.RiderMetrix.Text, sizeof(r.RiderMetrix.Text)));
  w.shows = true;
  return w;
}

std::vector<RaceStage::Hit> RaceStage::TakeHits() {
  std::vector<Hit> all;
  for (const ride::cRace::tBlow& b : std::exchange(set_->race.Blows, {})) all.push_back({static_cast<size_t>(b.From), static_cast<size_t>(b.To), b.Impulse, ToVec3(b.Direction)});
  return all;
}

// Felt at the next step, so that it is heard with it.
void RaceStage::Punched(const Hit& hit) { set_->punches.push_back(hit); }

void RaceStage::Show(size_t rider, RiderState& state) {
  Set& s = *set_;
  s.race.enter();
  Set::Riding& me = *s.riders[rider];
  ride::cBoarder& r = *me.rider;
  const RiderParts& parts = *me.setup.parts;
  if (s.Mine(me)) me.rider->poseModel();  // the board, the head, hair and the like, as cBoarderHandler::renderEffects does first
  const auto axes = [](const t4Matrix& m) { return Placement{ToVec3(m.Rows[0]), ToVec3(m.Rows[1]), ToVec3(m.Rows[2]), ToVec3(m.Rows[3]) * kMetres}; };
  // The board lies along x with its top up along y; the engine wants its front along y and its top along z.
  // Who runs carries it, and is still where it would be.
  const Placement lies = axes(r.Entry->WalksWithoutBoard ? r.BoardMatrix : r.DefaultBones[parts.board]);
  const Vec3 front = Dot(lies.x, ToVec3(r.Forward)) < 0.0f ? lies.x * -1.0f : lies.x;
  state.board = {Cross(front, lies.y), front, lies.y, lies.offset};
  state.bones.resize(parts.bones);
  state.shapes.clear();
  for (size_t b = 0; b < parts.bones; ++b) {
    Placement& to = state.bones[b];
    to = axes(r.DefaultBones[b]);
    to.x = to.x * me.size, to.y = to.y * me.size, to.z = to.z * me.size;
  }
  state.velocity = ToVec3(r.Velocity) * kMetres;
  state.fallen = r.MotionState == ride::MS_Wipeout, state.gettingUp = r.MotionState == ride::MS_WipeoutRecover;
  state.inAir = r.MotionState == ride::MS_Air;
  state.onRail = r.MotionState == ride::MS_Railslide;
  state.through = r.FinishTime >= 0;
  if (state.inAir != me.wasInAir || state.onRail != me.wasOnRail) me.wasInAir = state.inAir, me.wasOnRail = state.onRail, me.since = 0.0f, me.turnedAt = state.board.offset;
  else me.since += 1.0f / 60.0f;
  state.flight.since = me.since, state.flight.turnedAt = me.turnedAt;
  // Where the game expects them to come down.
  state.flight.landsIn = state.inAir && std::isfinite(r.AirPredictor.AirTimeLeft) ? std::max(r.AirPredictor.AirTimeLeft, 0.0f) : 0.0f;
  state.flight.landsAt = ToVec3(r.AirPredictor.GuessLandPosition) * kMetres;
  if (!Finite(state.flight.landsAt)) state.flight.landsIn = 0.0f, state.flight.landsAt = {};
  state.points = static_cast<u32>(std::max(r.RiderMetrix.TotalPoints, 0));
  if (s.race.GameData.Roster.Mode == ride::kGameModePracticeKnockdown) {
    const auto count = [](int n) { return static_cast<u16>(std::clamp(n, 0, 0xFFFF)); };
    state.points = Knocks{count(r.RiderMetrix.NumFrags), count(r.RiderMetrix.NumDeaths)}.Points();
  }
  state.fade = std::clamp(r.FadeAlpha, 0.0f, 1.0f), state.seen = std::clamp(r.Opacity, 0.0f, 1.0f);
  // The deeper the board is in the snow, up to 5 cm, the paler its shadow (cBoarderHandler::render).
  state.boardShadow = r.MotionState == ride::MS_Ground && std::isfinite(r.SnowOffset) ? 1.0f - std::clamp(-r.SnowOffset, 0.0f, 5.0f) / 5.0f : 1.0f;
  state.spray = me.there ? s.Thrown(*me.rider) : nullptr;
  auto show = std::make_shared<RideShow>();
  show->score = r.RiderMetrix;
  show->score.Rider = nullptr;
  show->control = r.ControlState, show->surface = r.SurfaceType;
  show->fakie = r.IsRidingFakie, show->goofy = r.Entry->Goofy != ride::kStanceRegular;
  show->boost = r.BoostPowerBar;
  show->left = r.getDistanceLeft(), show->whole = r.getTotalPathDistance();
  show->waited = r.hasFinishedWaiting() != 0;
  show->venue = s.own ? s.own->venue : -1;
  show->marks = s.marks;
  RideShow::Sounding& heard = show->sounding;
  heard.motion = r.MotionState;
  heard.slip = ride::asVector3(r.SlipDir), heard.dig = r.DigForce, heard.lean = r.Lean.X, heard.landSpeed = r.LastLandSpeed;
  heard.pathHeading = r.PathHeading, heard.sinceTouch = me.rider->getInAirSec();
  heard.airTotal = r.AirPredictor.TotalAirTime, heard.airNow = r.AirPredictor.CurAirTime;
  heard.airLeft = r.AirPredictor.AirTimeLeft, heard.airApex = r.AirPredictor.ApexTimeLeft;
  heard.ranking = r.RaceRanking, heard.finishTime = r.FinishTime;
  heard.rider = r.Entry->RiderRecord, heard.speaker = r.Entry->Speaker;
  std::copy(std::begin(r.Slots), std::end(r.Slots), heard.slots.begin());
  if (rider == 0) {
    show->heard = s.race.Audio.Heard, show->tricks = s.race.Audio.Tricks;
  }
  state.details = std::move(show);
}

void RaceStage::Watch(size_t rider, size_t player) {
  Set& s = *set_;
  const int view = s.ViewOf(player);
  if (view < 0 || rider >= s.riders.size() || std::exchange(s.views[static_cast<size_t>(view)].watched, rider) == rider) return;
  s.race.enter();
  ride::cBxCamera& camera = *s.race.Game.getView(view)->Camera;
  ride::setCameraRider(&camera, s.riders[rider]->rider.get());
  ride::stopScript(&camera);
  camera.IsReplay = rider != player;
  camera.setMode(rider != player ? ride::kCamMode_Replay : ride::kCamMode_ChaseNear);  // as startReplayCamera
  ride::restartView(&camera);
}

// nextReplayCamera.
void RaceStage::NextCamera(size_t player) {
  Set& s = *set_;
  const int view = s.ViewOf(player);
  if (view < 0) return;
  s.race.enter();
  ride::cBxCamera& camera = *s.race.Game.getView(view)->Camera;
  if (!camera.IsReplay) return;
  int mode = camera.getMode() + 1;
  if (mode > ride::kCamMode_Replay) mode = ride::kCamMode_ChaseBoard;
  if (mode == ride::kCamMode_ChaseEyes) ++mode;
  ride::stopScript(&camera);
  camera.setMode(mode);
  ride::restartView(&camera);
}

const char* RaceStage::CameraName(size_t player) const {
  const int view = set_->ViewOf(player);
  switch (view < 0 ? static_cast<int>(ride::kCamMode_Replay) : static_cast<int>(set_->race.Game.getView(view)->Camera->getMode())) {
    case ride::kCamMode_ChaseBoard: return "Board camera";
    case ride::kCamMode_ChaseFar: return "Far camera";
    case ride::kCamMode_ChaseOver: return "Overhead camera";
    case ride::kCamMode_Replay: return "Course cameras";
    default: return "Close camera";
  }
}

// cBoarderHandler::renderEffects: the flash of a boost that starts. The game has it in none of its split screens.
float RaceStage::LastPicture() const {
  const Set& s = *set_;
  if (s.views.size() != 1 || s.views[0].watched >= s.riders.size()) return 0.0f;
  return std::clamp(static_cast<float>(s.riders[s.views[0].watched]->rider->BoostPulse.X), 0.0f, 0.99f);
}

// cGame::updateViews.
bool RaceStage::View(size_t player, CameraView& view) const {
  const int number = set_->ViewOf(player);
  if (number < 0) return false;
  const ride::tCamShot& shot = *set_->race.Game.getView(number)->Camera->getShot();
  view.position = ToVec3(shot.Position) * kMetres;
  view.yaw = shot.Yaw, view.pitch = shot.Pitch, view.roll = shot.Roll;  // both turn to the right (cGame::updateViews)
  // The game's angle is what a 4:3 picture shows across; ours is what any shows up and down.
  view.fieldOfView = 2.0f * std::atan(std::tan(std::clamp(shot.FieldOfView * 0.5f, 0.054831136f, 1.3962634f)) * 0.75f);
  return true;
}

online::Riders::Motors RaceStage::Rumble(size_t player) const {
  if (player >= set_->riders.size() || !set_->riders[player]->player) return {};
  const ride::cPadMotors& motors = set_->riders[player]->player->Motors;
  return {static_cast<float>(motors.LargeMotor) / 255.0f, static_cast<float>(motors.SmallMotor)};
}

void RaceStage::Follow(size_t rider, std::optional<u32> command) {
  if (rider < set_->riders.size() && set_->riders[rider]->player) set_->riders[rider]->player->command = command;
}

void RaceStage::Put(size_t rider, const RideLine& l) {
  Set& s = *set_;
  s.race.enter();
  ride::cBoarder& r = *s.riders[rider]->rider;
  const auto place = [](Vec3 v) { return t4Vector(v.x, v.y, v.z, 1.0f); };
  const auto way = [](Vec3 v) { return t4Vector(v.x, v.y, v.z, 0.0f); };
  s.race.AI.Tick = l.tick;
  const t4Vector by = place(l.place) - r.Position;
  r.Position = place(l.place);
  r.moveFromCollision(way(l.place - ToVec3(place(l.place) - by)));
  r.Rotation = ride::tquat(l.turn[3], l.turn[0], l.turn[1], l.turn[2]);
  r.updateOrientationImplicit();
  r.Velocity = way(l.velocity);
  r.GroundNormal = way(l.normal), r.DampGroundNormal = way(l.dampNormal), r.SlipDir = way(l.slip), r.DigDir = way(l.dig);
  r.SurfaceType = l.surface, r.IsRidingFakie = l.fakie;
  const auto slide = [](auto& to, Vec3 v) { to.X = v.x, to.Y = v.y, to.Z = v.z; };
  slide(r.Lean, l.lean), slide(r.Crouch, l.crouch), slide(r.Brake, l.brake);
  r.BoostWarp = l.boostWarp, r.TimeWarp = l.timeWarp, r.SpeedBoostSec = l.speedBoost, r.TrickBoostSec = l.trickBoost, r.BoostPowerBar = l.boost, r.SnowOffset = l.snow;
  r.KneeOffset = l.knee, r.TerminalVelocity = l.topSpeed, r.SpinAngle = l.spin, r.FlipAngle = l.flip, r.LeanAngle = l.leaning, r.RideHeight = l.height, r.LaunchAmount = l.launch;
  r.Heading = l.heading, r.PathParam = l.path, r.DistanceLeft = l.left;
  if (r.MotionState != l.motion) r.setMotionState(static_cast<ride::eMotionState>(l.motion));
  if (r.ControlState != l.control) r.setControlState(l.control);
}

RideLine RaceStage::Line(size_t rider) const {
  const Set& s = *set_;
  const ride::cBoarder& r = *s.riders[rider]->rider;
  RideLine l;
  l.tick = s.race.AI.Tick, l.rider = static_cast<int>(rider), l.motion = r.MotionState, l.control = r.ControlState, l.surface = r.SurfaceType, l.fakie = r.IsRidingFakie, l.goofy = r.IsGoofyStance;
  l.place = ToVec3(r.Position), l.front = ToVec3(r.Forward), l.up = ToVec3(r.Up), l.velocity = ToVec3(r.Velocity);
  l.normal = ToVec3(r.GroundNormal), l.dampNormal = ToVec3(r.DampGroundNormal), l.slip = ToVec3(r.SlipDir), l.dig = ToVec3(r.DigDir);
  l.turn = {r.Rotation.X, r.Rotation.Y, r.Rotation.Z, r.Rotation.W};
  l.lean = {r.Lean.X, r.Lean.Y, r.Lean.Z}, l.crouch = {r.Crouch.X, r.Crouch.Y, r.Crouch.Z}, l.brake = {r.Brake.X, r.Brake.Y, r.Brake.Z};
  l.boostWarp = r.BoostWarp, l.timeWarp = r.TimeWarp, l.speedBoost = r.SpeedBoostSec, l.trickBoost = r.TrickBoostSec, l.boost = r.BoostPowerBar, l.snow = r.SnowOffset;
  l.knee = r.KneeOffset, l.topSpeed = r.TerminalVelocity, l.spin = r.SpinAngle, l.flip = r.FlipAngle, l.leaning = r.LeanAngle, l.height = r.RideHeight, l.launch = r.LaunchAmount;
  l.heading = r.Heading, l.path = r.PathParam, l.left = r.DistanceLeft;
  l.commandFor = r.CommandState, l.command = r.LastCommand;
  return l;
}

}  // namespace ssx::online::ssx1
