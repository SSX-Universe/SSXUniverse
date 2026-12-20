#include "stage.h"

#include "ai/airpredictor.h"
#include "ai/rideranim.h"
#include "ai/ridermetrix.h"
#include "be/beintbagt.h"
#include "camera/cameracontroller.h"
#include "eamath.h"
#include "input/input.h"
#include "input/inputmap.h"
#include "input/inputpad.h"
#include "intersect/intersectinfo.h"
#include "intersect/overlaplist.h"
#include "intersect/riderspheretree.h"
#include "intersect/worldinttypes.h"
#include "path/pathsys.h"
#include "util/surfprop.h"

#include <algorithm>
#include <cmath>

namespace ssx::online::ssx3::game {
void InitTerminalVelocityTable();
}

namespace ssx::online::ssx3 {
namespace {

using online::Vec3;
static_assert(static_cast<int>(online::GroundKind::Count) == game::eST_Num && static_cast<int>(online::GroundKind::OffTrack) == game::eST_Impassable);

// ---- The course, as the game asks about it

class Nash final : public game::cBXNash {
public:
  // `snowOnly`: without what stands on the snow, which the camera goes by.
  Nash(const online::Ground& ground, bool snowOnly) : ground_(ground), snowOnly_(snowOnly) {
    patches_.resize(ground.Count());
    for (u32 i = 0; i < patches_.size(); ++i) {
      const online::GroundPatch& from = ground.Patch(i);
      enum : int { Resets = 2, Landing = 8, Boosts = 0x10, Lip = 0x20 };  // tIntersectInfo::isPatch...
      patches_[i].m_sSurfaceType = static_cast<short>(from.kind);
      patches_[i].m_sSurfaceFlags = static_cast<short>((from.resets ? Resets : 0) | (from.landing ? Landing : 0) | (from.boosts ? Boosts : 0) | (from.lip ? Lip : 0));
      patches_[i].m_RID = game::tResourceID(0, i);
    }
  }

