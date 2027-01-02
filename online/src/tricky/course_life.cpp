#include "course_life.h"
#include "render/lightrecord.h"

#include "course_sounds.h"
#include "course_split.h"
#include "intersect/patchrecord.h"
#include "object/animobject.h"
#include "object/courseplay.h"
#include "object/railmannode.h"
#include "object/scriptnode.h"
#include "object/splinepathnode.h"
#include "ssx/online/ground.h"
#include "ssx/online/options.h"

#include "bx/core/hashname.h"

#include <algorithm>
#include <cstring>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <utility>

namespace ssx::online::tricky {
namespace {

using game::cBoarder;
using game::cCoursePlay;
using game::t4Matrix;
using game::t4Vector;
using game::tCollideInfo;
using game::tGift;
using game::tInstanceRecord;
using game::tIntersectInfo;

t4Vector Place4(Vec3 v) { return {v.x * 100.0f, v.y * 100.0f, v.z * 100.0f, 1.0f}; }
t4Vector Way4(Vec3 v, float times = 1.0f) { return {v.x * times, v.y * times, v.z * times, 0.0f}; }

class Life final : public CourseLife, private game::cCourseGround {
public:
  // `things`, `effects` and `whenNear` have to outlive it.
  Life(std::shared_ptr<CourseFiles> files, const std::vector<LifeThing>& things, const std::vector<i32>& effects, const std::vector<int>& whenNear, Ground& ground, const LifeRace& race)
      : files_(std::move(files)), effects_(effects), ground_(ground), points_(race.kind == EventKind::Slopestyle), free_(race.kind == EventKind::Freeride), otherRules_(race.otherRules), shares_(race.sharesCollectables), players_(race.players), play_(&files_->course.Play(), files_->course.Scripts().size(), this),
        solids_(static_cast<size_t>(play_.NumInstances)) {
    play_.Riders.resize(race.riders);
    for (size_t i = 0; i < race.riders; ++i) play_.Riders[i].AIIndex = static_cast<int>(i);
    for (size_t i = 0; i < ground_.SolidCount(); ++i) {
      const i32 known = ground_.Solid(static_cast<i32>(i)).known;
      if (known >= 0 && static_cast<size_t>(known) < solids_.size()) solids_[static_cast<size_t>(known)].push_back(static_cast<u32>(i));
    }
    for (size_t i = 0; i < ground_.RailCount(); ++i) rails_.push_back(game::getRail(&files_->course.Play().Resolver.RefMan, ground_.Rail(static_cast<u32>(i)).known));
    for (const LifeThing& t : things) {
      if (t.instance < 0 || t.instance >= play_.NumInstances) continue;
      Changing& c = changing_.emplace_back();
      c.instance = t.instance;
      c.thing = t.thing;
      if (t.bends) quads_.emplace(t.instance, &t);
      most_ = std::max(most_, t.thing + 1);
    }
    now_.things.resize(most_);
    const cCoursePlay::tEnter enter(play_);
    for (const int i : whenNear) {
      if (i < 0 || i >= play_.NumInstances || (!points_ && files_->OnlyInShowoffs(i))) continue;
      Sleeper& s = sleepers_.emplace_back(Sleeper{.instance = i});
      for (const auto& [thing, square] : files_->parts.in) {
        if (thing == i) s.squares.push_back(square);
      }
    }
    play_.Commands = 0;
    game::restartScript(points_ ? "ShowoffMode" : free_ ? "FreerideMode" : "RaceMode");
    // The game wakes them as somebody comes near, unless the script above gave them something else to do; here all of the
    // course is near somebody but for what does something then (Wake).
    for (int i = 0; i < play_.NumInstances; ++i) {
      tInstanceRecord* inst = play_.getInstance(i);
      if (!points_ && files_->OnlyInShowoffs(i)) {  // activateGroup leaves these asleep
        inst->m_iFlags &= ~(game::INST_GROUP_ACTIVE | game::INST_VISIBLE | game::INST_CAN_BE_HIT);
        continue;
      }
      if (std::find(whenNear.begin(), whenNear.end(), i) == whenNear.end()) Focus(inst);
    }
    ShowAll();
  }

