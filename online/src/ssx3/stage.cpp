#include "stage.h"

#include "course_picture.h"
#include "course_world.h"
#include "things.h"
#include "ubers.h"

#include "ai/airpredictor.h"
#include "visualfx/renderstateman.h"
#include "visualfx/fxworld.h"
#include "ai/dangerman.h"
#include "ai/focusbox.h"
#include "core/arena.h"
#include "intersect/bxnash.h"
#include "intersect/worldsphtree.h"
#include "world/chunkresolve.h"
#include "replay/replaycache.h"
#include "ai/computer.h"
#include "ai/rideranim.h"
#include "ai/ridermetrix.h"
#include "be/beintbagt.h"
#include "bx/math3d.h"
#include "camera/cameracontroller.h"
#include "confman/cmphysics.h"
#include "eamath.h"
#include "input/input.h"
#include "input/inputmap.h"
#include "input/inputpad.h"
#include "intersect/intersectinfo.h"
#include "intersect/overlaplist.h"
#include "intersect/riderspheretree.h"
#include "intersect/worldinttypes.h"
#include "intersect/worldrider.h"
#include "object/railmodifier.h"
#include "object/spline3d.h"
#include "path/pathsys.h"
#include "util/surfprop.h"
#include "wscript/wscriptman.h"

#include "ssx/core/log.h"
#include "ssx/online/content.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <type_traits>

namespace ssx::online::ssx3::game {
void InitTerminalVelocityTable();
}

namespace ssx::online::ssx3 {
namespace {

using online::Vec3;
static_assert(static_cast<int>(online::GroundKind::Count) == game::eST_Num && static_cast<int>(online::GroundKind::OffTrack) == game::eST_Impassable);

// ---- The course, as the game asks about it

// For a course that isn't the game's own world (another game's): what the game's code asks of its world, from the
// course's ground. An SSX 3 course is the game's own (course_world.h).
class Nash final : public game::cBXNash {
public:
  explicit Nash(const online::Ground& ground) : ground_(ground) {
    patches_.resize(ground.Count());
    for (u32 i = 0; i < patches_.size(); ++i) {
      const online::GroundPatch& from = ground.Patch(i);
      enum : int { Resets = 2, Landing = 8, Boosts = 0x10, Lip = 0x20 };  // tIntersectInfo::isPatch...
      patches_[i].m_sSurfaceType = static_cast<short>(from.kind);
      patches_[i].m_sSurfaceFlags = static_cast<short>((from.resets ? Resets : 0) | (from.landing ? Landing : 0) | (from.boosts ? Boosts : 0) | (from.lip ? Lip : 0));
      patches_[i].m_RID = game::tResourceID(0, i);
    }
  }
  bool isWorld() const override { return false; }
  void Meet(online::CourseLife* life) { life_ = life; }

  void metObject(int rider, const game::t4Vector& velocity, game::tIntersectInfo& info) override {
    const size_t i = info.Inst ? static_cast<size_t>(info.Inst->m_RID.m_Index) : kStill;
    if (!life_ || !still_ || i >= kStill || info.Inst != &still_[i]) return;
    const online::LifeAnswer answer = life_->Met({.rider = static_cast<size_t>(rider), .solid = solidOf_[i], .place = Three(info.Ipos) * kMetres, .normal = Three(info.Inorm),
                                                  .depth = info.Iparam * kMetres, .velocity = Three(velocity) * kMetres});
    constexpr int kSilent = 0x2000;
    shapes_[i].Mesh[0].Mass = answer.mass;
    if (!answer.there) shapes_[i].Mesh[0].Flags = 0, still_[i].m_iFlags |= kSilent;
    givesWay_[i] = answer.givesWay;
  }
  bool givesWay(const game::tInstanceRecord* instance) const override {
    return still_ && instance >= still_ && instance < still_ + kStill && givesWay_[static_cast<size_t>(instance - still_)];
  }

  // This game takes whatever is touched on a rail for something that stands across it, as its own rails are kept clear.
  bool isByRails(const game::tInstanceRecord* instance) const override {
    return still_ && instance >= still_ && instance < still_ + kStill && ground_.Shape(static_cast<u32>(solidOf_[static_cast<size_t>(instance - still_)])).byRails;
  }

  int terrainIntersect(game::cWorldIntersectType& test, game::tIntersectInfo* info, int max, game::tIntHint*) override {
    int count = 0;
    if (const auto* line = dynamic_cast<const game::cWorldLine*>(&test)) {
      hits_.clear();
      ground_.Hits(Three(line->p0) * kMetres, Three(line->p0 + line->dp) * kMetres, hits_);
      for (const online::GroundHit& hit : hits_) {
        if (count == max) break;
        Found(hit, info[count++]);
      }
    } else if (Touching(test)) {
      const Vec3 floor = test.useRejectNormal ? Three(test.rejectNormal) : Vec3{};
      touches_.clear();
      ground_.TouchesGround(body_, floor, touches_);
      for (const online::Touch& touch : touches_) {
        if (count == max) break;
        game::tIntersectInfo& to = info[count++];
        Found(touch, to);
        OnPatch(touch.patch, to);
      }
    }
    return count;
  }

  int staticObjectIntersect(game::cWorldIntersectType& test, game::tIntersectInfo* info, int max, bool) override {
    int count = 0;
    if (const auto* line = dynamic_cast<const game::cWorldLine*>(&test)) {
      hits_.clear();
      ground_.HitsThings(Three(line->p0) * kMetres, Three(line->p0 + line->dp) * kMetres, hits_);
      for (const online::GroundHit& hit : hits_) {
        if (count == max) break;
        game::tIntersectInfo& to = info[count];
        Found(hit, to);
        Still(0.0f, hit.solid, count++, to);
      }
    } else if (Touching(test)) {
      touches_.clear();
      ground_.TouchesThings(body_, touches_);
      for (const online::Touch& touch : touches_) {
        if (count == max) break;
        game::tIntersectInfo& to = info[count];
        Found(touch, to);
        Still(touch.bounce, touch.solid, count++, to);
      }
    }
    return count;
  }

  int splineIntersect(const game::t4Vector& point, game::tIntersectInfo* info, unsigned int flags, float radius) override {
    // Only SSX 3's own courses say where a hand can be planted, and there nearly every rail is such a place (506 of 540 on
    // three of them). So on another game's, every rail that can be ridden is one.
    constexpr unsigned int kRail = 1, kHandplant = 2;
    constexpr int kSlippery = 4;
    online::RailHit hit;
    if ((flags & (kRail | kHandplant)) == 0 || !ground_.NearestRail(Three(point) * kMetres, radius * kMetres, hit, {})) return 0;
    const online::CourseRail& rail = ground_.Rail(hit.rail);
    info->Init();
    info->Ipos = Four(hit.place * 100.0f, 1.0f);
    info->Inorm = Four(hit.direction);
    info->Iparam = online::Length(hit.place * 100.0f - Three(point));
    info->Stype = static_cast<int>(rail.kind);
    spline_.m_RID = game::tResourceID(0, hit.rail);
    spline_.m_iFlags = static_cast<int>(kRail | kHandplant) | (rail.slippery ? kSlippery : 0) | (rail.reach > 0.0f ? 0 : game::tSplineRecord::kAnotherGames);
    spline_.m_eSurfaceType = info->Stype;
    info->Spline = &spline_;
    return 1;
  }

private:
  void OnPatch(u32 patch, game::tIntersectInfo& to) {
    if (patch >= patches_.size()) return;
    to.Stype = patches_[patch].m_sSurfaceType;
    to.Patch = &patches_[patch];
  }
  void Found(const online::GroundHit& hit, game::tIntersectInfo& to) {
    to.Init();
    to.HitType = game::kHITTYPE_TERRAIN;
    to.Ipos = Four(hit.place * 100.0f, 1.0f), to.Inorm = Four(hit.normal), to.Ivel = Four(hit.velocity * 100.0f);
    to.Iparam = hit.along, to.u = hit.u, to.v = hit.v;
    OnPatch(hit.patch, to);
  }
  static void Found(const online::Touch& touch, game::tIntersectInfo& to) {
    to.Init();
    to.HitType = game::kHITTYPE_TERRAIN;
    to.Ipos = Four(touch.place * 100.0f, 1.0f), to.Inorm = Four(touch.normal), to.Ivel = Four(touch.velocity * 100.0f);
    to.Iparam = touch.depth * 100.0f;
  }
  // Every other thing is solid and doesn't give way, unless the course's own game says so (metObject). Its records are the world's kind (in the arena, which they are
  // referred to in).
  void Still(float bounce, i32 solid, int index, game::tIntersectInfo& to) {
    constexpr short kSolid = 1;
    if (!still_) {
      game::port::arena_reserve(kWorldArena);
      still_ = static_cast<game::tInstanceRecord*>(game::port::arena_calloc(kStill, sizeof(game::tInstanceRecord)));
      shapes_ = static_cast<game::tInstCollideRecord*>(game::port::arena_calloc(kStill, sizeof(game::tInstCollideRecord)));
    }
    const size_t i = static_cast<size_t>(index) % kStill;
    std::memset(&still_[i], 0, sizeof(still_[i]));
    std::memset(&shapes_[i], 0, sizeof(shapes_[i]));
    solidOf_[i] = solid, givesWay_[i] = false;
    shapes_[i].Mesh[0] = {.Mass = 1000.0f, .Elasticity = bounce, .Flags = kSolid, .SurfaceType = -1};
    still_[i].m_RID = game::tResourceID(0xFF, static_cast<unsigned int>(i));  // no section has that number
    still_[i].m_pCollideRecord = &shapes_[i].Collide;
    to.HitType = game::kHITTYPE_MODEL;
    to.Patch = nullptr, to.Stype = -1;
    to.Inst = &still_[i], to.Mesh = 0;
    to.SphTree = nullptr;
  }
  // The balls of a body that count now.
  bool Touching(const game::cWorldIntersectType& test) {
    if (const auto* things = dynamic_cast<const game::cWorldSphTree*>(&test)) {
      // Something on the course: only its whole size.
      if (!things->st || !things->st->treeInfo) return false;
      rolling_.assign(1, {Three(things->st->transCenter) * kMetres, things->st->GetRadius() * kMetres});
      body_ = {rolling_[0], rolling_};
      return true;
    }
    const auto* rider = dynamic_cast<const game::cWorldRider*>(&test);
    return rider && rider->st && Touching(*rider->st);
  }
  bool Touching(const game::cRiderSphereTree& tree) {
    size_t count = 0;
    for (int i = 0; i < tree.listLen && count < balls_.size(); ++i) {
      if ((tree.sphMask >> i & 1) == 0) continue;
      balls_[count++] = {Three(tree.sphList[i].cen) * kMetres, tree.sphList[i].rad * kMetres};
    }
    body_ = {{Three(tree.boundCen) * kMetres, tree.boundRad * kMetres}, {balls_.data(), count}, true};
    return count > 0;
  }