  int terrainIntersect(game::cWorldIntersectType& test, game::tIntersectInfo* info, int max, game::tIntHint*) override {
    int count = 0;
    if (const game::cWorldLine* line = test.line()) {
      hits_.clear();
      ground_.Hits(Three(line->p0) * kMetres, Three(line->p0 + line->dp) * kMetres, hits_);
      for (const online::GroundHit& hit : hits_) {
        if (count == max) break;
        if (!snowOnly_ || hit.patch < ground_.PatchCount()) Found(hit, info[count++]);
      }
    } else if (test.spheres() && Touching(*test.spheres())) {
      touches_.clear();
      ground_.TouchesGround(body_, test.useRejectNormal ? Three(test.rejectNormal) : Vec3{}, touches_);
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
    if (const game::cWorldLine* line = test.line()) {
      hits_.clear();
      ground_.HitsThings(Three(line->p0) * kMetres, Three(line->p0 + line->dp) * kMetres, hits_);
      for (const online::GroundHit& hit : hits_) {
        if (count == max) break;
        game::tIntersectInfo& to = info[count];
        Found(hit, to);
        Thing(0.0f, count++, to);
      }
    } else if (test.spheres() && Touching(*test.spheres())) {
      touches_.clear();
      ground_.TouchesThings(body_, touches_);
      for (const online::Touch& touch : touches_) {
        if (count == max) break;
        game::tIntersectInfo& to = info[count];
        Found(touch, to);
        Thing(touch.bounce, count++, to);
      }
    }
    return count;
  }

  int splineIntersect(const game::t4Vector& point, game::tIntersectInfo* info, unsigned int flags, float radius) override {
    constexpr unsigned int kRail = 1;
    constexpr int kSlippery = 4;
    online::RailHit hit;
    if ((flags & kRail) == 0 || !ground_.NearestRail(Three(point) * kMetres, radius * kMetres, hit)) return 0;
    const online::CourseRail& rail = ground_.Rail(hit.rail);
    info->Init();
    info->Ipos = Four(hit.place * 100.0f, 1.0f);
    info->Inorm = Four(hit.direction);
    info->Iparam = online::Length(hit.place * 100.0f - Three(point));
    info->Stype = static_cast<int>(rail.kind);
    spline_.m_RID = game::tResourceID(0, hit.rail);
    spline_.m_iFlags = static_cast<int>(kRail) | (rail.slippery ? kSlippery : 0);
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
  // Every thing is solid and doesn't give way.
  void Thing(float bounce, int index, game::tIntersectInfo& to) {
    constexpr short kSolid = 1;
    const size_t i = static_cast<size_t>(index) % things_.size();
    shapes_[i].Mesh = {.Mass = 1000.0f, .Elasticity = bounce, .Flags = kSolid, .SurfaceType = -1};
    things_[i].m_RID = game::tResourceID(0, static_cast<unsigned int>(i));
    things_[i].m_iFlags = 0;
    things_[i].m_pCollideRecord = &shapes_[i];
    things_[i].m_pActiveNode = nullptr;
    to.HitType = game::kHITTYPE_MODEL;
    to.Patch = nullptr, to.Stype = -1;
    to.Inst = &things_[i], to.Mesh = 0;
  }
  // The balls of a body that count now.
  bool Touching(const game::cRiderSphereTree& tree) {
    size_t count = 0;
    for (int i = 0; i < tree.listLen && count < balls_.size(); ++i) {
      if ((tree.sphMask >> i & 1) == 0) continue;
      balls_[count++] = {Three(tree.sphList[i].cen) * kMetres, tree.sphList[i].rad * kMetres};
    }
    body_ = {{Three(tree.boundCen) * kMetres, tree.boundRad * kMetres}, {balls_.data(), count}};
    return count > 0;
  }

  const online::Ground& ground_;
  bool snowOnly_;
  std::vector<game::tPatchRecord> patches_;
  std::vector<online::GroundHit> hits_;
  std::vector<online::Touch> touches_;
  std::array<online::Ball, 16> balls_;
  online::Body body_;
  std::array<game::tInstanceRecord, 64> things_{};
  std::array<game::tCollideRecord, 64> shapes_{};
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
  for (size_t i = 1; i < line.points.size(); ++i) {
    const Vec3 a = line.points[i - 1], b = line.points[i];
    const float length = std::max(line.along[i] - line.along[i - 1], 1e-4f);
    const Vec3 way = (b - a) * (1.0f / length);
    game::cPath::tPathNode& node = parts.nodes.emplace_back();
    node.Dir = game::t3Vector(way.x, way.y, way.z);
    node.Len = length * 100.0f;
    low = {std::min(low.x, b.x), std::min(low.y, b.y), std::min(low.z, b.z)};
    high = {std::max(high.x, b.x), std::max(high.y, b.y), std::max(high.z, b.z)};
  }
  for (const online::RouteMark& mark : line.marks) {
    using Kind = online::RouteMark::Kind;
    game::tPathEventNode& event = parts.events.emplace_back();
    event.Type = mark.kind == Kind::Jump ? game::PE_Jump : mark.kind == Kind::ResetFrom ? game::PE_ResetZoneStart : mark.kind == Kind::ResetTo ? game::PE_ResetZoneEnd : game::PE_Fork;
    event.Arg = 0;
    event.ParamStart = mark.from * 100.0f, event.ParamEnd = mark.to * 100.0f;
  }
  const auto three = [](Vec3 v) { return game::t3Vector(v.x * 100.0f, v.y * 100.0f, v.z * 100.0f); };
  path.NumNodes = static_cast<int>(parts.nodes.size()), path.Nodes = parts.nodes.data();
  path.NumEvents = static_cast<int>(parts.events.size()), path.Events = parts.events.data();
  path.Start = three(line.points.front());
  path.MinBound = three(low), path.MaxBound = three(high);
}

online::RouteLine Straight(Vec3 from, Vec3 way, float length) {
  online::RouteLine line;
  line.points = {from, from + way * length};
  line.along = {0.0f, length};
  return line;
}

// ---- The controls

// Like the game's own, for where there is no install to read them from.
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

constexpr int kDebounce = 3;  // steps in which a button keeps still before the game believes it

}  // namespace

struct Stage::Set {
  Set(const online::Ground& ground) : world(ground, false), snow(ground, true) {}
  game::cSSXApp app{};
  game::cGame game{};
  game::cGameModeMan mode{};
  game::cGameViewMan views{};
  game::cAI ai{};
  game::cSurfPropCache surfaces;
  Nash world, snow;
  // The paths.
  game::cPathSys paths{};
  std::vector<game::cAIPath> lines;
  std::vector<game::cTrackPath> ways;
  std::vector<PathParts> parts;
  game::tPathStartpoint start{};
  bool known = true;  // whether the course says which way it goes
  // Without that: where to go back to, which is the last but one of the places ridden over without trouble.
  Vec3 goodPlace, goodWay, nextPlace, nextWay;
  int goodAt = 0;
  // The controls.
  std::unique_ptr<game::cInputMap, FreeMap> map;
  game::cInputPad pad;
  game::cInput input;
};

void Stage::Enter() const {
  game::SSXApp = app_;
  moves_->Use();
}

Stage::Stage(const online::Ground& ground, const online::CourseRoute& route, std::shared_ptr<const RiderMoves> moves, const std::string& controls, Vec3 start, Vec3 direction, bool filmed)
    : set_(std::make_unique<Set>(ground)), app_(&set_->app), moves_(moves ? std::move(moves) : PlainMoves()), start_(start), direction_(direction) {
  Set& s = *set_;
  app_->Game = &s.game, app_->GameModeMan = &s.mode, app_->Paths = &s.paths;
  s.game.AI = &s.ai, s.game.Nash = &s.world, s.game.SurfProps = &s.surfaces;
  Enter();
  static const bool ready = (game::InitTerminalVelocityTable(), true);
  (void)ready;
  s.surfaces.init();
  s.ai.Random.seed(1);  // chance comes the same for everybody
  s.ai.State = game::AIS_PreRace;

  const Build& build = moves_->Who();
  constexpr signed char kLevel = 1;  // of 11 in everything, as riders are without a career behind them
  app_->Build = {.CharacterID = build.who, .Scale = build.size, .IsGoofy = build.goofy, .Weight = build.weight,
                 .Stats = {kLevel, kLevel, kLevel, kLevel, kLevel, kLevel, kLevel}};
  game::initDefaultUberVariants(game::cBELibrary::getCharacterID(0), &app_->UberChoices);

  // The kind of course: the game goes by its number for the halfpipes'.
  size_t pipe = 0;
  for (u32 i = 0; i < ground.PatchCount(); ++i) pipe += ground.Patch(i).halfpipe;
  s.game.Sections.Section = pipe * 4 > ground.PatchCount() ? game::kLOCATION_BHP1 : game::kLOCATION_ARA1;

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
    s.lines[i].PathAttributes = 0, s.lines[i].IsResetPath = lines[i].resets;
  }
  for (size_t i = 0; i < wayCount; ++i) {
    FillPath(ways[i], s.ways[i], s.parts[lines.size() + i]);
    s.ways[i].BaseDistanceLeft = s.known ? ways[i].left * 100.0f : 1e6f;
  }
  s.paths.NumAIPaths = static_cast<int>(s.lines.size()), s.paths.AIPaths = s.lines.data();
  s.paths.NumTrackPaths = static_cast<int>(s.ways.size()), s.paths.TrackPaths = s.ways.data();
  const auto nearest = [&](auto& paths) {
    auto* best = &paths.front();
    float least = 1e37f;
    for (auto& path : paths) {
      game::t4Vector at;
      float away = 0.0f;
      path.intersectPath(Four(start * 100.0f, 1.0f), at, away, true);
      if (away < least) least = away, best = &path;
    }
    return best;
  };
  s.start.Type = game::kPATH_START_Default, s.start.Arg = 0;
  s.start.Pos = game::t3Vector(start.x * 100.0f, start.y * 100.0f, start.z * 100.0f);
  s.start.Dir = game::t3Vector(ahead.x, ahead.y, ahead.z);
  s.start.InitTrackPath = nearest(s.ways), s.start.InitAIPath = nearest(s.lines);
  s.paths.NumStartpoints = 1, s.paths.Startpoints = &s.start;
  s.goodPlace = s.nextPlace = start * 100.0f;
  s.goodWay = s.nextWay = ahead;