  void Step(std::span<const LifeRider> riders, RidePhase phase, float waits) override {
    const cCoursePlay::tEnter enter(play_);
    std::vector<std::pair<t4Vector, t4Vector>> before(play_.Riders.size());
    for (size_t i = 0; i < play_.Riders.size(); ++i) {
      Take(i < riders.size() ? riders[i] : LifeRider{}, play_.Riders[i]);
      before[i] = {play_.Riders[i].Position, play_.Riders[i].Velocity};
    }
    // cCountdownHandler's: two and a half seconds of it.
    constexpr float kCountdown = 2.5f;
    if (phase == RidePhase::Waiting && waits <= kCountdown && !counting_) counting_ = true, Begin("StartCountdown");
    if (phase != RidePhase::Waiting && !begun_) {
      begun_ = true;
      Begin("EndCountdown");
      if (otherRules_) HurryGate();
    }
    play_.IsEarly = phase == RidePhase::Waiting && waits > kCountdown;
    Wake();
    for (size_t i = 0; i < play_.Riders.size(); ++i) Touch(i);
    play_.update();
    for (size_t i = 0; i < play_.Riders.size(); ++i) {
      const cBoarder& r = play_.Riders[i];
      if (!r.IsHere || !r.IsKnown) continue;
      const Vec3 push = (ToVec3(r.Velocity) - ToVec3(before[i].second)) * kMetres, shift = (ToVec3(r.Position) - ToVec3(before[i].first)) * kMetres;
      if (Finite(push) && Length(push) > 1e-5f) gifts_.push_back({.kind = LifeGift::Kind::Push, .rider = i, .fallenToo = r.IsCarried, .by = push});
      if (Finite(shift) && Length(shift) > 1e-4f) gifts_.push_back({.kind = LifeGift::Kind::Shift, .rider = i, .by = shift});
    }
    ShowAll();
  }

  LifeAnswer Met(const LifeHit& hit) override {
    LifeAnswer answer;
    if (hit.rider >= play_.Riders.size() || hit.solid < 0 || static_cast<size_t>(hit.solid) >= ground_.SolidCount()) return answer;
    tInstanceRecord* inst = play_.getInstance(ground_.Solid(hit.solid).known);
    if (!inst) return answer;
    const cCoursePlay::tEnter enter(play_);
    const i32 number = ground_.Solid(hit.solid).known;
    if (!Live(inst) && !StillFor(number, hit.rider)) return {.there = false};
    answer.mass = std::isfinite(inst->Scripts->Mass) ? std::max(inst->Scripts->Mass, 0.0f) : answer.mass;
    cBoarder& rider = play_.Riders[hit.rider];
    if (rider.IsKnown && rider.IsHere) {
      rider.Velocity = Way4(hit.velocity, 100.0f);
      play_.Commands = 0;
      if (!Collect(inst, number, hit.rider)) Collide(inst, rider, hit.place, hit.normal, std::max(-Dot(hit.normal, hit.velocity), 0.0f));
      const Vec3 push = ToVec3(rider.Velocity) * kMetres - hit.velocity;
      if (Finite(push) && Length(push) > 1e-3f) gifts_.push_back({.kind = LifeGift::Kind::Push, .rider = hit.rider, .by = push});
    }
    // cBoarder::checkObjectCollisions and doObjectCollision
    answer.there = (inst->m_iFlags & game::INST_SOLID) != 0;
    game::cControllerNode* const node = game::activeNode(inst);
    answer.givesWay = node && node->ObjNodeType == game::ATYPE_ROLLER;
    return answer;
  }

  std::vector<LifeGift> TakeGifts() override {
    using Kind = LifeGift::Kind;
    for (const tGift& g : play_.Gifts) {
      LifeGift gift{.rider = static_cast<size_t>(g.Rider), .amount = g.Amount};
      if (!std::isfinite(g.Amount)) continue;
      // Only its showoffs count tricks (cBoarder::flagEventAddPoints and the like).
      switch (g.Kind) {
        case tGift::kReset: gift.kind = Kind::Reset; break;
        case tGift::kUpright: gift.kind = Kind::Upright; break;
        case tGift::kPoints: gift.kind = Kind::Points; if (!points_) continue; break;
        case tGift::kMultiplier: gift.kind = Kind::Multiplier; if (!points_) continue; break;
        case tGift::kBoost: gift.kind = Kind::Boost; if (!points_) continue; break;
        case tGift::kSpeedBoost: gift.kind = Kind::SpeedBoost; break;
        case tGift::kTrickBoost: gift.kind = Kind::TrickBoost; break;
        case tGift::kTime: gift.kind = Kind::Time; if (!points_) continue; break;
        case tGift::kShake: gift.kind = Kind::Shake, gift.seconds = std::isfinite(g.Seconds) ? g.Seconds : 0.0f; break;
        case tGift::kMoveTo: {
          gift.kind = Kind::Move;
          const Split at(g.Place->m_fmTransform);
          if (!at.good) continue;
          gift.place = at.place;
          break;
        }
        default: continue;
      }
      gifts_.push_back(gift);
    }
    play_.Gifts.clear();
    return std::exchange(gifts_, {});
  }

  const ThingsNow& Things() const override { return now_; }
  std::vector<LifeNoise> TakeNoises() override { return std::exchange(noises_, {}); }

private:
  struct Changing {
    int instance = 0;
    size_t thing = 0;
    bool told = false, still = false;
  };

