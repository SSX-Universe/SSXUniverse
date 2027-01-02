// What an SSX 3 course does while people ride there by another game's rules (online/include/ssx/online/course_life.h): the
// game's own world, scripts and things, as in a race of its own (Stage, with StageRules::courseOnly), with the riders in it
// only to set things off. What it does to them is handed to their own game, and what they bump into is kept as it is there.
#include "course_world.h"
#include "rider_shade.h"
#include "show.h"
#include "sounds.h"
#include "stage.h"
#include "things.h"
#include "ssx/core/log.h"
#include "ssx/online/course_life.h"
#include "ssx/online/course_picture.h"
#include "ssx/online/ground.h"

#include "object/instancenode.h"
#include "object/railmodifier.h"
#include "object/spline3d.h"
#include "visualfx/avalanche.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ssx::online::ssx3 {
namespace {

using game::t4Matrix;
using game::t4Vector;
using game::tInstanceRecord;

class Life final : public online::CourseLife {
public:
  Life(online::Ground& ground, const online::LifeRace& race)
      : ground_(ground), stage_(ground, race.route ? *race.route : online::CourseRoute{}, race.courseId, Everybody(race), "", true, {.kind = race.kind, .sharesCollectables = race.sharesCollectables, .courseOnly = true, .players = race.players}) {
    for (size_t i = 0; i < ground_.SolidCount(); ++i) {
      const online::CourseSolid& s = ground_.Solid(static_cast<i32>(i));
      if (s.known >= 0 && s.loose) solids_.push_back(static_cast<u32>(i));
    }
    for (u32 i = 0; i < ground_.RailCount(); ++i) {
      if (ground_.Rail(i).known >= 0) rails_.push_back(i);
    }
    Show();
  }

  bool Loaded() const { return stage_.DrawsCourse(); }

  void Look(const online::CameraView& from, float renderDistance, size_t player) override { stage_.Look(from, renderDistance, player); }
  online::CoursePicture* Picture(rhi::Device& device) override { return stage_.Picture(device); }

  void Step(std::span<const online::LifeRider> riders, online::RidePhase phase, float waits) override {
    here_.assign(stage_.Count(), false);
    for (size_t i = 0; i < stage_.Count(); ++i) {
      const online::LifeRider* from = i < riders.size() && riders[i].known ? &riders[i] : nullptr;
      if (!from || !Real(from->board.offset) || !Real(from->velocity)) {
        stage_.Place(i, nullptr);
        continue;
      }
      here_[i] = from->here;
      online::RiderState state;
      state.board = from->board, state.velocity = from->velocity, state.inAir = from->inAir, state.fallen = from->fallen, state.onRail = from->onRail;
      state.doing = Doing{.motion = from->fallen ? game::MS_Wipeout : from->onRail ? game::MS_Railslide : from->inAir ? game::MS_Air : game::MS_Ground}.Pack();
      stage_.Is(i, from->computer, from->here);
      stage_.Place(i, &state);
      stage_.Body(i, from->bones);
    }
    online::RideInput input;
    input.phase = phase, input.waits = waits;
    stage_.Step(std::span(&input, 1));
    shades_.resize(stage_.Count()), lit_.resize(stage_.Count());
    for (size_t i = 0; i < stage_.Count(); ++i) {
      const online::LifeRider* now = i < riders.size() && riders[i].known ? &riders[i] : nullptr;
      if (!now || !Real(now->board.offset)) continue;
      const online::RiderFlight& f = now->flight;
      const bool foreseen = f.landsIn > 0.0f && Real(f.landsAt);
      shades_[i].Step(ground_, {.at = now->board.offset, .onRail = now->onRail, .inAir = now->inAir, .inTunnel = stage_.Rider(i).InTunnel, .foreseen = foreseen, .landsIn = f.landsIn,
                                .whole = foreseen ? std::clamp(f.since, 0.0f, 60.0f) + f.landsIn : 0.0f, .landsAt = f.landsAt});
      lit_[i] = {shades_[i].sun, shades_[i].inside};
    }
    HandOut();
    Show();
    gateDrops_ = counts_ && phase == online::RidePhase::Riding;
    counts_ = phase == online::RidePhase::Waiting && waits > 0.0f;
    Hear();
  }

  online::LifeAnswer Met(const online::LifeHit& hit) override {
    online::LifeAnswer answer;
    if (hit.solid < 0 || static_cast<size_t>(hit.solid) >= ground_.SolidCount()) return answer;
    const online::CourseSolid& s = ground_.Solid(hit.solid);
    if (s.known < 0) return answer;
    const StageHit is = stage_.Hit(hit.rider, static_cast<u32>(s.known), static_cast<int>(s.piece), hit.place, hit.normal, hit.velocity);
    here_.resize(std::max(here_.size(), stage_.Count()), false);
    if (hit.rider < here_.size()) here_[hit.rider] = true;
    HandOut();
    return {.there = is.there, .mass = is.mass, .givesWay = !is.rebounds};
  }