  const bool theirs = controls.find("CruiseTurn") != std::string::npos && controls.find("ResetPath") != std::string::npos;
  const std::string text = theirs ? controls : OwnControls();
  s.map.reset(game::loadInputMap(text.data(), static_cast<int>(text.size())));
  s.input.setPad(&s.pad), s.input.setMap(s.map.get());
  const std::array<float, 24> still{};
  for (int i = 0; i < kDebounce; ++i) s.pad.update(static_cast<int>(still.size()), still.data());

  // The rider (cAI::InitPlayers, cRider::loadRider).
  rider_ = std::make_unique<game::cPlayer>();
  game::cRider* r = rider_.get();
  s.ai.NumRiders = 1, s.ai.Riders[0] = r;
  r->setAIIndex(0);
  if (filmed) r->setViewIndex(0);  // which also has their tricks kept for the race display
  rider_->setInput(&s.input, nullptr);
  rider_->addRiderMetrix();
  auto* model = new game::cAnimModel;
  const Skeleton& skeleton = moves_->Bones();
  model->init(static_cast<int>(skeleton.parts.size()), 1);
  bones_.resize(skeleton.parts.size()), shapes_.resize(skeleton.parts.size());
  for (size_t i = 0; i < skeleton.parts.size(); ++i) {
    const SkeletonPart& part = skeleton.parts[i];
    bones_[i].resize(part.bones.size());
    for (size_t k = 0; k < part.bones.size(); ++k) std::memcpy(&bones_[i][k], part.bones[k].data(), sizeof(game::tMdfBone));
    shapes_[i].assign(part.shapes.begin(), part.shapes.end());
    model->addModelPart(part.id, bones_[i].data(), static_cast<int>(bones_[i].size()), shapes_[i].data(), static_cast<int>(shapes_[i].size()));
  }
  model->compile(false);
  rider_->loadRider(model);
  for (game::tOpponentInfo& other : r->Opponents) other = {}, other.XYDist = 1.0e10f;  // nobody else yet (cAI::RefreshGroupAI)
  r->initAlways();
  // Standing as they will be, from the first picture on.
  r->updateAnimation(1.0f);
  r->updateSkeleton();
  r->AnimModel->buildSkelMatrices();