  // The balls that a rider counts as here: their own style knows better, but the course has to go by the same for everybody.
  // The legs and body are three balls, one on another. The boots and the board are where the game has them (cBoarderSphereTree):
  // they reach past the board's ends and a little into the snow, or whoever rides over a flat pad would miss it.
  // Only what pushes whoever is in it goes by those: what is set off by a touch goes by the body.
  static constexpr size_t kBodyBalls = 3;
  struct BallAt {
    float radius, along, up;  // m, from the middle of the board
  };
  static constexpr std::array<BallAt, 9> kBalls{{{0.45f, 0.0f, 0.45f}, {0.45f, 0.0f, 0.9f}, {0.45f, 0.0f, 1.4f}, {0.3f, 0.25f, 0.1f}, {0.3f, -0.25f, 0.1f}, {0.2f, 0.7f, 0.1f}, {0.2f, -0.7f, 0.1f}, {0.2f, 0.45f, 0.1f}, {0.2f, -0.45f, 0.1f}}};
  static_assert(kBalls.size() == std::extent_v<decltype(cBoarder::Balls)>);

  static void Take(const LifeRider& from, cBoarder& to) {
    to.IsKnown = from.known && Finite(from.board.offset) && Finite(from.velocity) && Length(from.board.offset) < 1e5f;
    if (!to.IsKnown) return;
    to.IsHere = from.here, to.IsComputer = from.computer, to.IsInAir = from.inAir, to.IsFallen = from.fallen, to.IsGettingUp = from.gettingUp, to.IsCarried = false, to.LapsLeft = std::max(from.lapsLeft, 0);
    to.Points = static_cast<int>(std::min<u32>(from.points, 0x7FFFFFFF));
    to.Position = Place4(from.board.offset), to.Velocity = Way4(from.velocity, 100.0f);
    Vec3 low{1e9f, 1e9f, 1e9f}, high = low * -1.0f;
    for (size_t i = 0; i < kBalls.size(); ++i) {
      const BallAt& ball = kBalls[i];
      const Vec3 at = from.board.offset + from.board.y * ball.along + from.board.z * ball.up;
      to.Balls[i] = {Place4(at), ball.radius * 100.0f};
      low = {std::min(low.x, at.x - ball.radius), std::min(low.y, at.y - ball.radius), std::min(low.z, at.z - ball.radius)};
      high = {std::max(high.x, at.x + ball.radius), std::max(high.y, at.y + ball.radius), std::max(high.z, at.z + ball.radius)};
    }
    to.BoxMin = Place4(low), to.BoxMax = Place4(high);
  }

  struct BodyOf {
    std::vector<Ball> balls;
    Body body;
    BodyOf(std::span<const cBoarder::tBall> from, bool rider) {
      Vec3 low{1e9f, 1e9f, 1e9f}, high = low * -1.0f;
      for (const cBoarder::tBall& b : from) {
        const Vec3 at = ToVec3(b.Center) * kMetres;
        const float r = b.Radius * kMetres;
        balls.push_back({at, r});
        low = {std::min(low.x, at.x - r), std::min(low.y, at.y - r), std::min(low.z, at.z - r)};
        high = {std::max(high.x, at.x + r), std::max(high.y, at.y + r), std::max(high.z, at.z + r)};
      }
      const Vec3 middle = (low + high) * 0.5f;
      float reach = 0.0f;
      for (const Ball& b : balls) reach = std::max(reach, Length(b.centre - middle) + b.radius);
      body = {{middle, reach}, balls, rider};
    }
    BodyOf(const BodyOf&) = delete;
    BodyOf& operator=(const BodyOf&) = delete;
  };

  static bool Live(const tInstanceRecord* inst) { return (inst->m_iFlags & game::INST_CAN_BE_HIT) != 0; }

  // activateGroup
  void Focus(tInstanceRecord* inst) {
    const int script = game::getWScriptHeaderId(play_.Course, inst, game::kInstanceScript_OnFocus);
    play_.Commands = 0;
    if (script != -1 && !game::activeNode(inst)) game::cScriptNode::run(game::kBucket_Objects, script, inst, nullptr, nullptr, nullptr);
  }

  // cAIWorld::update: the squares around each rider come into use, and those that nobody is near any more go out of it.
  void Wake() {
    const CourseParts& parts = files_->parts;
    for (Sleeper& s : sleepers_) {
      const bool near = parts.size <= 0.0f || std::any_of(play_.Riders.begin(), play_.Riders.end(), [&](const cBoarder& r) {
        if (!r.IsKnown) return false;
        const Vec3 at = (ToVec3(r.Position) * kMetres - parts.corner) * (1.0f / parts.size);
        const i32 x = static_cast<i32>(std::floor(at.x)), y = static_cast<i32>(std::floor(at.y));
        return std::any_of(s.squares.begin(), s.squares.end(), [&](i32 square) { return std::abs(square % parts.across - x) <= 1 && std::abs(square / parts.across - y) <= 1; });
      });
      if (near && !s.awake) Focus(play_.getInstance(s.instance));
      s.awake = near;
    }
  }

  void Begin(const char* script) {
    play_.Commands = 0;
    game::restartScript(script);
    game::restartScript(points_ ? "ShowoffMode" : free_ ? "FreerideMode" : "RaceMode");
  }