  std::vector<online::LifeGift> TakeGifts() override { return std::exchange(gifts_, {}); }
  const online::ThingsNow& Things() const override { return nothing_; }  // its own picture has them
  const online::RiderLit* Lit(size_t rider) const override { return rider < lit_.size() ? &lit_[rider] : nullptr; }
  std::vector<online::LifeNoise> TakeNoises() override { return std::exchange(noises_, {}); }

private:
  static bool Real(Vec3 v) { return online::Length(v) < 1e6f; }  // false for what isn't a number, too
  static std::vector<StageRider> Everybody(const online::LifeRace& race) {
    return std::vector<StageRider>(std::clamp<size_t>(race.riders, 1, Stage::kMostRiders), StageRider{nullptr, race.start, race.direction, online::MovedBy::Elsewhere});
  }

  // cRider::flagEventWorld and the rest of what the course's scripts do to riders, in neutral terms.
  void HandOut() {
    using Kind = online::LifeGift::Kind;
    using From = game::cRider::tGiven;
    ++step_;
    resets_.resize(here_.size());
    for (const From& g : stage_.TakeGiven()) {
      const size_t rider = static_cast<size_t>(g.Rider);
      if (rider >= here_.size() || !here_[rider] || !std::isfinite(g.Amount)) continue;
      online::LifeGift gift{.rider = rider, .amount = g.Amount};
      switch (g.Kind) {
        case From::kGiven_Boost:
          gift.by = Three(g.By) * kMetres;
          if (!Real(gift.by) || online::Length(gift.by) < 1e-5f) continue;
          break;
        case From::kGiven_Transport: {
          const Vec3 at = Three(g.At) * kMetres, ahead = online::Normalised(Three(g.By));
          if (!Real(at) || !(online::Length(ahead) > 0.5f)) continue;
          gift.kind = Kind::Move;
          gift.place.offset = at, gift.place.y = ahead;
          gift.place.x = online::Normalised(online::Cross(ahead, {0, 0, 1})), gift.place.z = online::Cross(gift.place.x, ahead);
          break;
        }
        case From::kGiven_Shake: {
          // cCamera::shakeCamera with an avalanche's kCamShakeValues, for which it fades over 200 m.
          constexpr float kMost = 0.4f, kUntil = 20000.0f, kDistance = 10.0f;  // the last: metres, about what it looks at
          gift.kind = Kind::Shake;
          gift.amount = std::clamp(2.0f - 2.0f * std::max(g.Amount, 0.0f) / kUntil, 0.0f, 1.0f) * kMost / kDistance;
          gift.seconds = 1.0f / 30.0f;  // it is said again as long as it goes on
          if (gift.amount <= 0.0f) continue;
          break;
        }
        case From::kGiven_Event:
          switch (g.Event) {
            case 1: gift.kind = Kind::SpeedBoost; break;
            case 2: gift.kind = Kind::TrickBoost; break;
            case 3: gift.kind = Kind::Multiplier; break;
            case 4: gift.kind = Kind::Boost; break;
            case 5: {
              // Said every step that somebody is where nobody should be. Another game may put them back within the same place,
              // which they have to be let out of.
              constexpr u32 kLeave = 5 * 60;  // steps
              Reset& r = resets_[rider];
              const bool goesOn = r.last != 0 && step_ - r.last <= 2;
              if (!goesOn) r.since = step_;
              r.last = step_;
              if ((step_ - r.since) % kLeave != 0 || (goesOn && r.since == step_)) continue;
              gift.kind = Kind::Reset;
              break;
            }
            case 6: gift.kind = Kind::Points; break;
            default: continue;
          }
          break;
      }
      gifts_.push_back(gift);
    }
  }