  if (filmed) {
    game::BXsrand(1);  // the shaking is the same each time
    camera_ = std::make_unique<game::cCamera>(0);
    camera_->init(game::EA::Math::kPi / 4.0f, 30.0f, 30000.0f, 0, r);  // cGameViewMan
    s.views.View = camera_.get();
    s.game.ViewMan = &s.views;
  }
}

Stage::~Stage() {
  Enter();
  set_->game.ViewMan = nullptr;
  camera_.reset();
  rider_.reset();
  if (game::SSXApp == app_) game::SSXApp = nullptr;
}

// Who doesn't wait for a start sets off riding, wherever they are: on the snow, or through the air above it.
void Stage::StartOnTheCourse() {
  game::cRider& r = *rider_;
  const game::t4Vector place = Four(start_ * 100.0f, 1.0f), way = Four(direction_);
  online::GroundHit hit;
  game::tIntersectInfo info;
  game::cWorldLine down(place + game::t4Vector::ZAxis * 50.0f, place - game::t4Vector::ZAxis * 100.0f, 0.5f, game::kIntPrecision_High);
  const bool onSnow = set_->world.cBXNash::terrainIntersect(down, info, nullptr) >= 0.0f;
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

// On a course that doesn't say which way it goes, riders go back to where they last were without trouble.
void Stage::Follow() {
  Set& s = *set_;
  const game::cRider& r = *rider_;
  if (s.known || s.ai.AITick - s.goodAt < 60 || r.getMotionState() != game::MS_Ground || r.SurfaceType == game::eST_Impassable) return;
  s.goodAt = s.ai.AITick;
  s.goodPlace = s.nextPlace, s.goodWay = s.nextWay;
  s.nextPlace = Three(r.Orientation.P);
  const Vec3 way = online::Length(Three(r.Velocity)) > 200.0f ? Three(r.Velocity) : Three(r.getFront());
  s.nextWay = online::Normalised(Vec3{way.x, way.y, 0.0f});
  FillPath(Straight(s.goodPlace * kMetres, s.goodWay, 1e4f), s.lines[0], s.parts[0]);
  FillPath(Straight(s.goodPlace * kMetres, s.goodWay, 10.0f), s.lines[1], s.parts[1]);
}

// A step of the game's race: cGame::update, cAI::update and cGameViewMan::updateAll, with one rider.
void Stage::Step(const online::RideInput& input) {
  Enter();
  Set& s = *set_;
  game::cRider& r = *rider_;
  app_->Heard.clear();
  const std::array<float, 24> buttons = Buttons(input);
  s.pad.update(static_cast<int>(buttons.size()), buttons.data());

  if (!began_ && input.phase == online::RidePhase::Riding) StartOnTheCourse();
  began_ = true;
  switch (input.phase) {
    case online::RidePhase::Waiting: s.ai.State = game::AIS_Countdown; break;
    case online::RidePhase::Riding: s.ai.State = game::AIS_Race, ++s.ai.EventTimerTick; break;
    case online::RidePhase::Finished:
      s.ai.State = game::AIS_EndRace;
      if (!r.isPastFinishLine()) r.doFinishEvent();
      break;
  }
  Follow();

  r.updateSplit1();
  r.updateSplit2();
  r.updateSplit3();
  r.updateSplit4();
  r.updateSplit5();
  r.updateSplit6();
  r.updateSplit7();
  r.updateSplit8();
  r.updateSplit9();
  r.updateSplit10();
  r.updateSplit11();
  r.updateSplit12();
  ++s.ai.AITick;

  if (camera_) {
    s.game.Nash = &s.snow;
    camera_->update();
    s.game.Nash = &s.world;
  }
}

}  // namespace ssx::online::ssx3