  // The gate stands half open after the countdown, and the script for the start opens the rest once its own game's riders get
  // there. Another game's are through it by then: it opens for them as they set off, and six times as fast.
  void HurryGate() {
    for (game::cBxObjNode* node = play_.Buckets.first(game::kBucket_Objects); node; node = play_.Buckets.next(node, game::kBucket_Objects)) {
      if (static_cast<game::cBxTypeObjNode*>(node)->ObjNodeType != game::ATYPE_ANIMDELTA) continue;
      auto* const gate = static_cast<game::cAnimDeltaNode*>(node);
      if (gate->AnimComplete || gate->AnimSpeed <= 0.0f || gate->CurrTime <= gate->FromTime || gate->CurrTime >= gate->ToTime) continue;
      gate->Delta = gate->ToTime - gate->CurrTime;
      gate->AnimSpeed *= 6.0f;
    }
  }

  // What gives whoever touches it something and is gone then: multipliers, boosts.
  bool IsCollectable(tInstanceRecord* inst) {
    const int id = game::getWScriptHeaderId(play_.Course, inst, game::kInstanceScript_OnCollide);
    const game::tScriptData* script = id == -1 ? nullptr : game::getWScriptScript(play_.Course, id);
    bool gives = false, goes = false;
    for (int i = 0, at = 0; script && i < script->NumCommands; ++i) {
      const game::tScriptArgCommand* c = play_.getCommand(script, at);
      if (!c || c->Size <= 0) break;
      gives |= game::isGift(c->Type);
      if (c->Type == game::kScript_MakeNode && c->Size >= static_cast<int>(sizeof(game::tScriptCommand) + sizeof(int))) goes |= c->Args[0].Integer == game::ATYPE_DEAD || c->Args[0].Integer == game::ATYPE_DEBOUNCE;
      at += c->Size;
    }
    return gives && goes;
  }

  // Whether this machine's rider can still have one that a player here took away.
  bool StillFor(i32 number, size_t rider) const {
    const auto taken = taken_.find(number);
    return taken != taken_.end() && taken->second.gone && play_.Riders[rider].IsHere && std::find(taken->second.by.begin(), taken->second.by.end(), rider) == taken->second.by.end();
  }

  // Where everybody has their own things to take: gives a rider theirs, and true if that is all that happens. Only once all players
  // at this window have had it does it go as the game has it (false). Riders of other machines have theirs there.
  bool Collect(tInstanceRecord* inst, i32 number, size_t index) {
    if (shares_ || !IsCollectable(inst)) return false;
    cBoarder& rider = play_.Riders[index];
    if (!rider.IsHere) return true;
    if (const auto before = taken_.find(number); before != taken_.end() && before->second.gone && Live(inst)) taken_.erase(before);  // it came back
    Taken& taken = taken_[number];
    if (std::find(taken.by.begin(), taken.by.end(), index) != taken.by.end()) return true;
    taken.by.push_back(index);
    const size_t players = std::min(players_, play_.Riders.size());
    const bool last = index < players && static_cast<size_t>(std::count_if(taken.by.begin(), taken.by.end(), [&](size_t i) { return i < players; })) == players;
    if (last && Live(inst)) return taken.gone = true, false;
    play_.Commands = 0;
    play_.OnlyGives = true;
    game::cScriptNode::run(game::kBucket_Objects, game::getWScriptHeaderId(play_.Course, inst, game::kInstanceScript_OnCollide), inst, &rider, nullptr, nullptr);
    play_.OnlyGives = false;
    if (inst->Audio) collisionSound(&rider, inst);
    return true;
  }

  void Collide(tInstanceRecord* inst, cBoarder& rider, Vec3 place, Vec3 normal, float speed) {
    tCollideInfo hit;
    hit.Pos = Place4(place);
    const Vec3 way = ToVec3(rider.Velocity);
    hit.Direct = Way4(Length(way) > 1.0f ? Normalised(way) : normal * -1.0f);
    hit.Reflect = Way4(normal);
    hit.Vel = speed * 100.0f;
    const tIntersectInfo info{.Ipos = hit.Pos, .Inorm = hit.Reflect, .Inst = inst};
    game::cControllerNode* const node = game::activeNode(inst);
    const bool animates = node && node->isAnimObject();
    game::onInstanceCollide(inst, &rider, &hit, &info);
    // cBoarder::checkObjectCollisions: of what moves, only what stops a rider is heard.
    if (inst->Audio && (!animates || (inst->m_iFlags & game::INST_SOLID) != 0)) collisionSound(&rider, inst);
  }