  // Keeps what riders bump into and slide on where the game has it now, as far as that part of the mountain is loaded.
  void Show() {
    stage_.Enter();
    const CourseWorld& world = stage_.World();
    for (const u32 i : solids_) {
      constexpr int kInTheWay = 0x60;  // cOverlapList::staticObjectIntersect's: standing, or moved by a node
      const online::CourseSolid& s = ground_.Solid(static_cast<i32>(i));
      const tInstanceRecord* thing = world.Thing(static_cast<u32>(s.known));
      if (!thing || static_cast<int>(s.piece) >= thing->m_pModel->m_iNumMeshes) {
        if (s.motion < 0) ground_.Put(i, true, s.place);
        continue;
      }
      const bool there = (thing->m_iFlags & kInTheWay) != 0;
      if (!there || (!thing->m_pActiveNode && s.motion < 0)) {
        ground_.Put(i, there, s.place);
        continue;
      }
      t4Matrix at;
      game::cInstanceNode::buildMeshMat(thing, static_cast<int>(s.piece), at);
      ground_.Put(i, true, {Three(at.getXAxis()), Three(at.getYAxis()), Three(at.getZAxis()), Three(at.getOffset()) * kMetres});
    }
    for (const u32 i : rails_) {
      constexpr int kRail = 1;  // SceneScripts::Spline's
      const game::tSplineRecord* spline = world.Spline(static_cast<u32>(ground_.Rail(i).known));
      ground_.SetRail(i, !spline || (spline->m_iFlags & kRail) != 0);
    }
    // Rails that are fixed to a thing which moves, such as a tree that falls (cRailModifier), go with it.
    const std::vector<u32> before = std::exchange(movedRails_, {});
    for (game::cRailModifier* fixed : stage_.App().MovedRails) {
      const auto rail = std::find_if(rails_.begin(), rails_.end(), [&](u32 i) { return ground_.Rail(i).known == static_cast<i32>(fixed->SplineId.m_ID); });
      if (rail == rails_.end()) continue;
      t4Matrix at;
      fixed->getInvMat(at);  // which is the way it has gone since it was fixed there
      ground_.PutRail(*rail, {Three(at.getXAxis()), Three(at.getYAxis()), Three(at.getZAxis()), Three(at.getOffset()) * kMetres});
      movedRails_.push_back(*rail);
    }
    for (const u32 i : before) {
      if (std::find(movedRails_.begin(), movedRails_.end(), i) == movedRails_.end()) ground_.PutRail(i, {});
    }
  }

  // What its things said to the game's sound system, for MakeCourseSounds.
  void Hear() {
    auto show = std::make_shared<RideShow>();
    RideNoise& n = show->noise;
    const game::cPlayer& r = stage_.Rider();
    n.gateDrops = gateDrops_;
    n.at = Three(r.Orientation.P), n.velocity = Three(r.Velocity);
    for (const game::tSoundCall& c : stage_.App().Heard[0]) {
      RideNoise::Call call{c.What, c.A, c.B, c.Motion, c.Surface, c.Uber, c.Id, {c.X, c.Y, c.Z}, c.With, c.With2};
      if (c.What == game::kSC_CollisionSound && c.With >= 0 && static_cast<size_t>(c.With) < stage_.Count()) {
        call.at = Three(stage_.Rider(static_cast<size_t>(c.With)).Orientation.P);
      }
      n.calls.push_back(call);
    }
    const game::tAvalanchePositionalData near = game::cAvalanche::getAvalancheDataByPosition(game::t3Vector(r.Orientation.P));
    if (near.m_numNodes > 0) {
      n.avalancheAt = Three(near.m_averagePosition), n.avalancheScale = near.m_averageScale;
      n.avalancheDistance = near.m_distance, n.avalancheParts = near.m_numNodes;
    }
    noises_.clear();  // of a step nobody listened to
    noises_.push_back({.details = std::move(show)});
  }

  online::Ground& ground_;
  Stage stage_;
  std::vector<u32> solids_, rails_;  // the ground's that are the game's things and splines
  std::vector<u32> movedRails_;      // those of them that are somewhere else than at first
  std::vector<bool> here_;           // whom this machine moves
  std::vector<online::LifeGift> gifts_;
  struct Reset {
    u32 since = 0, last = 0;  // steps
  };
  std::vector<Reset> resets_;
  u32 step_ = 0;
  bool counts_ = false, gateDrops_ = false;  // the countdown; the step after it
  std::vector<RiderShade> shades_;
  std::vector<online::RiderLit> lit_;
  std::vector<online::LifeNoise> noises_;
  online::ThingsNow nothing_;
};

}  // namespace

std::unique_ptr<online::CourseLife> SceneThings::NewLife(online::Ground& ground, const online::LifeRace& race) const {
  auto life = std::make_unique<Life>(ground, race);
  if (life->Loaded()) return life;
  log::Warn("SSX Online: nothing on this SSX 3 course does anything, as its world can't be loaded");
  return nullptr;
}

std::unique_ptr<online::CourseSounds> SceneThings::LoadSounds(std::string* error) const { return MakeCourseSounds(filesDir_, *this, error); }

}  // namespace ssx::online::ssx3