  const online::Ground& ground_;
  std::vector<game::tPatchRecord> patches_;
  std::vector<online::GroundHit> hits_;
  std::vector<online::Touch> touches_;
  std::array<online::Ball, 16> balls_;
  std::vector<online::Ball> rolling_;
  online::Body body_;
  static constexpr size_t kStill = 64;
  game::tInstanceRecord* still_ = nullptr;
  game::tInstCollideRecord* shapes_ = nullptr;
  std::array<i32, kStill> solidOf_{};  // which of the ground's each stands for
  std::array<bool, kStill> givesWay_{};
  online::CourseLife* life_ = nullptr;
  game::tSplineRecord spline_{};
};

// ---- The way down, as the game's paths

struct PathParts {
  std::vector<game::cPath::tPathNode> nodes;
  std::vector<game::tPathEventNode> events;
};

void FillPath(const online::RouteLine& line, game::cPath& path, PathParts& parts) {
  parts.nodes.clear(), parts.events.clear();
  Vec3 low = line.points.front(), high = low;
  float whole = 0.0f;  // cPath::getLength
  for (size_t i = 1; i < line.points.size(); ++i) {
    const Vec3 a = line.points[i - 1], b = line.points[i];
    const float length = std::max(line.along[i] - line.along[i - 1], 1e-4f);
    const Vec3 way = (b - a) * (1.0f / length);
    game::cPath::tPathNode& node = parts.nodes.emplace_back();
    node.Dir = game::t3Vector(way.x, way.y, way.z);
    whole += node.Len = length * 100.0f;
    low = {std::min(low.x, b.x), std::min(low.y, b.y), std::min(low.z, b.z)};
    high = {std::max(high.x, b.x), std::max(high.y, b.y), std::max(high.z, b.z)};
  }
  for (const online::RouteMark& mark : line.marks) {
    using Kind = online::RouteMark::Kind;
    game::tPathEventNode& event = parts.events.emplace_back();
    event.Arg = 0;
    const int kmh = static_cast<int>(std::lround(std::clamp(mark.speed, 0.0f, 1000.0f) * 3.6f));
    switch (mark.kind) {
      case Kind::Jump:
        event.Type = game::PE_Jump;
        event.Arg = kmh << 4 | (mark.ontoPipe ? 8 : 0) | (mark.ontoRail ? 4 : 0) | (mark.spins ? 2 : 0) | (mark.flips ? 1 : 0);
        break;
      case Kind::ResetFrom: event.Type = game::PE_ResetZoneStart; break;
      case Kind::ResetTo: event.Type = game::PE_ResetZoneEnd; break;
      case Kind::Fork: event.Type = game::PE_Fork; break;
      case Kind::Speed: event.Type = game::PE_SpeedZone, event.Arg = kmh; break;
      case Kind::Rail: event.Type = game::PE_Railslide; break;
      case Kind::Press: event.Type = game::PE_BoardPress, event.Arg = mark.back ? 1 : -1; break;
      case Kind::Checkpoint: case Kind::Lap: case Kind::Finish: parts.events.pop_back(); continue;  // a checkpoint is a gift of the event's (Take)
    }
    event.ParamStart = mark.from * 100.0f, event.ParamEnd = online::MarkEnd(line, mark, 100.0f, whole);
  }
  const auto three = [](Vec3 v) { return game::t3Vector(v.x * 100.0f, v.y * 100.0f, v.z * 100.0f); };
  path.NumNodes = static_cast<int>(parts.nodes.size()), path.Nodes = parts.nodes.data();
  path.NumEvents = static_cast<int>(parts.events.size()), path.Events = parts.events.data();
  path.Start = three(line.points.front());
  path.MinBound = three(low), path.MaxBound = three(high);
}

// A line's word for computer riders (decodePathAttributes and SpeedLimitConvert, which counts in 20 km/h).
int Attributes(const online::RouteLine& line) {
  const bool most = line.fastest < 1e6f;
  const float limit = most ? line.fastest : line.slowest;
  const int rule = most ? 0 : line.slowest > 0.0f ? 3 : std::clamp(static_cast<int>(std::lround(line.worth * 3.0f)), 1, 2);
  return (line.easy ? 8 : 0) | (line.medium ? 4 : 0) | (line.hard ? 2 : 0) | (line.shortcut ? 1 : 0) | rule << 4 | std::clamp(static_cast<int>(std::lround(limit * 3.6f / 20.0f)), 0, 6) << 7;
}

online::RouteLine Straight(Vec3 from, Vec3 way, float length) {
  online::RouteLine line;
  line.points = {from, from + way * length};
  line.along = {0.0f, length};
  return line;
}

// ---- The controls

// Like the game's own, for where there is no install to read them from.
bool IsControls(const std::string& text) { return text.find("CruiseTurn") != std::string::npos && text.find("ResetPath") != std::string::npos; }

std::string OwnControls() {
  std::string text;
  const char* const buttons[] = {"Select", "Start", "L3", "R3", "DPadR", "DPadL", "DPadU", "DPadD", "Triangle", "Circle", "Cross", "Square",
                                 "L1", "R1", "L2", "R2", "RStickL", "RStickR", "RStickU", "RStickD", "LStickL", "LStickR", "LStickU", "LStickD"};
  const auto says = [&](std::string name, std::string what) { text += std::move(name) + " = " + std::move(what) + ";\n"; };
  for (size_t i = 0; i < std::size(buttons); ++i) says(buttons[i], "Button" + std::to_string(i));
  says("Across", "LStickR - LStickL"), says("Along", "LStickU - LStickD");
  says("PadAcross", "DPadR - DPadL"), says("PadAlong", "DPadU - DPadD");
  says("CruiseTurn", "MAX(DPadR, LStickR) - MAX(DPadL, LStickL)"), says("CruiseCrouch", "MAX(DPadU, LStickU)"), says("CruiseBrake", "MAX(DPadD, LStickD)");
  says("BoardPress", "RStickU - RStickD"), says("BoardPivot", "RStickR - RStickL");
  says("AttackLeft", "MAX(L1, L2)"), says("AttackRight", "MAX(R1, R2)");
  for (const char* name : {"PrewindTurn", "RailBalance", "HandplantBalance", "AirAdjRotLR"}) says(name, "Across");
  for (const char* name : {"GateAnticipate", "AirAdjRotFB"}) says(name, "Along");
  for (const char* name : {"PrewindSpin", "RailSpin", "Spin"}) says(name, "PadAcross");
  for (const char* name : {"PrewindFlip", "Flip"}) says(name, "PadAlong");
  for (const char* name : {"LateSpin", "CameraInGameTurn", "CameraInGamePitch", "CameraInGameZoom", "CameraInGameNext"}) says(name, "0");
  says("WipeoutRecover", "Square.pressed"), says("BoostPressed", "Square.pressed"), says("BoostHeld", "Square"), says("Tweak", "Square");
  says("JumpPressed", "Cross.pressed"), says("JumpHeld", "Cross"), says("Handplant", "Circle"), says("OllieHeld", "R3"), says("ResetPath", "Select.pressed");
  const auto held = [&](std::string name, u32 which) {
    const char* const grips[] = {"L1", "L2", "R1", "R2"};
    std::string all;
    for (u32 i = 0; i < 4; ++i) all += std::string(i > 0 ? " && " : "") + ((which >> i & 1) != 0 ? "" : "!") + grips[i] + ".held";
    says(std::move(name), std::move(all));
  };
  constexpr u32 kTogether[] = {1, 2, 4, 8, 3, 5, 9, 6, 10, 12, 7, 11, 13, 14, 15};  // one, two, three and all four of them
  for (size_t i = 0; i < std::size(kTogether); ++i) held("Trick" + std::to_string(i + 1), kTogether[i]);
  for (u32 i = 0; i < 4; ++i) held("UberGrind" + std::to_string(i + 1), 1u << i);
  return text;
}

struct FreeMap {
  void operator()(game::cInputMap* map) const {
    map->purge();
    delete map;
  }
};

// The controller as the game numbers its buttons.
std::array<float, 24> Buttons(const online::RideInput& in) {
  using enum online::PadButton;
  constexpr float kPulled = 0.4f;  // of a trigger
  const auto down = [&](online::PadButton b) { return in.Down(b) ? 1.0f : 0.0f; };
  const auto part = [](float v) { return std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 0.0f; };
  return {down(Back), 0.0f, down(LeftStick), down(RightStick), down(Right), down(Left), down(Up), down(Down),
          down(North), down(East), down(South), down(West), down(LeftShoulder), down(RightShoulder),
          in.leftTrigger > kPulled ? 1.0f : 0.0f, in.rightTrigger > kPulled ? 1.0f : 0.0f,
          part(-in.right.x), part(in.right.x), part(in.right.y), part(-in.right.y), part(-in.left.x), part(in.left.x), part(in.left.y), part(-in.left.y)};
}

// Which of the peaks it goes down (1 to 3), for an event down a whole peak; otherwise 0.
int PeakOf(std::string_view courseId) {
  const std::string_view code = courseId.substr(std::min(courseId.rfind('/') + 1, courseId.size()));
  if (online::ContentGame(courseId) != "ssx3" || code.size() != 5 || !code.starts_with("PEAK") || code[4] < '1' || code[4] > '3') return 0;
  return code[4] - '0';
}

// The locations that an event down a whole peak goes through, from its top (the sections are PeakLegs' in content.cpp).
// Nothing for what goes anywhere, or stays in one.
std::vector<int> LocationsOf(std::string_view courseId, online::EventKind kind) {
  using namespace game;
  const int peak = PeakOf(courseId);
  if (!peak || kind == online::EventKind::Freeride) return {};
  if (kind == online::EventKind::Slopestyle && peak == 1) return {kLOCATION_ABC1, kLOCATION_HUB_A, kLOCATION_ASS1};
  if (kind == online::EventKind::Slopestyle && peak == 2) return {kLOCATION_DBC2, kLOCATION_HUB_D, kLOCATION_DSS2};
  std::vector<int> all{kLOCATION_HUB_A, kLOCATION_ARA1, kLOCATION_HUB_B, kLOCATION_BRA2};
  if (peak >= 2) all.insert(all.begin(), {kLOCATION_HUB_D, kLOCATION_DRA4});
  if (peak == 3) all.insert(all.begin(), {kLOCATION_EBC3, kLOCATION_HUB_E, kLOCATION_ERA5, kLOCATION_HUB_C, kLOCATION_CRA3});
  else all.insert(all.begin(), peak == 1 ? kLOCATION_ABC1 : kLOCATION_DBC2);
  return all;
}

}  // namespace

// Which of the game's courses it is (the backcountry one a peak event begins on), or the first for another game's.
game::eBELocationID LocationOf(std::string_view courseId) {
  if (const int peak = PeakOf(courseId)) return static_cast<game::eBELocationID>(game::kLOCATION_ABC1 + peak - 1);
  if (courseId.ends_with("/MOUNTAIN")) return game::kLOCATION_EBC3;  // from the top of all of it
  constexpr std::array<std::string_view, 17> kCodes{"ARA1", "BRA2", "CRA3", "DRA4", "ERA5", "ASS1", "DSS2", "ESS3", "ABA1", "CBA2", "EBA3", "BHP1", "CHP2", "EHP3", "ABC1", "DBC2", "EBC3"};
  static_assert(kCodes.size() == static_cast<size_t>(game::kLOCATION_HUB_A));
  const std::string_view code = courseId.substr(std::min(courseId.rfind('/') + 1, courseId.size()));
  const auto at = std::find(kCodes.begin(), kCodes.end(), code);
  return online::ContentGame(courseId) == "ssx3" && at != kCodes.end() ? static_cast<game::eBELocationID>(at - kCodes.begin()) : game::kLOCATION_ARA1;
}

// The backcountry has no starting gate, and neither has an event down a whole peak, which starts there.
bool HasGate(game::eBELocationID at) {
  return at != game::kLOCATION_ABC1 && at != game::kLOCATION_DBC2 && at != game::kLOCATION_EBC3;
}

int AbilityOnPeak(game::eBELocationID location) {
  const game::eBEPeakID peak = game::PeakOfLocation(location);
  return peak == game::kPEAK_3 ? 7 : peak == game::kPEAK_2 ? 4 : 1;
}

namespace {

constexpr int kDebounce = 3;  // steps in which a button keeps still before the game believes it

}  // namespace

// On a course that isn't the game's own world the wind is the course's: that of the race entered last (Stage::Enter).
const online::Ground* gWindGround = nullptr;

bool game::onlineWind(float x, float y, float& speed, float& rotation, float& part) {
  const online::CourseWind* here = gWindGround ? gWindGround->WindAt({x * kMetres, y * kMetres, 0.0f}) : nullptr;
  if (!here) return false;
  speed = here->speed * 3.6f, rotation = here->direction * 180.0f / std::numbers::pi_v<float>, part = 1.0f - std::exp(-here->blendRate / 60.0f);
  return true;
}

bool game::onlineGroundColour(const game::t4Vector& at, game::tARGB& colour) {
  GroundKind kind;
  Vec3 seen;
  if (!gWindGround || !gWindGround->Under(Three(at) * kMetres, kind, seen)) return false;
  colour = game::tARGB(0.5f, seen.x * 0.55f, seen.y * 0.535f, seen.z * 0.55f);  // ColourScale
  return true;
}

struct Stage::Set {
  Set(const online::Ground& ground) : ground(ground), plain(ground) {
    const online::CourseDetails* details = ground.Details();
    if (details && std::string_view(details->GameId()) == "ssx3") scene = static_cast<const SceneThings*>(details);
  }
  const online::Ground& ground;
  const SceneThings* scene = nullptr;  // null for another game's course
  game::cSSXApp app{};
  game::cAppMan clock;  // the race's: a tick a step, 60 a second
  game::cGame game{};
  game::cGameModeMan mode{};
  game::cGameViewMan views{};
  game::cCameraTriggerMan zones{};  // of the camera
  game::cAI ai{};
  game::cSurfPropCache surfaces;
  game::cBucketMan buckets;
  // The AI's (ai/ai.cpp): what is near riders, and what is dangerous.
  std::unique_ptr<game::cFocusMan> focus;
  std::unique_ptr<game::cDangerMan> danger;
  std::unique_ptr<CourseWorld> world;  // the game's own, loaded for one of its courses and empty for another game's
  Nash plain;                          // what another game's course is to the game's code
  // The paths.
  game::cPathSys paths{};
  std::vector<game::cAIPath> lines;
  std::vector<game::cTrackPath> ways;
  std::vector<PathParts> parts;
  std::vector<game::tPathStartpoint> starts;  // each rider's
  std::vector<online::RouteLine> route;       // the ways again, for riders who are carried
  bool known = true;  // whether the course says which way it goes
  // Without that: where to go back to, which is the last but one of the places ridden over without trouble.
  Vec3 goodPlace, goodWay, nextPlace, nextWay;
  int goodAt = 0;
  // The controls.
  std::unique_ptr<game::cInputMap, FreeMap> map;
  struct Controls {
    game::cInputPad pad;
    game::cInput input;
    game::cPadDevice device;  // what shakes
  };
  std::vector<std::unique_ptr<Controls>> controls;  // each rider's; only the players' are used
};

void Stage::Enter() const {
  game::SSXApp = app_;
  game::cAppMan::TheAppMan = &set_->clock;
  gWindGround = &set_->ground;
  game::cBENewRaceInterface::newRace.cGameMode = mode_, game::cBENewRaceInterface::newRace.cGameEvent = event_;
  moves_->Use();
  if (set_->world) set_->world->Use();
}

void Stage::SetControls(const std::string& controls) {
  if (!IsControls(controls)) return;
  Enter();
  std::unique_ptr<game::cInputMap, FreeMap> map(game::loadInputMap(controls.data(), static_cast<int>(controls.size())));
  if (!map) return;
  for (const auto& c : set_->controls) c->input.setMap(map.get());
  set_->map = std::move(map);
}

void Stage::StreamIn(Vec3 at, float times) {
  Enter();
  if (set_->world) set_->world->StreamIn(Four(at * 100.0f, 1.0f), times);
}

Stage::Stage(const online::Ground& ground, const online::CourseRoute& route, Vec3 start, Vec3 direction, bool filmed)
    : Stage(ground, route, {}, std::array<StageRider, 1>{StageRider{nullptr, start, direction}}, "", filmed) {}

Stage::Stage(const online::Ground& ground, const online::CourseRoute& route, std::string_view courseId, std::span<const StageRider> riders, const std::string& controls, bool filmed, const StageRules& rules)
    : rules_(rules), set_(std::make_unique<Set>(ground)), app_(&set_->app) {
  riders = riders.first(std::min(riders.size(), kMostRiders));
  std::fill(std::begin(app_->PaintedSection), std::end(app_->PaintedSection), -1);
  for (const StageRider& r : riders) {
    if (!moves_) moves_ = r.moves;
  }
  if (!moves_) moves_ = PlainMoves();
  const Vec3 start = riders.empty() ? Vec3{} : riders[0].start, direction = riders.empty() ? Vec3{0, 1, 0} : riders[0].direction;
  Set& s = *set_;
  app_->Game = &s.game, app_->GameModeMan = &s.mode, app_->Paths = &s.paths;
  s.game.AI = &s.ai, s.game.Nash = &s.plain, s.game.SurfProps = &s.surfaces;
  if (s.scene) s.zones.Triggers = &s.scene->CameraZones();
  s.game.CameraTriggers = &s.zones;
  app_->Buckets = &s.buckets;
  s.buckets.init(9), s.buckets.setsortflag(1);
  Enter();
  static const bool ready = (game::InitTerminalVelocityTable(), true);
  (void)ready;
  s.surfaces.init();
  s.ai.Random.seed(rules.seed);  // chance comes the same for everybody
  game::worldRandom().seed(rules.seed);  // for the things on the course too
  s.focus = std::make_unique<game::cFocusMan>();
  s.danger = std::make_unique<game::cDangerMan>(&s.ai);
  s.ai.FocusMan = s.focus.get(), s.ai.DangerMan = s.danger.get();
  s.ai.State = game::AIS_PreRace;

  app_->Location = LocationOf(courseId);
  app_->Current = -1;
  app_->Difficulty = rules.difficulty;
  app_->Modifiers = rules.modifiers;
  app_->Mirrored = rules.mirrored;
  app_->Knockdown = rules.kind == online::EventKind::Knockdown;
  app_->NoContact = !rules.collides, app_->OwnCollectables = !rules.sharesCollectables;
  for (auto& feelings : app_->Aggression) std::fill(std::begin(feelings), std::end(feelings), game::tBERelationDB{game::kAGG_NEUTRAL, game::kAGG_NONE, 0});
  s.ai.RaceRankType = app_->Knockdown ? game::AI_RR_Knocks : game::AI_RR_DistToFinish;
  s.ai.CountdownTicksLeft = 180;

  // The kind of course: the game goes by its number for the halfpipes'.
  size_t pipe = 0;
  for (u32 i = 0; i < ground.PatchCount(); ++i) pipe += ground.Patch(i).halfpipe;
  s.game.CourseSection = pipe * 4 > ground.PatchCount() ? game::kLOCATION_BHP1 : app_->Location;
  // A slopestyle event is played as the game has it on that kind of course: a superpipe in a pipe, big air on its courses.
  if (rules.kind == online::EventKind::Slopestyle) {
    const std::string_view code = online::ContentGame(courseId) == "ssx3" ? courseId.substr(courseId.rfind('/') + 1) : std::string_view{};
    if (s.game.CourseSection == game::kLOCATION_BHP1) mode_ = game::kGAMEMODE_HALFPIPE, event_ = game::kGAMEEVENT_SUPERPIPE;
    else if (code.size() == 4 && code.substr(1, 2) == "BA") mode_ = game::kGAMEMODE_BIGAIR, event_ = game::kGAMEEVENT_BIGAIR;
    else mode_ = game::kGAMEMODE_SLOPESTYLE, event_ = game::kGAMEEVENT_SLOPESTYLE;
    Enter();
  }
  // Down a whole peak: the game's peak race (a time challenge), or for points its showoff.
  if (const int peak = PeakOf(courseId)) {
    const bool points = rules.kind == online::EventKind::Slopestyle;
    mode_ = points ? game::kGAMEMODE_PNTSCHALLENGE : game::kGAMEMODE_TIMECHALLENGE;
    event_ = (points ? game::kGAMEEVENT_POINTS_PEAK1 : game::kGAMEEVENT_TIME_PEAK1) + peak - 1;
    Enter();
  }
  // Anywhere on the mountain, as in the game's Conquer the Mountain between its events.
  if (rules.kind == online::EventKind::Freeride) {
    mode_ = game::kGAMEMODE_FREERIDE, event_ = game::kGAMEEVENT_FREERIDE;
    Enter();
  }
  // An SSX 3 course is the game's own world, loaded by its code as it is for the race. Should that fail, it is ridden
  // as any other game's course is.
  if (s.scene) {
    std::string error;
    route_ = LocationsOf(courseId, rules.kind);
    const int location = PeakOf(courseId) ? static_cast<int>(app_->Location) : s.scene->Location();
    s.world = CourseWorld::Open(s.scene->WorldPath(), location >= 0 ? location : static_cast<int>(app_->Location), s.game, s.ai, &error, s.scene->WorldStreamHeld());
    if (s.world) s.game.Nash = &s.world->Nash();
    else log::Warn("SSX Online: SSX 3's world can't be loaded ({}); the course is ridden without it", error);
  }
  if (!s.world) s.world = CourseWorld::Empty(s.game, s.ai);

  // The way down. Without one there are a line ahead to face along, and a short one to be put back on.
  s.known = route.Known() && !route.lines.empty();
  const Vec3 ahead = online::Normalised(direction);
  std::vector<online::RouteLine> plain;
  if (!s.known) plain = {Straight(start, ahead, 1e4f), Straight(start, ahead, 10.0f)}, plain[0].resets = false;
  const std::vector<online::RouteLine>&lines = s.known ? route.lines : plain, &ways = s.known ? route.ways : plain;
  const size_t wayCount = s.known ? ways.size() : 1;
  s.lines.resize(lines.size()), s.ways.resize(wayCount), s.parts.resize(lines.size() + wayCount);
  for (size_t i = 0; i < lines.size(); ++i) {
    FillPath(lines[i], s.lines[i], s.parts[i]);
    s.lines[i].PathAttributes = Attributes(lines[i]), s.lines[i].IsResetPath = lines[i].resets;
  }
  for (size_t i = 0; i < wayCount; ++i) {
    FillPath(ways[i], s.ways[i], s.parts[lines.size() + i]);
    s.ways[i].BaseDistanceLeft = s.known ? ways[i].left * 100.0f : 1e6f;
  }
  if (s.known) s.route = route.ways;
  s.paths.NumAIPaths = static_cast<int>(s.lines.size()), s.paths.AIPaths = s.lines.data();
  s.paths.NumTrackPaths = static_cast<int>(s.ways.size()), s.paths.TrackPaths = s.ways.data();
  const auto nearest = [&](auto& paths, Vec3 from) {
    auto* best = &paths.front();
    float least = 1e37f;
    for (auto& path : paths) {
      game::t4Vector at;
      float away = 0.0f;
      path.intersectPath(Four(from * 100.0f, 1.0f), at, away, true);
      if (away < least) least = away, best = &path;
    }
    return best;
  };
  s.starts.resize(riders.size());
  for (size_t i = 0; i < riders.size(); ++i) {
    const Vec3 from = riders[i].start * 100.0f, way = online::Normalised(riders[i].direction);
    game::tPathStartpoint& at = s.starts[i];
    at = {};
    at.Type = game::kPATH_START_Default, at.Arg = static_cast<int>(i);
    at.Pos = game::t3Vector(from.x, from.y, from.z);
    at.Dir = game::t3Vector(way.x, way.y, way.z);
    at.InitTrackPath = nearest(s.ways, riders[i].start), at.InitAIPath = nearest(s.lines, riders[i].start);
  }
  s.paths.NumStartpoints = static_cast<int>(s.starts.size()), s.paths.Startpoints = s.starts.data();
  s.goodPlace = s.nextPlace = start * 100.0f;
  s.goodWay = s.nextWay = ahead;

  const std::string text = IsControls(controls) ? controls : OwnControls();
  s.map.reset(game::loadInputMap(text.data(), static_cast<int>(text.size())));

  riders_.reserve(riders.size());
  for (const StageRider& r : riders) {
    const size_t most = std::min<size_t>(rules.courseOnly ? rules.players : riders.size(), game::cGameViewMan::kMostViews);
    const bool seen = filmed && views_.size() < most && (r.by == online::MovedBy::Player || rules.courseOnly);
    Add(r, seen);
    if (!seen) continue;
    const int number = static_cast<int>(views_.size());
    game::BXsrand(1);  // the shaking is the same each time
    View& view = views_.emplace_back();
    view.camera = std::make_unique<game::cCamera>(number);
    view.camera->init(game::EA::Math::kPi / 4.0f, 30.0f, 30000.0f, number, riders_.back().rider.get());  // cGameViewMan
    view.rider = riders_.size() - 1;
    s.views.Views[number] = view.camera.get(), s.views.NumViews = number + 1;
    s.views.View = s.views.Views[0];
    s.game.ViewMan = &s.views;
  }
  s.ai.InitGroupAI();
  if (s.world && views_.size() > 1) s.world->KeepAll();
  if (rules_.courseOnly) {
    for (Riding& r : riders_) r.rider->Given = &given_;
    if (!riders_.empty()) riders_[0].rider->Leads = true;
    for (View& view : views_) riders_[view.rider].rider->Leads = true, view.eye.position = start;
    Enter();  // the world is there since the last time
    PointCameras();
  }
  if (s.world) {
    // Where the one who is looked at starts (nobody is put there before the race's first step).
    const auto looked = std::find_if(riders_.begin(), riders_.end(), [](const Riding& r) { return r.setup.by == online::MovedBy::Player; });
    if (!riders_.empty()) s.world->StreamIn(Four((looked != riders_.end() ? *looked : riders_[0]).setup.start * 100.0f, 1.0f));
    s.world->Begin();
    waited_ = false;
  }
  for (size_t i = 0; i < riders_.size(); ++i) {
    if (riders_[i].setup.by == online::MovedBy::Elsewhere) Place(i, nullptr);
  }
}

// cAI::InitPlayers, cAI::initComputerRiders and cRider::loadRider.
void Stage::Add(const StageRider& setup, bool filmed) {
  riders_.emplace_back();
  set_->controls.push_back(std::make_unique<Set::Controls>());
  set_->ai.NumberOfRidersAllocated = static_cast<int>(riders_.size());
  Make(riders_.size() - 1, setup, filmed ? static_cast<int>(views_.size()) : -1);
}

void Stage::Make(size_t number, const StageRider& setup, int view) {
  using online::MovedBy;
  Set& s = *set_;
  const int index = static_cast<int>(number);
  Riding& me = riders_[number];
  me.setup = setup;
  if (!me.setup.moves) me.setup.moves = PlainMoves();
  const RiderMoves& moves = *me.setup.moves;

  const Build& build = moves.Who();
  me.size = build.size;
  app_->Build[index] = {.CharacterID = build.who, .Voice = build.voice >= 0 ? build.voice : build.who, .Scale = build.size, .IsGoofy = build.goofy, .Weight = build.weight,
                        .Stats = {}};
  app_->AngerPulses = moves.AngerPulses();
  for (const Build::Effect& e : build.effects) app_->Build[index].Bolts.push_back({e.kind, {e.places[0], e.places[1]}});
  // As cComputer::setAttributeLevels, unless something else was chosen for the players.
  const int byPeak = AbilityOnPeak(game::SSXApp->Location);
  game::cBEStatInterface().setStatLevel(index, setup.by != MovedBy::Computer && rules_.abilities > 0 ? rules_.abilities : byPeak);
  game::initDefaultUberVariants(game::cBELibrary::getCharacterID(index), &app_->UberChoices[index]);
  for (const int grab : UberGrabs()) {
    if (const int chosen = build.ubers.second[static_cast<size_t>(grab)]; IsUber(grab, chosen)) app_->UberChoices[index].Slots[grab].UberVar[1] = static_cast<unsigned char>(chosen);
  }

  game::cComputer* computer = nullptr;
  if (setup.by == MovedBy::Computer) {
    auto made = std::make_unique<game::cComputer>(false);
    computer = made.get();
    me.rider = std::move(made);
    ++s.ai.NumberOfComputersAllocated;
  } else {
    me.rider = std::make_unique<game::cPlayer>();
  }
  game::cPlayer* r = me.rider.get();
  s.ai.Riders[index] = r;
  r->setAIIndex(index);
  r->setViewIndex(view);  // who has a view has their tricks kept for the race display, too
  r->Elsewhere = setup.by == MovedBy::Elsewhere;
  r->IsOurs = !r->Elsewhere;
  r->Local = !r->Elsewhere;
  Set::Controls& controls = *s.controls[number];
  controls.input.setPad(&controls.pad), controls.input.setMap(s.map.get());
  const std::array<float, 24> still{};
  for (int i = 0; i < kDebounce; ++i) controls.pad.update(static_cast<int>(still.size()), still.data());
  r->setInput(&controls.input, setup.by == MovedBy::Player ? &controls.device : nullptr);
  r->addFocusBox();
  r->addRiderMetrix();
  if (computer) {
    computer->setAttributeLevels();
    computer->updateRiderDifficulty();
  }

  auto* model = new game::cAnimModel;
  const Skeleton& skeleton = moves.Bones();
  model->init(static_cast<int>(skeleton.parts.size()), 1);
  me.bones.resize(skeleton.parts.size()), me.shapes.resize(skeleton.parts.size());
  for (size_t i = 0; i < skeleton.parts.size(); ++i) {
    const SkeletonPart& part = skeleton.parts[i];
    me.bones[i].resize(part.bones.size());
    for (size_t k = 0; k < part.bones.size(); ++k) std::memcpy(&me.bones[i][k], part.bones[k].data(), sizeof(game::tMdfBone));
    me.shapes[i].assign(part.shapes.begin(), part.shapes.end());
    model->addModelPart(part.id, me.bones[i].data(), static_cast<int>(me.bones[i].size()), me.shapes[i].data(), static_cast<int>(me.shapes[i].size()));
  }
  model->compile(false);
  r->loadRider(model);
  r->setBoostMode(rules_.modifiers.BoostMode);
  if (rules_.kind == online::EventKind::TimeChallenge) r->setInitialBoost(1.0f);  // as cAI::applyPlayerRulesCustom, and as SSX Tricky has it
  r->setWipeoutRecoveryMode(rules_.modifiers.RecoveryMode);
  for (game::tOpponentInfo& other : r->Opponents) other = {}, other.XYDist = 1.0e10f;  // until cAI::InitGroupAI
  r->initAlways();
  // Down a whole peak the game puts riders where its path starts, riding (cRider::initAlways); a race here starts from a
  // countdown, so they wait at the start as at a gate until it is over.
  if (mode_ == game::kGAMEMODE_TIMECHALLENGE || mode_ == game::kGAMEMODE_PNTSCHALLENGE || mode_ == game::kGAMEMODE_FREERIDE) {
    r->setMotionState(game::MS_Static);
    r->setControlState(game::CS_Gate);
    r->Velocity = game::t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
  }
  // Where there is no gate they sit on the snow until it begins, as the game has it for who waits there for a mission
  // (cRider::initForMission).
  if (!HasGate(app_->Location)) {
    r->setControlState(game::CS_Void);
    r->RiderHandler->setIsSitting();
    r->setControlState(game::CS_Gate);
  }
  // Standing as they will be, from the first picture on.
  r->updateAnimation(1.0f);
  r->updateSkeleton();
  r->AnimModel->buildSkelMatrices();
}

Stage::~Stage() {
  Enter();
  picture_.reset();
  set_->game.ViewMan = nullptr;
  views_.clear();
  riders_.clear();
  before_.clear();
  set_->world.reset();  // the things on it take themselves off the buckets
  set_->ai.FocusMan = nullptr, set_->ai.DangerMan = nullptr;
  if (game::SSXApp == app_) game::SSXApp = nullptr;
  if (game::cAppMan::TheAppMan == &set_->clock) game::cAppMan::TheAppMan = nullptr;
}

online::CoursePicture* Stage::Picture(rhi::Device& device) {
  if (!picture_ && set_->world && set_->world->Loaded()) {
    picture_ = std::make_unique<GamePicture>(
        device, *set_->world, [this] { Enter(); },
        [this](size_t view, float& nearCm, float& farCm) {
          if (const game::cCamera* c = Camera(view)) nearCm = c->Near, farCm = c->Far;
        });
  }
  return picture_.get();
}

bool Stage::DrawsCourse() const { return set_->world && set_->world->Loaded(); }

int Stage::PeakEvent() const {
  const int peak = event_ - game::kGAMEEVENT_TIME_PEAK1;
  return peak >= 0 && peak < 6 ? peak : -1;
}

int Stage::ShownEvent() const {
  if (event_ >= game::kGAMEEVENT_TIME_PEAK1 && event_ < game::kGAMEEVENT_POINTS_PEAK1) return game::kGAMEEVENT_RIVALTIME;
  if (event_ >= game::kGAMEEVENT_POINTS_PEAK1 && event_ < game::kGAMEEVENT_POINTS_PEAK1 + 3) return game::kGAMEEVENT_RIVALPOINTS;
  return event_;
}

// Who doesn't wait for a start sets off riding, wherever they are: on the snow, or through the air above it.
void Stage::StartOnTheCourse(game::cRider& r, const game::t4Vector& place, const game::t4Vector& way) {
  game::tIntersectInfo info;
  game::cWorldLine down(place + game::t4Vector::ZAxis * 50.0f, place - game::t4Vector::ZAxis * 100.0f, 0.5f, game::kIntPrecision_High);
  const bool onSnow = app_->Game->Nash->terrainIntersect(down, info, nullptr) >= 0.0f;
  r.setControlState(game::CS_Cruise);
  r.setMotionState(game::MS_Ground);
  r.putAt(place, way, onSnow ? 0.0f : -1.0f, onSnow ? game::kAID_CruiseFwd : game::kAID_AirCycle);
  r.cleanupAfterPutAt(false);
  if (!onSnow) {  // as cRider::initAlways has it for who jumps out of a helicopter
    r.setMotionState(game::MS_Air);
    r.setControlState(game::CS_NaturalAir);
    r.RiderMetrix->evTakeoff(false, false);
  }
}

void Stage::SetOff(size_t rider, Vec3 place, Vec3 direction) {
  if (rider >= riders_.size() || riders_[rider].setup.by == online::MovedBy::Elsewhere) return;
  Enter();
  constexpr float kAbove = 100.0f;  // cm, about as high as the game's own places to be put back at
  game::cPlayer& r = *riders_[rider].rider;
  riders_[rider].setsOffIn = set_->scene ? set_->scene->LocationAt(place) : -1;
  // Several may be on their way at once.
  app_->OnStartOver = [this](const game::cRider& who, const game::t4Vector& at) {
    const auto found = std::find_if(riders_.begin(), riders_.end(), [&](const Riding& me) { return me.rider.get() == &who; });
    if (found == riders_.end()) return;
    const int leads = found == riders_.begin() ? 0 : found->rider->getViewIndex();  // the mountain is loaded around the players here
    if (leads >= 0 && set_->world) set_->world->GoTo(found->setsOffIn, at, leads);
  };
  r.StartsAt = Four(place * 100.0f + Vec3{0.0f, 0.0f, kAbove}, 1.0f), r.StartsAlong = Four(online::Normalised(direction));
  r.StartsOver = true;
  if (r.getControlState() == game::CS_Reset) return;
  app_->Current = static_cast<int>(rider);
  (void)r.checkForReset(true, game::eAR_None);
  app_->Current = -1;
}

void Stage::Correct(size_t rider, const online::Correction& to) {
  if (rider >= riders_.size() || riders_[rider].setup.by == online::MovedBy::Elsewhere) return;
  Enter();
  game::cPlayer& r = *riders_[rider].rider;
  if (r.getControlState() == game::CS_Reset || r.getMotionState() == game::MS_Static) return;
  game::t4Vector by = Four(to.by * 100.0f), velocity = Four(to.velocity * 100.0f);
  const bool fallen = r.getMotionState() == game::MS_Wipeout;
  app_->Current = static_cast<int>(rider);
  if (to.far || (fallen && !to.fallen)) {
    const Vec3 way = online::Length(to.velocity) > 1.0f ? online::Normalised(to.velocity) : Three(r.getFront());
    StartOnTheCourse(r, r.Orientation.P + by, Four(way));
    r.Velocity = velocity;
  } else {
    // On the snow it is the ground that says how high they are: lifted off it by a hair they would take off and land every other step.
    constexpr float kOnGround = 30.0f;  // cm
    if (const game::t4Vector up = r.GroundNormal; r.getMotionState() == game::MS_Ground && !to.inAir && std::abs(by * up) < kOnGround) {
      by -= up * (by * up);
      velocity -= up * ((velocity - r.Velocity) * up);
    }
    // And who is in the air but was on the snow comes down to it.
    constexpr float kComesDown = 100.0f;  // cm
    if (r.getMotionState() == game::MS_Air && !to.inAir && !to.onRail && std::abs(by.z) < kComesDown) {
      by.z = 0.0f;
      velocity.z = std::min<float>(velocity.z, r.Velocity.z);
    }
    const float off = ~by, faster = ~(velocity - r.Velocity);
    r.moveFromCollision(by);
    r.Velocity = velocity;
    if (!fallen && to.turn > 0.0f) {
      r.rotateOrientation(Four(to.axis), to.turn);
    }
    // A flight goes on from where it was foreseen.
    constexpr float kOff = 5.0f, kFaster = 50.0f;
    if (r.getMotionState() == game::MS_Air && (off > kOff || faster > kFaster)) r.AirPredictor->startLaunchIntoAir(r.getPosition(), r.getVelocity(), std::max(static_cast<float>(r.TerminalVelocity), static_cast<float>(~r.Velocity)));
  }
  app_->Current = -1;
}

// Who was only shown until now is made anew as a computer rider, as those are of another kind in the game (cComputer), and put
// where they were.
void Stage::TakeOver(size_t rider, const online::TakenOver& from) {
  using online::MovedBy;
  if (rider >= riders_.size() || riders_[rider].setup.by != MovedBy::Elsewhere || rules_.courseOnly) return;
  Enter();
  Set& s = *set_;
  StageRider setup = riders_[rider].setup;
  setup.by = MovedBy::Computer;
  app_->Current = static_cast<int>(rider);
  {
    game::cPlayer& was = *riders_[rider].rider;
    s.ai.FocusMan->removebox(was.FocusBox);
    delete std::exchange(was.FocusBox, nullptr);
  }
  before_.push_back(std::exchange(riders_[rider], Riding{}));
  Make(rider, setup, -1);
  Riding& me = riders_[rider];
  game::cPlayer& r = *me.rider;
  for (size_t i = 0; i < riders_.size(); ++i) {
    if (i == rider) continue;
    const bool there = riders_[i].setup.by != MovedBy::Elsewhere || riders_[i].there;
    for (auto [of, other] : {std::pair{rider, i}, {i, rider}}) {
      riders_[of].rider->Opponents[other] = {};
      riders_[of].rider->Opponents[other].IsValid = there, riders_[of].rider->Opponents[other].IsHuman = riders_[other].rider->isHuman();
      riders_[of].rider->Opponents[other].XYDist = 1.0e10f;
    }
  }
  if (from.at && s.ai.State != game::AIS_Countdown) {
    const Vec3 way = online::Length(from.at->velocity) > 1.0f ? online::Normalised(from.at->velocity) : from.at->board.y;
    me.began = true;
    StartOnTheCourse(r, Four(from.at->board.offset * 100.0f, 1.0f), Four(way));
    r.Velocity = Four(from.at->velocity * 100.0f);
    r.updateTrackPath();
    if (app_->Knockdown) {
      const online::Knocks knocks = online::Knocks::Of(from.points);
      r.RiderMetrix->Totals.NumFrags = knocks.hits, r.RiderMetrix->Totals.NumDeaths = knocks.falls;
    } else {
      r.RiderMetrix->Totals.TotalPoints = static_cast<int>(std::min<u32>(from.points, 0x7FFFFFFF));
    }
    r.updateAnimation(1.0f);
    r.updateSkeleton();
    r.AnimModel->buildSkelMatrices();
  }
  app_->Current = -1;
  for (size_t v = 0; v < views_.size(); ++v) {
    if (views_[v].watched == rider) Watch(rider, v);
  }
}

void Stage::Meet(online::CourseLife* life) { set_->plain.Meet(life); }

// What the game has for what another game's course does to somebody.
void Stage::Give(const online::LifeGift& gift) {
  using Kind = online::LifeGift::Kind;
  if (gift.rider >= riders_.size() || riders_[gift.rider].setup.by == online::MovedBy::Elsewhere) return;
  game::cPlayer& r = *riders_[gift.rider].rider;
  if (r.getControlState() == game::CS_Reset) return;
  app_->Current = static_cast<int>(gift.rider);
  // As cRider::applyBoost, but as fast as the course's own game has them: no push makes anybody faster than a rider gets by
  // themself, in the air either (cBoarder's TerminalVelocity). A flight goes on from where it was foreseen, so it is foreseen
  // again from wherever they are put, too: else Tokyo Megaplex's wind, whose shaft goes on elsewhere, drops them.
  constexpr float kFastest = 120.0f * (100000.0f / 3600.0f);  // cm/s
  const float fastest = std::max(kFastest, static_cast<float>(~r.Velocity));
  const auto flies = [&] {
    const bool falls = r.getMotionState() == game::MS_Wipeout && r.getWipeoutMotionState() != game::cWipeoutMotionState::kWMS_Ground;
    if (r.getMotionState() != game::MS_Air && !falls) return;
    r.AirPredictor->startLaunchIntoAir(r.getPosition(), r.getVelocity(), fastest);
  };
  switch (gift.kind) {
    case Kind::Push:
      r.Velocity += Four(gift.by * 100.0f);
      if (const float speed = ~r.Velocity; speed > fastest) r.Velocity *= fastest / speed;
      flies();
      break;
    case Kind::Shift:
      r.moveFromCollision(Four(gift.by * 100.0f));
      flies();
      break;
    case Kind::Upright: break;  // the push takes those along who have fallen, and they get up by themselves
    case Kind::Move: StartOnTheCourse(r, Four(gift.place.offset * 100.0f, 1.0f), Four(gift.place.y)); break;
    case Kind::Reset: (void)r.checkForReset(false, game::eAR_Scripted); break;
    case Kind::Points: r.flagEventAddPoints(static_cast<int>(gift.amount)); break;
    case Kind::Multiplier: r.flagEventTrickMultiplier(gift.amount); break;
    case Kind::Boost: r.flagEventBoostPowerUp(gift.amount, 0x10); break;
    // The games with such courses give it anew at each step on a pad, and keep the longest (cBoarder::extendSpeedBoost); this
    // one, which adds them up, would have minutes of it.
    case Kind::SpeedBoost:
      if (r.SpeedBoostSec <= 0.0f) r.flagEventSpeedBoost(gift.amount);
      else r.SpeedBoostSec = std::max(static_cast<float>(r.SpeedBoostSec), gift.amount);
      break;
    case Kind::TrickBoost:
      if (r.TrickBoostSec <= 0.0f) r.flagEventTrickBoost(gift.amount);
      else r.TrickBoostSec = std::max(static_cast<float>(r.TrickBoostSec), gift.amount);
      break;
    case Kind::Shake: riders_[gift.rider].shake = std::clamp(gift.amount, 0.0f, 1.0f), riders_[gift.rider].shakes = std::clamp(gift.seconds, 0.0f, 60.0f); break;
    case Kind::Checkpoint: r.RiderMetrix->evCheckpoint(static_cast<int>(std::clamp(gift.amount, 0.0f, 3600.0f))); break;
    case Kind::Time:  // the event has it already: this shows it, as a checkpoint's (cRiderMetrix::evCheckpoint)
      if (r.isHuman()) r.RiderMetrix->addHUDfx(game::kHFX_CheckpointTime, static_cast<int>(std::clamp(gift.amount, 0.0f, 3600.0f)), 2.5f, 0);
      break;
  }
  app_->Current = -1;
}

// The game loads only what is around the player, and has nobody else in its events down a whole peak. Computer riders who
// have fallen behind there, or are far ahead, would have no snow under them and fall for ever: until there is some again
// they are carried along the course's way as fast as they rode, and then the game has them back. So are those who get
// nowhere for a while: the lines they follow are those of single courses, which don't always go on past what the mountain
// has between them, and the game gives nobody up who stands on the snow.
void Stage::Carry(size_t rider) {
  constexpr float kNear = 15000.0f, kAbove = 5000.0f, kBelow = 10000.0f;  // cm; who is nearer than kNear has snow
  constexpr float kSlowest = 1000.0f, kFastest = 3000.0f;                 // cm/s
  constexpr float kNext = 40.0f;                                          // metres between a way's end and the next one's start
  constexpr int kLook = 10;                                               // steps
  constexpr float kGetsOn = 2500.0f, kFree = 60.0f;                       // cm in kPatience that count as getting on; metres to be rid of what held them
  constexpr int kPatience = 600;                                          // steps: ten seconds
  Set& s = *set_;
  Riding& me = riders_[rider];
  game::cRider& r = *me.rider;
  if (me.setup.by != online::MovedBy::Computer || !me.began || s.route.empty() || !s.world || !s.world->Loaded()) return;
  const bool look = (s.ai.AITick + static_cast<int>(rider)) % kLook == 0;
  const auto snow = [&](const game::t4Vector& at) {
    game::tIntersectInfo info;
    game::cWorldLine down(at + game::t4Vector::ZAxis * kAbove, at - game::t4Vector::ZAxis * kBelow, 0.5f, game::kIntPrecision_High);
    return app_->Game->Nash->terrainIntersect(down, info, nullptr) >= 0.0f;
  };
  if (!me.carried) {
    if (r.getControlState() == game::CS_Cruise) me.pace += (std::clamp(static_cast<float>(~r.Velocity), kSlowest, kFastest) - me.pace) * 0.002f;
    if (!look) return;
    if (~(r.Orientation.P - me.stoodAt) > kGetsOn || r.isPastFinishLine()) me.stoodAt = r.Orientation.P, me.stood = 0;
    else me.stood += kLook;
    const bool stuck = me.stood >= kPatience;
    if (!stuck && (s.world->FromView(r.Orientation.P) < kNear || snow(r.Orientation.P))) return;
    me.stood = 0;
    const Vec3 at = Three(r.Orientation.P) * kMetres;
    float least = 1e37f;
    for (size_t i = 0; i < s.route.size(); ++i) {
      const online::NearestOnLine near = online::FindNearest(s.route[i], at);
      if (const float away = online::Length(near.place - at); away < least) least = away, me.carried = Riding::Carried{i, near.along};
    }
    if (!me.carried) return;
    me.carried->until = stuck ? kFree : 0.0f;
    log::Debug("SSX 3: rider {} {} and is carried from ({:.0f}, {:.0f}, {:.0f})", rider, stuck ? "is stuck" : "has no snow loaded", at.x, at.y, at.z);
  }
  Riding::Carried& on = *me.carried;
  on.along += me.pace * kMetres / 60.0f;
  on.until -= me.pace * kMetres / 60.0f;
  if (const float length = online::LengthOf(s.route[on.way]); on.along >= length) {
    const Vec3 end = s.route[on.way].points.back();
    size_t next = s.route.size();
    float least = kNext;
    for (size_t i = 0; i < s.route.size(); ++i) {
      const float away = online::Length(s.route[i].points.front() - end);
      if (i != on.way && s.route[i].left < s.route[on.way].left && away < least) least = away, next = i;
    }
    if (next < s.route.size()) on = {next, on.along - length, on.until};
    else on.along = length;
  }
  const game::t4Vector place = Four(online::PlaceAlong(s.route[on.way], on.along) * 100.0f, 1.0f), way = Four(online::HeadingAlong(s.route[on.way], on.along));
  if (look && on.until <= 0.0f && snow(place)) {
    log::Debug("SSX 3: rider {} rides again at ({:.0f}, {:.0f}, {:.0f})", rider, place.x * kMetres, place.y * kMetres, place.z * kMetres);
    me.carried.reset();
    StartOnTheCourse(r, place, way);
    r.Velocity = way * me.pace;
    return;
  }
  r.setControlState(game::CS_Cruise);
  r.setMotionState(game::MS_Ground);
  r.putAt(place, way, -1.0f, game::kAID_CruiseFwd);
  r.Velocity = way * me.pace;
  r.updateAnimation(1.0f);
  r.updateSkeleton();
  r.AnimModel->buildSkelMatrices();
  r.updateTrackPath();
}

// On a course that doesn't say which way it goes, riders go back to where the first last was without trouble.
void Stage::Follow() {
  Set& s = *set_;
  if (s.known || riders_.empty()) return;
  const game::cRider& r = Rider();
  if ( s.ai.AITick - s.goodAt < 60 || r.getMotionState() != game::MS_Ground || r.SurfaceType == game::eST_Impassable) return;
  s.goodAt = s.ai.AITick;
  s.goodPlace = s.nextPlace, s.goodWay = s.nextWay;
  s.nextPlace = Three(r.Orientation.P);
  const Vec3 way = online::Length(Three(r.Velocity)) > 200.0f ? Three(r.Velocity) : Three(r.getFront());
  s.nextWay = online::Normalised(Vec3{way.x, way.y, 0.0f});
  FillPath(Straight(s.goodPlace * kMetres, s.goodWay, 1e4f), s.lines[0], s.parts[0]);
  FillPath(Straight(s.goodPlace * kMetres, s.goodWay, 10.0f), s.lines[1], s.parts[1]);
}

// What was heard and done in the last step is forgotten once something new happens.
void Stage::NewStep() {
  if (!told_) return;
  told_ = false;
  for (std::vector<game::tSoundCall>& heard : app_->Heard) heard.clear();
  app_->Blows.clear();
}

// A step of the game's race: cGame::update, cAI::update and cGameViewMan::updateAll.
void Stage::Step(std::span<const online::RideInput> inputs) {
  using online::MovedBy;
  using online::RidePhase;
  Enter();
  Set& s = *set_;
  NewStep();
  for (const online::LifeGift& gift : gifts_) Give(gift);
  gifts_.clear();
  app_->Splashes.clear();
  for (const View& view : views_) {
    const size_t looksAt = view.watched.value_or(view.rider);
    if (looksAt >= riders_.size() || !(riders_[looksAt].shakes > 0.0f)) continue;
    // As a hard fall does, which moves what is looked at by a part of its distance too.
    view.camera->shakeCamera(game::eCST_Wipeout, riders_[looksAt].shake / game::kCamShakeValues[game::eCST_Wipeout][2], 0.0f);
  }
  for (Riding& r : riders_) r.shakes = std::max(r.shakes - 1.0f / 60.0f, 0.0f);

  const online::RideInput none;
  const auto input = [&](size_t i) -> const online::RideInput& { return i < inputs.size() ? inputs[i] : none; };
  bool waits = true, done = true;
  for (size_t i = 0; i < riders_.size(); ++i) {
    Riding& me = riders_[i];
    if (me.setup.by == MovedBy::Elsewhere) continue;
    const online::RideInput& in = input(i);
    if (me.setup.by == MovedBy::Player) {
      const std::array<float, 24> buttons = Buttons(in);
      s.controls[i]->pad.update(static_cast<int>(buttons.size()), buttons.data());
      done = done && in.phase == RidePhase::Finished;
    }
    waits = waits && in.phase == RidePhase::Waiting;
    s.ai.CountdownTicksLeft = static_cast<int>(std::lround(std::clamp(in.waits, 0.0f, 600.0f) * 60.0f));
  }
  if (rules_.courseOnly) {
    waits = input(0).phase == RidePhase::Waiting, done = input(0).phase == RidePhase::Finished;
    s.ai.CountdownTicksLeft = static_cast<int>(std::lround(std::clamp(input(0).waits, 0.0f, 600.0f) * 60.0f));
  }
  begun_ = true;
  // The race is over for the game once no player rides any more.
  s.ai.State = waits ? game::AIS_Countdown : done ? game::AIS_EndRace : game::AIS_Race;
  if (s.ai.State == game::AIS_Race) ++s.ai.EventTimerTick;
  for (size_t i = 0; i < riders_.size(); ++i) {
    Riding& me = riders_[i];
    if (me.setup.by == MovedBy::Elsewhere) continue;
    app_->Current = static_cast<int>(i);
    if (!me.began && input(i).phase == RidePhase::Riding) StartOnTheCourse(*me.rider, Four(me.setup.start * 100.0f, 1.0f), Four(me.setup.direction));
    me.began = true;
    if (input(i).phase == RidePhase::Finished && !me.rider->isPastFinishLine()) me.rider->doFinishEvent();
  }
  Follow();
  if (views_.size() == 1) {
    View& view = views_[0];
    if (const std::optional<size_t> now = Followed(); now != view.followed) {
      view.followed = now, view.part = -1, view.since = 0;
      app_->Followed = now ? static_cast<int>(*now) : -1;
      game::sSoundNotes.PaintAnew();
      game::cRenderStateMan::resetQueries(game::eRSCamera0);  // the picture is another one at once, and so are its colours
    }
  }

  app_->Current = -1;
  ++s.clock.Tick, ++s.clock.TimerTick;
  if (s.world) {
    // cGame::updateStreamLoading: what is near those who are looked at is loaded.
    constexpr float kFar = 30000.0f;  // cm, as the camera has it (cGameViewMan)
    for (size_t v = 0; v < views_.size(); ++v) s.world->Focus(views_[v].camera->getPosition(), views_[v].camera->getFar(), static_cast<int>(v));
    if (views_.empty() && !riders_.empty()) s.world->Focus(riders_[0].rider->Orientation.P, kFar);
    // With several players all that they have been on is there (KeepAll).
    const View* const only = views_.size() == 1 ? &views_[0] : nullptr;
    // A replay's player still rides, who needs what is under them (`!done`).
    if (only && only->followed) s.world->Follow(riders_[*only->followed].rider->Orientation.P, route_, only->part, !done);
    else if (only && only->watched && *only->watched < riders_.size()) s.world->Follow(riders_[*only->watched].rider->Orientation.P, route_);
    constexpr float kBesides = 10000.0f;  // cm: then somebody else is looked at
    if (sinceBack_ > 0) --sinceBack_;  // the camera is only on its way there
    else if (rules_.courseOnly && only && !only->followed && ~(only->camera->getPosition() - riders_[0].rider->Orientation.P) > kBesides) s.world->Follow(only->camera->getPosition(), route_);
    s.world->Update();
    // The countdown is three seconds; who is set down on the course has no gate.
    if (waits && !riders_.empty()) waited_ = true;
    if (waits && waited_ && s.ai.CountdownTicksLeft <= 180) s.world->Work(CourseWorld::Gate::Lights);
    if (!waits && waited_) s.world->Work(CourseWorld::Gate::Open);
    s.world->UpdateThingsBefore();
  }
  for (size_t i = 0; i < riders_.size(); ++i) {
    app_->Current = static_cast<int>(i);
    Carry(i);
  }
  app_->Current = -1;
  s.ai.UpdateGroupAI();
  for (const Riding& me : riders_) {
    if (me.setup.by == MovedBy::Elsewhere) me.rider->InTunnel = false;  // cRider::updateSplit1's, for scripts to say again
  }
  const auto all = [&](auto split) {
    for (size_t i = 0; i < riders_.size(); ++i) {
      if (riders_[i].setup.by == MovedBy::Elsewhere || riders_[i].carried) continue;
      app_->Current = static_cast<int>(i);
      split(*riders_[i].rider);
    }
  };
  all([](game::cPlayer& r) { r.updateSplit1(); });
  all([](game::cPlayer& r) { r.updateSplit2(); });
  all([](game::cPlayer& r) { r.updateSplit3(); });
  all([](game::cPlayer& r) { r.updateSplit4(); });
  all([](game::cPlayer& r) { r.updateSplit5(); });
  all([](game::cPlayer& r) { r.updateSplit6(); });
  all([](game::cPlayer& r) { r.updateSplit7(); });
  all([](game::cPlayer& r) { r.updateSplit8(); });
  all([](game::cPlayer& r) { r.updateSplit9(); });
  all([](game::cPlayer& r) { r.updateSplit10(); });
  all([](game::cPlayer& r) { r.updateSplit11(); });
  all([](game::cPlayer& r) { r.updateSplit12(); });
  all([](game::cPlayer& r) { r.RiderHandler->cCheatFX::update(); });
  // The end of cAI::update: what is near riders is woken, and the dangers counted.
  for (const Riding& me : riders_) {
    if (me.setup.by == MovedBy::Elsewhere && me.there) me.rider->updateFocus();  // cRider::updateSplit10's
  }
  if (s.world && s.world->Loaded()) s.focus->update();
  s.danger->Update();
  for (const Riding& me : riders_) {
    if (me.setup.by == MovedBy::Player) me.rider->vibrationUpdate();  // cGame's
  }
  if (s.world) {
    for (const Riding& me : riders_) {
      if (me.setup.by == MovedBy::Elsewhere && me.there) MeetThings(*me.rider);
    }
    s.world->UpdateThingsAfter(true);  // a step is a sixtieth of a second, as the scripts count
    game::sSoundNotes.UpdateAttachedSounds();
  }
  // cSSXAudio::UpdateTrackBanks looks at the first rider's ground.
  if (rules_.courseOnly) {
    // What the course looks like goes by the snow the first rider is on.
    for (size_t i = 0; i < riders_.size(); ++i) {
      if (!riders_[i].there) continue;
      StandOnGround(riders_[i]);
      const game::t4Vector& on = riders_[i].rider->SurfacePos;
      game::cRenderStateMan::update(static_cast<game::eRenderStateQueryId>(i), on.x, on.y, -99999.0f);
      // The wind there, which the game's own riding takes in cGroundMotion::step and cAirMotion::step.
      const game::eMotionState moves = riders_[i].rider->getMotionState();
      if (s.ai.State == game::AIS_Race && (moves == game::MS_Ground || moves == game::MS_Air)) riders_[i].rider->updateWind();
    }
  }
  for (size_t v = 0; v < views_.size(); ++v) {
    View& view = views_[v];
    const Riding& me = riders_[view.rider];
    const game::cPlayer& first = *me.rider;
    // Nobody rides this far in a step: they were put back on the course, whoever's riding it is.
    constexpr float kPutBack = 500.0f;
    const bool putBack = view.was && ~(first.Orientation.P - *view.was) > kPutBack;
    // Another game's riding has put them where they set off, or at one of the mountain's session points (Riders::SetOff; SSX 3's
    // own asks for the mountain there itself). Nobody else gets exactly to such a place in one step, but near one they may.
    if (s.world && rules_.courseOnly && putBack) {
      constexpr float kFarOff = 20000.0f, kNearIt = 5000.0f, kExactly = 300.0f;  // cm
      const Vec3 at = Vec3{first.Orientation.P.x, first.Orientation.P.y, first.Orientation.P.z} * 0.01f;
      const std::optional<SceneThings::Goal> goal = s.scene ? s.scene->GoalNear(at, me.setup.start) : std::nullopt;
      const bool far = ~(first.Orientation.P - *view.was) > kFarOff;
      if (goal && (goal->away * 100.0f < kExactly || (far && goal->away * 100.0f < kNearIt))) s.world->GoTo(goal->location, first.Orientation.P, static_cast<int>(v)), sinceBack_ = 30;
    }
    if (s.world && !view.followed) s.world->GoOn(first.Orientation.P, putBack, static_cast<int>(v));
    view.was = first.Orientation.P;
    const game::cPlayer& heard = view.followed ? *riders_[*view.followed].rider : first;
    if (v == 0 && heard.PatchRID != game::tResourceID::Invalid() && static_cast<int>(heard.PatchRID.m_Section) != section_) {
      section_ = static_cast<int>(heard.PatchRID.m_Section);
      game::noteWorld(game::kSC_Section, heard.PatchRID.m_Section, view.followed ? s.game.sectionOfWorld(heard.PatchRID.m_Section) : first.SectionID, nullptr);
    }
  }
  app_->Current = -1;
  ++s.ai.AITick;
  told_ = true;
  met_.clear();

  if (rules_.courseOnly) return GoWith(), PointCameras();
  for (size_t v = 0; v < views_.size(); ++v) {
    const View& view = views_[v];
    // The camera goes by the way the snow under them faces, not by how the board turns in the air, and by the zones they
    // ride through, which their own step would look for (cRider::updateSplit6).
    if (Riding* them = view.watched ? &riders_[*view.watched] : nullptr; them && them->setup.by == MovedBy::Elsewhere && them->there) {
      StandOnGround(*them);
      them->rider->GroundNormal = them->rider->LastGroundNormal = them->snowUp;
      s.zones.checkCollisions(*them->rider, static_cast<int>(v));
    }
    if (v == 0) GoWith();
    view.camera->update();
  }
  if (!views_.empty()) ThrowUp();
}

std::optional<size_t> Stage::Followed() const {
  if (views_.size() != 1) return {};
  const View& view = views_[0];
  if (!rules_.courseOnly) return view.watched && *view.watched != view.rider && *view.watched < riders_.size() ? view.watched : std::nullopt;
  constexpr float kBesides = 10000.0f;  // cm, as Step has it
  const game::t4Vector eye = view.camera->getPosition();
  if (sinceBack_ > 0 || !(~(eye - riders_[view.rider].rider->Orientation.P) > kBesides)) return {};
  std::optional<size_t> nearest;
  float least = kBesides;
  for (size_t i = 0; i < riders_.size(); ++i) {
    if (i == view.rider || !riders_[i].there) continue;
    const float away = ~(eye - riders_[i].rider->Orientation.P);
    if (away < least) least = away, nearest = i;
  }
  return nearest;
}

void Stage::GoWith() {
  if (views_.size() != 1 || !views_[0].followed) return;
  View& view = views_[0];
  Riding& them = riders_[*view.followed];
  constexpr int kLongest = 300;  // steps, five seconds in the air or over nothing: then it is found again by where they are
  if (const game::tResourceID under = them.rider->PatchRID; under != game::tResourceID::Invalid()) {
    view.part = set_->game.sectionOfWorld(under.m_Section), view.since = 0;
    app_->PaintedSection[*view.followed] = static_cast<int>(under.m_Section);
  } else if (++view.since > kLongest) {
    view.part = -1;
  }
  // Theirs is the only ride that says it itself.
  if (them.setup.by == online::MovedBy::Elsewhere && !rules_.courseOnly) game::sSoundNotes.UpdateAudioWorldPainter(them.rider.get());
}

// The ground under somebody whom another machine moves, as their own ride finds it there (cGroundMotion::setupGroundVectors
// and step): what it is, which patch, for the colour of its snow, and how deep they are in it. Their trail goes by all this.
// What is near them was looked up for MeetThings. It is looked for the way the snow under them faced last, as theirs does:
// the way their board does may be nearly along the snow, and then meets it metres beside them.
void Stage::StandOnGround(Riding& me) {
  game::cPlayer& r = *me.rider;
  game::tIntersectInfo info;
  const auto under = [&](const game::t4Vector& up) {
    constexpr float kFurthest = 50.0f;  // cm beside them
    game::cWorldLine line(r.Orientation.P - up * 200.0f, r.Orientation.P + up * 200.0f, 0.5f, game::kIntPrecision_High);
    if (!(r.OverlapList->terrainIntersect(line, info, r.LineHint) >= 0.0f)) return false;
    const game::t4Vector off = r.Orientation.P - info.Ipos;
    return ~(off - info.Inorm * (off * info.Inorm)) < kFurthest;
  };
  if (!under(me.snowUp) && !under(game::t4Vector::ZAxis)) {
    r.PatchRID = game::tInvalidResourceID();
    r.SurfacePos = r.Orientation.P, r.SnowOffset = 0.0f;
    if (r.MotionState == game::MS_Ground) r.MotionState = game::MS_Air;
    return;
  }
  me.snowUp = info.Inorm;
  if (info.Patch) {
    r.PatchRID = info.Patch->m_RID;
    r.PatchUV.x = info.u, r.PatchUV.y = info.v;
  } else {
    r.PatchRID = game::tInvalidResourceID();
  }
  r.SurfaceType = static_cast<game::eSurfaceType>(info.Stype);
  if (r.SurfaceType == game::eST_Undefined) r.SurfaceType = game::eST_Default;
  r.GroundNormal = info.Inorm;
  r.SurfacePos = info.Ipos;
  r.SnowOffset = (r.Orientation.P - info.Ipos) * info.Inorm;
  // Where they are is ahead of what is known of how they ride (RemoteRider): what they leave in the snow and throw up goes by
  // whether they touch it here. Until their next step, that is: Place says it anew.
  constexpr float kOff = 30.0f, kOn = 3.0f, kRising = 50.0f;  // cm, and cm/s
  if (r.MotionState == game::MS_Ground && r.SnowOffset > kOff) r.MotionState = game::MS_Air;
  else if (r.MotionState == game::MS_Air && r.SnowOffset < kOn && r.Velocity * info.Inorm < kRising) r.MotionState = game::MS_Ground;
}

// The snow, stones and breath around riders (cRider::updateRiderFX and render), for somebody to look at. Nothing of it
// reaches the ride.
void Stage::ThrowUp() {
  constexpr float kNear = 6.0f, kMiddling = 10.0f;  // cRider::updateLOD
  for (size_t i = 0; i < riders_.size(); ++i) {
    Riding& me = riders_[i];
    game::cPlayer& r = *me.rider;
    game::tRiderEffects& effects = app_->Effects[i];
    effects.Puffs.clear(), effects.Edges.clear(), effects.Ribbons.clear();
    if (me.setup.by == online::MovedBy::Elsewhere && (!me.there || !me.seen)) continue;
    // Whom another machine moves has their render state (the light and colour of the ground under them, which what they
    // throw up takes) kept here, as their own step would (cRider::updateSplit11).
    if (me.setup.by == online::MovedBy::Elsewhere) {
      StandOnGround(me);
      game::cRenderStateMan::update(static_cast<game::eRenderStateQueryId>(i), r.SurfacePos.x, r.SurfacePos.y, -99999.0f);
    }
    // As whoever is nearest to them sees them.
    float far = 1e37f, least = 1e37f;
    for (size_t v = 0; v < views_.size(); ++v) {
      game::cCamera& c = *views_[v].camera;
      const game::t4Vector off = r.Orientation.P - c.getPosition();
      if (const float away = ~off; away < least) {
        least = away, far = off * c.getDirection() * std::tan(c.getFOV()) * kMetres;
        set_->views.View = views_[v].camera.get(), set_->views.m_uiCurrentView = static_cast<unsigned int>(v);
      }
    }
    r.mRiderLOD = far < kNear ? 0 : far < kMiddling ? 1 : 2;
    app_->Current = static_cast<int>(i);
    r.updateSplitMiscFX();  // what they wear that burns, smokes or sparks
    r.updateRiderFX(false);
    r.RiderHandler->renderRiderFX();
    // Where the game doesn't draw the course, its board trails aren't in that picture (renderBoardTrails).
    if (!DrawsCourse()) game::drawBoardTrail(*r.RiderHandler, effects);
    r.renderMiscFX();
  }
  app_->Current = -1;
  set_->views.View = views_[0].camera.get(), set_->views.m_uiCurrentView = 0;
}

// What somebody whom another machine moves runs into gives way here, too. What it does to them they know themselves
// (cRider::checkObjectCollisions and updateSplit10).
void Stage::MeetThings(game::cPlayer& r) {
  constexpr int kTells = 2, kNoScript = 0x2000;
  // What is near them is looked up anew, as cRider::updateSplit1 has it for who rides here: from where they were before, it
  // would be the wrong things, and some that went with their part of the mountain.
  r.updateBoundBox(nullptr);
  r.updateOverlapList();
  game::tIntersectInfo info;
  game::cWorldRider test(r.SphereTree, true);
  if (r.getControlState() == game::CS_Reset || !(r.objectIntersect(test, info) >= 0.0f) || !info.Inst || !info.Inst->m_pModel) return;
  if ((info.Inst->m_iFlags & kNoScript) != 0) return;
  if (std::any_of(met_.begin(), met_.end(), [&](const Met& m) { return m.rider == static_cast<size_t>(r.AIIndex) && m.id == info.Inst->m_RID.m_ID; })) return;
  // How it sounds is heard by this machine's player, as what somebody else does (With).
  if (const unsigned int id = game::onlineInstanceId(info.Inst); id != 0xFFFFFFFF) {
    app_->Heard[0].push_back({.What = game::kSC_CollisionSound, .A = ~r.Velocity, .B = info.Mesh, .Id = id, .With = r.AIIndex});
  }
  if ((info.Inst->m_pCollideRecord->meshCollide(info.Mesh).Flags & kTells) == 0) return;
  game::tCollideInfo collide;
  collide.Pos = info.Ipos;
  collide.Direct = ~r.Velocity > 0.001f ? !r.Velocity : r.getFront();
  collide.Reflect = info.Inorm;
  collide.Vel = std::max((-info.Inorm) * (r.Velocity - info.Ivel), 0.0f);
  if (info.Inst->m_pActiveNode) info.Inst->m_pActiveNode->onCollide(&collide, &info, &r);
  else game::cWScriptMan::TheWScriptMan->doOnCollideScript(&collide, &info, &r);
}

const online::ThingsNow& Stage::Things() const {
  static const online::ThingsNow kNone;
  return kNone;  // TODO(drawing): the game's own objects are drawn with its world
}

const CourseWorld& Stage::World() const { return *set_->world; }

void Stage::Is(size_t rider, bool computer, bool here) {
  if (rider < riders_.size()) riders_[rider].rider->Human = !computer, riders_[rider].rider->IsOurs = here;
}

// The game has balls about ten of its own riders' bones (cRider::load); of others all there are count, as far as the tree goes.
void Stage::Body(size_t rider, std::span<const online::Placement> bones) {
  constexpr float kAbout = 20.0f, kFurthest = 300.0f;  // cm
  if (rider >= riders_.size() || bones.empty()) return;
  Enter();
  game::cPlayer& r = *riders_[rider].rider;
  std::array<game::t4Vector, std::extent_v<decltype(r.SphereTree->sphList)>> centres;
  std::array<float, std::extent_v<decltype(r.SphereTree->sphList)>> radii;
  radii.fill(kAbout);
  const size_t step = (bones.size() + centres.size() - 1) / centres.size();
  int count = 0;
  Vec3 middle;
  for (size_t i = 0; i < bones.size(); i += step) {
    const game::t4Vector at = Four(bones[i].offset * 100.0f, 1.0f);
    if (!(~(at - r.Orientation.P) < kFurthest)) continue;
    centres[static_cast<size_t>(count++)] = at;
    middle = middle + Three(at);
  }
  if (count == 0) return;
  const game::t4Vector centre = Four(middle * (1.0f / static_cast<float>(count)), 1.0f);
  float reach = 0.0f;
  for (int i = 0; i < count; ++i) reach = std::max(reach, ~(centres[static_cast<size_t>(i)] - centre));
  r.SphereTree->Update(count, centres.data(), radii.data(), centre, reach + kAbout);
}

void Stage::Look(const online::CameraView& from, float renderDistance, size_t view) {
  if (view >= views_.size()) return;
  Enter();
  const float times = std::clamp(renderDistance, 1.0f, 8.0f);
  // As Ssx3Riders::SetRenderDistance.
  if (!begun_ && times > app_->RenderDistance && set_->world) set_->world->StreamIn(riders_[0].rider->Orientation.P, times);
  app_->RenderDistance = times;
  views_[view].eye = from;
}

// The game's camera where the picture is looked at from (the ends of cCamera::updateCamMat): what falls, blows and shines
// about it goes by that.
void Stage::PointCameras() {
  for (size_t v = 0; v < views_.size(); ++v) {
    game::cCamera& c = *views_[v].camera;
    const online::CameraView& eye = views_[v].eye;
    const Vec3 f = eye.Forward(), r = eye.Right(), u = online::Cross(r, f);
    c.setPosition(Four(eye.position * 100.0f, 1.0f));
    c.Direction = Four(f);
    c.CamMat = game::t4Matrix::Identity;
    const Vec3 axes[3] = {r, u, f};
    for (int i = 0; i < 3; ++i) {
      c.CamMat.Matrix.M[0][i] = axes[i].x, c.CamMat.Matrix.M[1][i] = axes[i].y, c.CamMat.Matrix.M[2][i] = axes[i].z;
      c.CamMat.Matrix.M[3][i] = -online::Dot(axes[i], eye.position * 100.0f);
    }
    c.View = std::atan(std::tan(eye.fieldOfView * 0.5f) / 0.75f);
    constexpr float kNear = 30.0f, kFar = 30000.0f;  // cm, as cGameViewMan has them
    const auto state = static_cast<game::eRenderStateQueryId>(game::eRSCamera0 + v);
    game::cRenderStateMan::update(state, c.Pose.P.x, c.Pose.P.y, -99999.0f);
    c.Near = kNear;
    c.Far = game::bracket(c.MinNear, kFar, game::cRenderStateMan::DrawDistance(state));
    game::cRenderStateMan::setFarPlane(c.Far);
    c.Far = game::bracket(c.MinNear, c.Far, c.MaxFar) * app_->RenderDistance;
  }
}

// cRider::checkObjectCollisions and updateSplit10, for somebody whose own game has found that they ran into it. What comes of
// it for them is that game's business, but for what the thing is (doObjectCollision).
StageHit Stage::Hit(size_t rider, u32 id, int mesh, Vec3 place, Vec3 normal, Vec3 velocity) {
  constexpr int kStops = 1, kTells = 2, kNoScript = 0x2000, kInTheWay = 0x60;
  StageHit answer{.mass = 1000.0f};
  if (rider >= riders_.size() || !set_->world) return answer;
  Enter();
  game::tInstanceRecord* thing = set_->world->Thing(id);
  if (!thing || mesh < 0 || mesh >= thing->m_pModel->m_iNumMeshes) return answer;
  if ((thing->m_iFlags & kInTheWay) == 0) return {.there = false};
  NewStep();
  game::cPlayer& r = *riders_[rider].rider;
  const game::tMeshCollideRecord& is = thing->m_pCollideRecord->meshCollide(mesh);
  answer.there = (is.Flags & kStops) != 0;
  answer.mass = std::isfinite(is.Mass) ? std::max(is.Mass, 0.0f) : answer.mass;
  answer.rebounds = !thing->m_pActiveNode || thing->m_pActiveNode->shouldRebound();
  if ((thing->m_iFlags & kNoScript) != 0 || std::any_of(met_.begin(), met_.end(), [&](const Met& m) { return m.rider == rider && m.id == id; })) return answer;
  met_.push_back({rider, id});
  r.Velocity = Four(velocity * 100.0f);
  // As fast as they came: when the step is over, the hit may have stopped them, and it would hardly be heard.
  app_->Heard[0].push_back({.What = game::kSC_CollisionSound, .A = ~r.Velocity, .B = mesh, .Id = id, .With = r.AIIndex});
  if ((is.Flags & kTells) == 0) return answer;
  game::tIntersectInfo info;
  info.HitType = game::kHITTYPE_MODEL;
  info.Ipos = Four(place * 100.0f, 1.0f), info.Inorm = Four(normal);
  info.Inst = thing, info.Mesh = mesh, info.Stype = -1;
  info.Ivel = info.Iangvel = game::t4Vector::Zero;
  info.Patch = nullptr;
  info.SphTree = set_->world->Balls(*thing, mesh);  // a script may let it roll away on them
  if (thing->m_pActiveNode) thing->m_pActiveNode->updateIntersectInfo(info);
  game::tCollideInfo collide;
  collide.Pos = info.Ipos;
  collide.Direct = ~r.Velocity > 0.001f ? !r.Velocity : r.getFront();
  collide.Reflect = info.Inorm;
  collide.Vel = std::max((-info.Inorm) * (r.Velocity - info.Ivel), 0.0f);
  if (thing->m_pActiveNode) thing->m_pActiveNode->onCollide(&collide, &info, &r);
  else game::cWScriptMan::TheWScriptMan->doOnCollideScript(&collide, &info, &r);
  return answer;
}

// The game's own way of looking at somebody else (as its replays do).
online::Riders::Motors Stage::Rumble(size_t view) const {
  const size_t rider = view < views_.size() ? views_[view].rider : view;
  if (rider >= set_->controls.size()) return {};
  const game::cPadDevice& device = set_->controls[rider]->device;
  return {static_cast<float>(device.LargeMotor) / 255.0f, static_cast<float>(device.SmallMotor)};
}

void Stage::Watch(size_t rider, size_t number) {
  if (number >= views_.size() || rider >= riders_.size()) return;
  Enter();
  // Where the camera follows somebody it does so as it would for them. The one it belongs to is seen as after the finish
  // again, if they are through.
  View& view = views_[number];
  view.watched = rider;
  game::cPlayer& r = *riders_[rider].rider;
  game::cCameraTriggerMan::tView& zones = set_->zones.Views[number];
  zones.Followed = &r;
  zones.Active.clear();
  zones.CameraTriggerStack.init();
  game::cChaseCameraController& chase = *view.camera->getChaseController();
  chase.getTarget()->setRider(&r);
  chase.switchCamera_Restart();
  if (r.getViewIndex() == static_cast<int>(number) && r.isPastFinishLine()) chase.switchCamera_EndRace();
  view.camera->switchChaseControllerTargetRider(&r);
}

// The game's own three: the one it is played with, the further and the nearer one.
void Stage::NextCamera(size_t view) {
  if (view >= views_.size() || !views_[view].watched) return;
  Enter();
  game::cChaseCameraController& chase = *views_[view].camera->getChaseController();
  switch (chase.CamSwitchRecord.PlayerChoiceType) {
    case game::CAMERA_ALGORITHM_CHASE_FAR: chase.switchCamera_Watching(game::CAMERA_ALGORITHM_CHASE_NEAR); break;
    case game::CAMERA_ALGORITHM_CHASE_NEAR: chase.switchCamera_Watching(game::CAMERA_ALGORITHM_CHASE_DEFAULT_3); break;
    default: chase.switchCamera_Watching(game::CAMERA_ALGORITHM_CHASE_FAR); break;
  }
}

const char* Stage::CameraName(size_t view) const {
  if (view >= views_.size()) return "";
  switch (views_[view].camera->getChaseController()->CamSwitchRecord.PlayerChoiceType) {
    case game::CAMERA_ALGORITHM_CHASE_FAR: return "Far camera";
    case game::CAMERA_ALGORITHM_CHASE_NEAR: return "Close camera";
    default: return "Standard camera";
  }
}

// What the camera asks of a flight (cAirPredictor), of whom another machine moves, from what that one foresees of it.
void Stage::Fly(Riding& me, const online::RiderState& state) {
  constexpr float kStep = 1.0f / 60.0f, kGravity = 981.0f;  // cm/s²
  game::cPlayer& r = *me.rider;
  game::cAirPredictor& flight = *r.getAirPredictor();
  if (r.MotionState != game::MS_Air) {
    me.flown = me.flight = 0.0f;
    flight.SimState = 0;
    return;
  }
  if (me.flown == 0.0f) r.VerticalJump = std::max(r.Velocity * me.snowUp, 0.0f);
  me.flown += kStep;
  if (me.flight == 0.0f && state.flight.landsIn > 0.0f) {
    me.flight = me.flown + std::min(state.flight.landsIn, 60.0f);
    flight.TotalAirTime = me.flight;
    flight.ApexTime = me.flown + std::max(r.Velocity.z / kGravity, 0.0f);
    const float rises = flight.ApexTime - me.flown;
    flight.ApexPos = r.Orientation.P + r.Velocity * rises - game::t4Vector::ZAxis * (0.5f * kGravity * rises * rises);
    flight.GuessLandPosition = Four(state.flight.landsAt * 100.0f, 1.0f);
    flight.GuessLandNormal = me.snowUp;
    flight.GuessLandVelocity = r.Velocity - game::t4Vector::ZAxis * (kGravity * state.flight.landsIn);
    flight.SimState = 1;
  }
  flight.CurAirTime = std::min(me.flown, me.flight);
}

void Stage::Place(size_t rider, const online::RiderState* state) {
  if (rider >= riders_.size() || riders_[rider].setup.by != online::MovedBy::Elsewhere) return;
  Enter();
  game::cPlayer& r = *riders_[rider].rider;
  for (size_t i = 0; i < riders_.size(); ++i) {
    if (i == rider) continue;
    game::tOpponentInfo& theirs = riders_[i].rider->Opponents[rider];
    theirs.IsValid = r.Opponents[i].IsValid = state != nullptr;
    if (!state) theirs.XYDist = 1.0e10f;
  }
  riders_[rider].there = state != nullptr;
  if (!state) return;
  const auto pose = [](const online::Placement& from) {
    game::t4Matrix m = game::t4Matrix::Identity;
    m.setXAxis(Four(online::Normalised(from.x))), m.setYAxis(Four(online::Normalised(from.y))), m.setZAxis(Four(online::Normalised(from.z)));
    game::tPose to;
    to.Q = game::matrixToQuat(m);
    to.P = Four(from.offset * 100.0f, 1.0f);
    return to;
  };
  const game::t4Vector before = r.Orientation.P;
  r.Orientation = pose(state->board);
  r.Orientation.matrix(r.Transform);
  r.RiderRoot = r.Transform;
  r.GroundNormal = r.Transform.getZAxis();
  r.Velocity = Four(state->velocity * 100.0f);
  game::cAnimModel& model = *r.AnimModel;
  if (state->bones.size() == static_cast<size_t>(model.TotalBones)) {
    for (size_t i = 0; i < state->bones.size(); ++i) model.SkelPoses[i] = pose(state->bones[i]);
    r.SphereTree->Update();
    model.buildSkelMatrices();
    riders_[rider].seen = true;
  } else {  // who they are isn't known here: a body that moves along
    riders_[rider].seen = false;
    const game::t4Vector moved = r.Orientation.P - before;
    for (int i = 0; i < model.TotalBones; ++i) model.SkelPoses[i].P = model.SkelPoses[i].P + moved;  // the camera looks at the hips
    r.SphereTree->ApplyOffset(moved);
  }
  const Doing doing = Doing::Unpack(state->doing);
  r.MotionState = static_cast<game::eMotionState>(std::min(doing.motion, static_cast<int>(game::MS_Num) - 1));
  r.ControlState = static_cast<game::eControlState>(std::min(doing.control, static_cast<int>(game::CS_Num) - 1));
  r.ElsewhereBlocks = doing.blocks, r.ElsewherePunches = doing.punches;
  r.PostFinishSec = doing.finished ? 0.0f : -1.0f;
  r.updateTrackPath();  // how far they have to go
  if (app_->Knockdown) {
    const online::Knocks knocks = online::Knocks::Of(state->points);
    r.RiderMetrix->Totals.NumFrags = knocks.hits, r.RiderMetrix->Totals.NumDeaths = knocks.falls;
  }
  // What the camera goes by, when it follows them.
  Fly(riders_[rider], *state);
  r.HalfPipeNormal = riders_[rider].snowUp;
  if (r.MotionState == game::MS_Handplant) r.RiderHandler->SplinePos = r.Orientation.P, r.RiderHandler->SplineDir = r.getFront();
  // What they throw up goes by these.
  r.Lean.Value = doing.lean;
  r.SlipDir = r.Transform.getYAxis();
  r.DigDir = r.GroundNormal % r.SlipDir;
  r.BoostWarp = doing.boost;
  r.SpeedBoostSec = doing.speedBoost ? 1.0f : 0.0f, r.TrickBoostSec = doing.trickBoost ? 1.0f : 0.0f;
  r.UberState = static_cast<game::eUberState>(std::min(doing.uber, static_cast<int>(game::eUS_UltraUber)));
  r.PunchStrength = doing.punch, r.ElsewherePunchesRight = doing.punchesRight;
  if (constexpr float kFurthest = 1000.0f; ~(r.Orientation.P - before) > kFurthest) {  // put back: what trails behind them stays there
    game::cRiderHandler& h = *r.RiderHandler;
    h.cSpeedBoostFX::reset(), h.cTrickBoostFX::reset(), h.cAirStreamerFX::reset();
  }
  r.IsRidingFakie = r.Velocity * model.SkelMatrices[r.BoardChildSkelIndex].getXAxis() < 0.0f;
}

void Stage::Punched(size_t by, size_t rider, float strength, Vec3 direction) {
  if (by >= riders_.size() || rider >= riders_.size() || riders_[by].setup.by != online::MovedBy::Elsewhere || riders_[rider].setup.by == online::MovedBy::Elsewhere) return;
  Enter();
  game::cPlayer &from = *riders_[by].rider, &to = *riders_[rider].rider;
  // No harder, further or more often than somebody can: the strength is what checkOpponentCollisions makes it at most.
  const float most = (3.0001144f + 1.0f) * 1.5f * game::cfm_sav::Physics_Collision_kColFallThresh;
  constexpr float kReach = 1000.0f;  // cm: what is seen of the others is a little off
  constexpr int kBetween = 20;       // steps
  game::tOpponentInfo& last = to.Opponents[by];
  if (!std::isfinite(strength) || !std::isfinite(online::Length(direction)) || online::Length(direction) < 0.01f || !last.IsValid) return;
  if (to.isBlocking() || ~(from.Orientation.P - to.Orientation.P) > kReach || (last.PunchTick > 0 && last.PunchTick >= set_->ai.AITick - kBetween)) return;
  last.PunchTick = set_->ai.AITick;
  NewStep();
  game::t4Vector way = Four(online::Normalised(direction));
  to.doOpponentCollision(&from, std::clamp(strength, -most, most), way, true);
}

}  // namespace ssx::online::ssx3