  // What a rider is in: what nobody bumps into, and for one of another machine what they bump into there.
  void Touch(size_t index) {
    cBoarder& rider = play_.Riders[index];
    if (!rider.IsKnown) return;
    const BodyOf body(std::span(rider.Balls).first(kBodyBalls), true);  // or whoever stands in what sets something off never leaves it
    touches_.clear();
    ground_.PassesThings(body.body, touches_);
    if (!rider.IsHere) ground_.TouchesThings(body.body, touches_);
    // Everything once, the deepest first; the same order on every machine.
    std::sort(touches_.begin(), touches_.end(), [](const online::Touch& a, const online::Touch& b) { return a.depth != b.depth ? a.depth > b.depth : a.solid < b.solid; });
    met_.clear();
    for (const online::Touch& t : touches_) {
      const i32 known = ground_.Solid(t.solid).known;
      tInstanceRecord* inst = play_.getInstance(known);
      if (!inst || std::find(met_.begin(), met_.end(), known) != met_.end() || (!Live(inst) && !StillFor(known, index))) continue;
      met_.push_back(known);
      if (Collect(inst, known, index)) continue;
      Collide(inst, rider, t.place, t.normal, -Dot(t.normal, ToVec3(rider.Velocity) * kMetres));
    }
    // cBoarder::checkObjectCollisions: what rolls about.
    rollers_.clear();
    for (game::cBxObjNode* node = play_.Buckets.first(game::kBucket_Objects); node; node = play_.Buckets.next(node, game::kBucket_Objects)) {
      auto* typed = static_cast<game::cBxTypeObjNode*>(node);
      if (typed->isType(game::ATYPE_ROLLER)) rollers_.push_back(static_cast<game::cRollerNode*>(typed));
    }
    for (game::cRollerNode* roller : rollers_) {
      if (play_.isGone(roller)) continue;  // what one of them set off took it away
      t4Vector overlap, position;
      if (Length(ToVec3(roller->SphTree.transCenter) - ToVec3(rider.Position)) > roller->SphTree.GetRadius() + 300.0f) continue;
      if (!roller->SphTree.IsRiderTreeCollision(rider, overlap, position)) continue;
      const t4Vector away = !overlap;
      const float closing = away * (rider.Velocity - roller->pointVelocity(position));
      if (!(closing < 0.0f)) continue;
      constexpr float kRiderMass = 100.0f;
      const t4Vector arm = position - roller->Pose.P;
      const float turn = away * ((roller->getInvMOI() * (arm % away)) % arm);
      const float impulse = closing * 1.3f / (turn + roller->getInvM() + 1.0f / kRiderMass);
      roller->applyImpulse(arm, impulse * away);
      roller->startRolling(&rider);
    }
  }

  void ShowAll() {
    now_.sheets.clear(), now_.bursts.clear();
    onPaths_.clear();
    for (game::cBxObjNode* node = play_.Buckets.first(game::kBucket_Objects); node; node = play_.Buckets.next(node, game::kBucket_Objects)) {
      const auto* typed = static_cast<const game::cBxTypeObjNode*>(node);
      if (typed->ObjNodeType == game::ATYPE_SPLINEPATH) onPaths_[static_cast<const game::cSplinePathNode*>(typed)->instance()] = static_cast<const game::cSplinePathNode*>(typed);
    }
    for (Changing& c : changing_) Show(c);
    for (size_t i = 0; i < rails_.size(); ++i) {
      if (rails_[i]) ground_.SetRail(static_cast<u32>(i), (rails_[i]->m_iFlags & game::RAIL_ON) != 0);
    }
    for (const int bucket : {game::kBucket_Emitters, game::kBucket_Objects}) {
      for (game::cBxObjNode* node = play_.Buckets.first(bucket); node; node = play_.Buckets.next(node, bucket)) {
        const auto* typed = static_cast<const game::cBxTypeObjNode*>(node);
        if (typed->ObjNodeType == game::ATYPE_EMITTER) Burst(static_cast<const game::cEmitterNode*>(typed)->Effect);
        else if (typed->ObjNodeType == game::ATYPE_COLLIDEEMITTER) Burst(static_cast<const game::cCollideEmitterNode*>(typed)->Effect);
        else if (typed->ObjNodeType == game::ATYPE_PARTICLE) Burst(static_cast<const game::cParticleNode*>(typed)->Effect);
      }
    }
  }

  // tNodeEffect::init and render, for the engine's own particles.
  void Burst(const game::tNodeEffect& effect) {
    const game::tParticleData& d = effect.Data;
    const float* numbers = &d.Duration;
    for (size_t i = 0; i < (offsetof(game::tParticleData, TextureId) - offsetof(game::tParticleData, Duration)) / 4; ++i) {
      if (!std::isfinite(numbers[i]) || std::abs(numbers[i]) > 1e6f) return;
    }
    if (d.NumParticles <= 0 || !(d.Damp > 1e-3f) || !(d.Life > 0.0f) || d.TextureId < 0 || static_cast<size_t>(d.TextureId) >= effects_.size() || effects_[static_cast<size_t>(d.TextureId)] < 0) return;
    CourseBurst burst;
    CourseEmitter& e = burst.emitter;
    const auto way = [&](float x, float y, float z) { return ToVec3(effect.Transform * t4Vector(x, y, z, 0.0f)) * kMetres; };
    enum { kAdd, kAlpha, kScale, kKeep, kDarken, kOpaque, kInvert, kSubtract };  // kParticleBlendModes
    e.textures = {effects_[static_cast<size_t>(d.TextureId)]};
    e.blend = d.BlendMode == kAdd ? SpriteBlend::Add : d.BlendMode == kSubtract ? SpriteBlend::Subtract : SpriteBlend::Alpha;
    e.count = static_cast<u32>(std::min(d.NumParticles, 1024));
    e.trail = static_cast<u32>(std::clamp(d.NumBlur, 1, 32));
    e.trailStep = d.BlurStep;
    e.pace = d.Damp;
    e.life = d.Life, e.lifeRange = std::min(d.LifeR, d.Life);
    e.size = e.endSize = d.Size * kMetres, e.sizeRange = d.SizeR * kMetres;
    e.place = ToVec3(effect.Transform * t4Vector(d.OffX, d.OffY, d.OffZ, 1.0f)) * kMetres;
    e.spread = {way(d.R0X, d.R0Y, d.R0Z), way(d.R1X, d.R1Y, d.R1Z)};
    e.velocity = way(d.VelX, d.VelY, d.VelZ);
    e.velocitySpread = {way(d.R0VX, d.R0VY, d.R0VZ), way(d.R1VX, d.R1VY, d.R1VZ), way(d.R2VX, d.R2VY, d.R2VZ)};
    e.force = Vec3{d.ForceX, d.ForceY, d.ForceZ} * kMetres;
    e.colour = {d.StartColR, d.StartColG, d.StartColB, d.StartColA}, e.endColour = {d.EndColR, d.EndColG, d.EndColB, d.EndColA};
    e.colourSpread = {{{d.R0R, d.R0G, d.R0B, d.R0A}, {d.R1R, d.R1G, d.R1B, d.R1A}}};
    if (d.BlendMode == kDarken) {  // black over it
      for (std::array<float, 4>* c : {&e.colour, &e.endColour, &e.colourSpread[0], &e.colourSpread[1]}) (*c)[0] = (*c)[1] = (*c)[2] = 0.0f;
    }
    if (!Finite(e.place) || !Finite(e.velocity)) return;
    const bool endless = d.Duration < 0.0f;
    burst.age = effect.Age + (endless ? d.Life + d.LifeR * 0.5f : 0.0f);  // one without end has all of its particles from the start
    burst.lasts = endless ? -1.0f : d.Duration;
    burst.number = effect.Number;
    burst.stopped = effect.Stopped;
    now_.bursts.push_back(std::move(burst));
  }

  // Tells the pictures and the ground how one of them is now.
  void Show(Changing& c) {
    tInstanceRecord* inst = play_.getInstance(c.instance);
    game::cControllerNode* node = game::activeNode(inst);
    std::array<t4Matrix, game::MAX_MODEL_MESHES> meshes;
    const int posed = node ? node->pose(meshes.data()) : (inst->m_iFlags & game::INST_DRAWN_BY_COURSE) != 0 ? 0 : -1;
    ThingNow& now = now_.things[c.thing];
    now.picture = node ? node->picture() : 0;
    now.look = static_cast<u8>(node ? node->look() : game::kLook_Own);
    game::t2Vector slid(0.0f, 0.0f);
    now.scroll = node && node->scroll(&slid) && std::isfinite(slid.x()) && std::isfinite(slid.y()) ? Vec2(slid.x(), slid.y()) : Vec2(0.0f, 0.0f);
    if (const auto on = onPaths_.find(inst); on != onPaths_.end()) return Follow(c, *on->second);
    now.pieces.resize(static_cast<size_t>(inst->m_Model->m_iNumMeshes));
    std::array<t4Vector, game::GRID_VERTICES> grid;
    if (node && node->grid(grid.data()) == static_cast<int>(grid.size())) {
      const auto quad = quads_.find(c.instance);
      if (quad != quads_.end()) {
        CourseSheet& sheet = now_.sheets.emplace_back(*quad->second->bends);
        static_assert(game::GRID_ROWS == CourseSheet::kRows);
        sheet.points.resize(grid.size());
        for (size_t i = 0; i < grid.size(); ++i) sheet.points[i] = ToVec3(grid[i]) * kMetres;
        if (!std::all_of(sheet.points.begin(), sheet.points.end(), Finite)) now_.sheets.pop_back();
      }
    }
    now.shown = posed > 0 || (posed == 0 && (inst->m_iFlags & game::INST_VISIBLE) != 0);
    const size_t count = static_cast<size_t>(inst->m_Model->m_iNumMeshes);
    if (posed > 0 || !c.still) {
      if (posed <= 0) game::stillPose(inst, inst->m_fmTransform, meshes.data());
      now.pieces.resize(count);
      for (size_t i = 0; i < count; ++i) {
        const Split at(meshes[i]);
        if (at.good) now.pieces[i] = at.place;
      }
    }
    c.still = posed <= 0;
    // What breaks into pieces is hit where it stood.
    const bool along = node && node->isAnimObject();
    for (const u32 solid : solids_[static_cast<size_t>(c.instance)]) {
      const CourseSolid& s = ground_.Solid(static_cast<i32>(solid));
      ground_.Put(solid, Live(inst) || s.passes, along && s.piece < now.pieces.size() ? now.pieces[s.piece] : s.place);
    }
  }

  // What goes along a path is drawn at each of its places there, and one by itself is hit there too.
  void Follow(Changing& c, const game::cSplinePathNode& path) {
    ThingNow& now = now_.things[c.thing];
    path.pose(&along_);
    now.shown = !along_.empty();
    now.pieces.resize(along_.size());
    for (size_t i = 0; i < along_.size(); ++i) {
      const Split at(along_[i]);
      if (at.good) now.pieces[i] = at.place;
    }
    c.still = false;
    for (const u32 solid : solids_[static_cast<size_t>(c.instance)]) {
      const CourseSolid& s = ground_.Solid(static_cast<i32>(solid));
      ground_.Put(solid, path.getNumPoses() == 1 && Live(play_.getInstance(c.instance)), s.piece < now.pieces.size() ? now.pieces[s.piece] : s.place);
    }
  }

  // --- cCourseGround

  bool quadOf(tInstanceRecord* inst, game::t3Vector* verts, game::t3Vector* normal) override {
    const auto quad = quads_.find(play_.indexOf(inst));
    if (quad == quads_.end()) return false;
    const auto three = [](Vec3 v) { return game::t3Vector(v.x, v.y, v.z); };
    // The node puts the model's size back in.
    const game::t3Vector& scale = inst->m_Model->Scale;
    const Vec3 size{std::max(scale.Vector.X, 1.0f), scale.Vector.Y, scale.Vector.Z};
    const auto part = [](float v, float s) { return s != 0.0f ? v / s : 0.0f; };
    for (size_t i = 0; i < 4; ++i) {
      const Vec3 v = quad->second->corners[i];
      verts[i] = three({part(v.x, size.x), part(v.y, size.y), part(v.z, size.z)});
      normal[i] = three(quad->second->out);
    }
    return true;
  }
  static bool Tell(const online::Touch& t, tIntersectInfo* info) {
    info->Ipos = Place4(t.place), info->Inorm = Way4(t.normal), info->Inst = nullptr;
    return true;
  }
  float riderIn(const cBoarder& rider, tInstanceRecord* inst, tIntersectInfo* info) override {
    // A pad is a box sunk into the snow: whoever rides over it is in it, however deep (cBoarderSphereTree::IsTriCollision).
    BodyOf body(rider.Balls, false);
    body.body.deep = true;
    float depth = 0.0f;
    for (const u32 solid : solids_[static_cast<size_t>(play_.indexOf(inst))]) {
      online::Touch t;
      if (ground_.TouchesOne(solid, body.body, t) && t.depth > depth && Tell(t, info)) depth = t.depth;
    }
    return depth * 100.0f;
  }
  float Deepest(tIntersectInfo* info) {
    float depth = 0.0f;
    for (const online::Touch& t : touches_) {
      if (t.solid >= 0) {
        const tInstanceRecord* inst = play_.getInstance(ground_.Solid(t.solid).known);
        if (inst && !Live(inst)) continue;
      }
      if (t.depth > depth && Tell(t, info)) depth = t.depth;
    }
    return depth * 100.0f;
  }
  float ballsInTerrain(const game::cBallTree& tree, tIntersectInfo* info) override {
    const BodyOf body(tree.Balls, false);
    touches_.clear();
    ground_.TouchesGround(body.body, {}, touches_);
    return Deepest(info);
  }
  float ballsInThings(const game::cBallTree& tree, tIntersectInfo* info) override {
    const BodyOf body(tree.Balls, false);
    touches_.clear();
    ground_.TouchesThings(body.body, touches_);
    return Deepest(info);
  }

  void collisionSound(cBoarder* rider, tInstanceRecord* inst) override {
    if (rider) Hear({.thing = play_.indexOf(inst), .place = ToVec3(rider->Position) * kMetres, .speed = Length(ToVec3(rider->Velocity)) * kMetres});
  }
  void worldSound(tInstanceRecord* inst, int sound) override {
    if (sound >= 0) Hear({.thing = play_.indexOf(inst), .sound = sound});
  }
  void Hear(LifeNoise noise) {
    constexpr size_t kMost = 256;  // where nobody takes them; of a step, only the first few can be told apart
    if (noises_.size() < kMost) noises_.push_back(noise);
  }

  std::shared_ptr<CourseFiles> files_;
  const std::vector<i32>& effects_;
  std::map<int, const LifeThing*> quads_;  // the instances that can bend
  Ground& ground_;
  bool points_, free_, otherRules_, shares_;
  size_t players_;  // the first riders, who play at this window
  struct Taken {
    std::vector<size_t> by;
    bool gone = false;
  };
  std::map<i32, Taken> taken_;  // without shares_: who has had what, by the thing's number
  cCoursePlay play_;
  std::vector<std::vector<u32>> solids_;  // each instance's, in the ground
  std::vector<Changing> changing_;
  std::vector<const game::tSplineRecord*> rails_;  // each of the ground's
  std::map<const tInstanceRecord*, const game::cSplinePathNode*> onPaths_;
  std::vector<t4Matrix> along_;
  struct Sleeper {
    int instance = 0;
    std::vector<i32> squares;  // of the course's parts, where it is
    bool awake = false;
  };
  std::vector<Sleeper> sleepers_;  // what does something once somebody comes near
  size_t most_ = 0;
  ThingsNow now_;
  std::vector<LifeGift> gifts_;
  std::vector<LifeNoise> noises_;
  std::vector<online::Touch> touches_;
  std::vector<i32> met_;
  std::vector<game::cRollerNode*> rollers_;
  bool counting_ = false, begun_ = false;
};

class Details final : public CourseDetails {
public:
  Details(std::shared_ptr<CourseFiles> files, std::vector<LifeThing> things, std::vector<i32> effects, std::vector<int> whenNear)
      : files_(std::move(files)), things_(std::move(things)), effects_(std::move(effects)), whenNear_(std::move(whenNear)) {}
  const char* GameId() const override { return "tricky"; }
  std::unique_ptr<CourseLife> NewLife(Ground& ground, const LifeRace& race) const override {
    return std::make_unique<Life>(files_, things_, effects_, whenNear_, ground, race);
  }
  std::optional<double> TimeLimit(std::string_view courseId, EventKind kind) const override { return EventSeconds(courseId, kind); }
  std::unique_ptr<CourseSounds> LoadSounds(std::string* error) const override { return LoadCourseSounds(files_, error); }

  OwnCourse Own(const Ground& ground) const {
    const game::tResolveFile& file = files_->course.File();
    OwnCourse own{.venue = files_->venue, .paths = &files_->paths, .patches = {}, .solids = {}, .rails = {}, .lights = {}};
    const auto in = [](i32 number, int count) { return number >= 0 && number < count; };
    for (u32 i = 0; i < ground.PatchCount(); ++i) {
      const i32 known = ground.Patch(i).known;
      own.patches.push_back(in(known, file.NumPatches) ? static_cast<int>(file.Patches[known].m_eSurfaceType) : -1);
    }
    for (size_t i = 0; i < ground.SolidCount(); ++i) {
      const i32 known = ground.Solid(static_cast<i32>(i)).known;
      own.solids.push_back(in(known, file.NumInstances) ? static_cast<int>(file.Instances[known].Scripts->SurfaceType) : -1);
    }
    for (u32 i = 0; i < ground.RailCount(); ++i) {
      const game::tSplineRecord* rail = game::getRail(&files_->course.Play().Resolver.RefMan, ground.Rail(i).known);
      own.rails.push_back(rail ? static_cast<int>(rail->m_eSurfaceType) : -1);
    }
    for (int i = 0; i < file.NumLights; ++i) {
      const game::tLightRecord& l = file.Lights[i];
      float numbers[9], cone[2] = {l.SpotCosine, l.SpotFalloff};
      std::memcpy(numbers, &l.Colour, sizeof(numbers));  // and its direction and place
      const auto real = [](float v) { return std::isfinite(v) && std::abs(v) < 1e8f; };
      if (std::all_of(std::begin(numbers), std::end(numbers), real) && std::all_of(std::begin(cone), std::end(cone), real) && std::abs(l.SpotFalloff) < 1000.0f) own.lights.push_back(&l);
      else own.lights.push_back(nullptr);
    }
    own.lightLists = &files_->lightLists;
    const auto& areas = files_->course.Play().Resolver.RefMan;
    for (size_t i = 0; i < own.areas.size(); ++i) {
      const auto* model = game::ps2_ptr_cast<const game::tInstanceRecord*>(const_cast<game::cCourseRefMan&>(areas).findInstanceByHash(game::bxStringHash(i == 0 ? "Mdl_StageArea_Start_0" : "Mdl_StageArea_Finish_0")));
      if (model) std::memcpy(own.areas[i].emplace().data(), &model->m_fmTransform, sizeof(float) * 16);
    }
    return own;
  }

private:
  std::shared_ptr<CourseFiles> files_;
  std::vector<LifeThing> things_;
  std::vector<i32> effects_;
  std::vector<int> whenNear_;
};

}  // namespace

std::optional<OwnCourse> OwnCourseOf(const Ground& ground) {
  const CourseDetails* details = ground.Details();
  if (!details || details->GameId() != std::string_view("tricky")) return std::nullopt;
  return static_cast<const Details*>(details)->Own(ground);  // its content makes no others
}

std::shared_ptr<const CourseDetails> MakeCourseDetails(std::shared_ptr<CourseFiles> files, std::vector<LifeThing> things, std::vector<i32> effects, std::vector<int> whenNear) {
  return std::make_shared<Details>(std::move(files), std::move(things), std::move(effects), std::move(whenNear));
}

}  // namespace ssx::online::tricky
