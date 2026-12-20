// SSX 3 as a way to play SSX Online. Riders are moved, animated, scored and filmed by the game's own code (stage.h); here
// is what the online engine wants to know of them.
#include "ssx/online/ssx3/style.h"

#include "hud.h"
#include "show.h"
#include "sounds.h"
#include "stage.h"

#include "ai/airpredictor.h"
#include "ai/rideranim.h"
#include "ai/riderhandler.h"
#include "ai/ridermetrix.h"
#include "camera/camera.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace ssx::online::ssx3 {
namespace {

using online::Cross;
using online::Dot;
using online::GroundKind;
using online::Length;
using online::Normalised;
using online::Vec3;

constexpr float kStep = 1.0f / 60.0f;

// Goes round from 0 to `most` (updateAnimPlayCycle), and once from 0 to 1 (updateAnimPlayOnce).
void GoRound(float& frame, float by, float most) {
  frame += by;
  while (frame > most) frame -= most;
}
void GoOnce(float& frame, float by) { frame = frame >= 1.0f ? -1.0f : std::min(frame + by, 1.0f); }

online::Placement ToPlacement(const game::tPose& pose, float size) {
  game::t4Matrix m;
  pose.matrix(m);
  return {Three(m.getXAxis()) * size, Three(m.getYAxis()) * size, Three(m.getZAxis()) * size, Three(pose.P) * kMetres};
}

class Ssx3Rider final : public online::Rider {
public:
  Ssx3Rider(const online::Ground& ground, const online::CourseRoute& route, std::shared_ptr<const RiderMoves> moves, const std::string& controls, Vec3 start, Vec3 direction)
      : ground_(ground), figure_(moves != nullptr), stage_(ground, route, std::move(moves), controls, start, direction) {
    stage_.Enter();
    stage_.Camera()->update();
    Show();
  }

  void Step(const online::RideInput& input) override {
    stage_.Step(input);
    Show();
  }
  const online::RiderState& State() const override { return state_; }

private:
  bool Down() const { return R().getMotionState() == game::MS_Wipeout; }
  bool DownOnTheGround() const { return Down() && R().getWipeoutMotionState() == game::cWipeoutMotionState::kWMS_Ground; }
  bool InAir() const { return R().getMotionState() == game::MS_Air || (Down() && !DownOnTheGround()); }
  game::cPlayer& R() const { return stage_.Rider(); }
  // Along the board, across it and off it.
  online::Placement Board() const { return ToPlacement(R().AnimModel->getSkelPose()[R().BoardRootSkelIndex], 1.0f); }

  void Show() {
    game::cPlayer& r = R();
    const float size = r.AnimModel->getLengthScale();
    const online::Placement board = Board();
    // Its front is the way the rider faces, whichever end of the board that is.
    const float ahead = Dot(board.x, Three(r.getFront())) < 0.0f ? -1.0f : 1.0f;
    state_.board = {Cross(board.x * ahead, board.z), board.x * ahead, board.z, board.offset};
    if (figure_) {
      const game::cAnimModel& model = *r.AnimModel;
      state_.bones.resize(static_cast<size_t>(model.TotalBones));
      for (size_t i = 0; i < state_.bones.size(); ++i) state_.bones[i] = ToPlacement(model.SkelPoses[i], size);
      size_t shapes = 0;
      for (int i = 0; i < model.NumModelParts; ++i) shapes += static_cast<size_t>(model.ModelRefs[i].NumMorphTargs);
      state_.shapes.assign(model.MorphChannels, model.MorphChannels + shapes);
    }
    state_.velocity = Three(r.getVelocity()) * kMetres;
    state_.inAir = InAir();
    state_.onRail = r.getMotionState() == game::MS_Railslide;
    state_.pressing = Track(board);
    LightUp();
    const float through = r.FadePercent;  // of being put back
    state_.fade = r.getControlState() == game::CS_Reset ? std::clamp(1.0f - std::abs(through * 2.0f - 1.0f), 0.0f, 1.0f) : 0.0f;

    auto show = std::make_shared<RideShow>();
    ShowTricks(*show);
    ShowNoise(show->noise);
    state_.details = std::move(show);

    game::cCamera& camera = *stage_.Camera();
    const Vec3 way = Normalised(Three(camera.getDirection()));
    // The game's angle is half of what a 4:3 picture shows across; ours is the whole of what any shows up and down.
    state_.camera = {.position = Three(camera.getPosition()) * kMetres,
                     .yaw = std::atan2(way.y, way.x),
                     .pitch = std::atan2(way.z, std::hypot(way.x, way.y)),
                     .fieldOfView = 2.0f * std::atan(std::tan(camera.getFOV()) * 0.75f)};
  }

  // The light the ground around them sends back (cRenderStateMan::update): the snow's under them while they ride, as it was
  // while they are on a rail; in the air it goes towards full light, and near the end of a flight towards that of where they
  // will land.
  void LightUp() {
    constexpr float kOnGround = 0.9f, kInAir = 0.02f, kMostLanding = 0.1f, kTaken = 0.5f;  // of the difference, each step
    float target = 1.0f, part = kInAir;
    const game::cPlayer& r = R();
    const game::cAirPredictor& flight = *r.AirPredictor;
    if (state_.onRail) {
      target = std::max(sun_, 0.0f), part = 0.0f;
    } else if (state_.inAir) {
      const float whole = flight.TotalAirTime, fades = std::min(std::max(whole * 0.5f, 2.0f), whole);
      if (flight.isSimDone() && flight.getAirTimeLeft() < fades) {
        target = ground_.Sun(Three(flight.GuessLandPosition) * kMetres);
        part = std::clamp((fades - flight.getAirTimeLeft()) / std::max(fades, kStep), 0.0f, kMostLanding);
      }
    } else {
      target = ground_.Sun(Three(r.Orientation.P) * kMetres), part = kOnGround;
    }
    if (sun_ < 0.0f) {
      sun_ = state_.sun = ground_.Sun(Three(r.Orientation.P) * kMetres);
      return;
    }
    sun_ += (target - sun_) * part;
    state_.sun += (sun_ - state_.sun) * kTaken;
  }

  // The track they leave: between the corners of the board that stick out furthest to either side of the way they go
  // (visualfx/boardtrailfx.cpp, cBoardTrailFX::shouldPlow and update). Somebody who lies in the snow leaves one as wide as
  // they are, where the game takes it from their hands and feet.
  online::Pressing Track(const online::Placement& board) const {
    online::Pressing t;
    const game::cPlayer& r = R();
    const bool lies = DownOnTheGround();
    if (r.getMotionState() != game::MS_Ground && !lies) return t;
    switch (static_cast<GroundKind>(r.SurfaceType)) {
      case GroundKind::PackedSnow: case GroundKind::LooseSnow: case GroundKind::Powder: case GroundKind::DeepPowder:
      case GroundKind::Water: case GroundKind::Slush: case GroundKind::Sand: case GroundKind::OffTrack: break;
      default: return t;
    }
    constexpr float kHalfLength = 87.5f, kHalfWidth = 17.5f, kLying = 45.0f, kPushed = 2.9f;
    const Vec3 up = Three(r.GroundNormal), velocity = Three(r.getVelocity()), on = Three(r.Orientation.P) - up * r.SnowOffset;
    const Vec3 flat = velocity - up * Dot(velocity, up);
    const float speed = Length(velocity);
    const Vec3 way = Normalised(Length(flat) > 1.0f ? flat : Three(r.SlipDir)), aside = Normalised(Cross(way, up));
    float left = 0.0f, right = 0.0f, leftAlong = 0.0f, rightAlong = 0.0f;
    if (lies) {
      left = -kLying, right = kLying;
    } else {
      for (const Vec2 corner : {Vec2{1, 1}, Vec2{1, -1}, Vec2{-1, 1}, Vec2{-1, -1}}) {
        const Vec3 from = board.offset * 100.0f + board.x * (kHalfLength * corner.x) + board.y * (kHalfWidth * corner.y) - on;
        const float across = Dot(from, aside);
        if (corner.x == 1.0f && corner.y == 1.0f) left = right = across, leftAlong = rightAlong = Dot(from, way);
        if (across < left) left = across, leftAlong = Dot(from, way);
        if (across > right) right = across, rightAlong = Dot(from, way);
      }
    }
    // The further the board is turned, up to half way across, the further back its edges cut.
    const float angle = std::atan2(std::abs(rightAlong), std::abs(right)) * 1.2732394f;  // 1 at 45 degrees
    const float pull = std::clamp(angle > 1.0f ? 2.0f - angle : angle, 0.0f, 1.0f) * std::min(speed * 0.0036f, 1.0f);
    const Vec3 middle = on + way * (pull * std::min(leftAlong, rightAlong));
    t.on = true;
    t.left = (middle + aside * left) * kMetres;
    t.right = (middle + aside * right) * kMetres;
    t.up = up;
    t.aside = kPushed * (std::abs(std::min(r.SnowOffset, 0.0f)) + 10.0f) * kMetres;
    return t;
  }

  // What the race display goes by (cRiderMetrix's cHUDFX), and what fe/ovstatehud.cpp keeps from one picture to the next.
  void ShowTricks(RideShow& show) {
    game::cPlayer& r = R();
    game::cRiderMetrix& metrix = *r.RiderMetrix;
    const auto kindOf = [](game::eHUDFXID id) {
      using Kind = Effect::Kind;
      switch (id) {
        case game::kHFX_TrickName: return Kind::TrickName;
        case game::kHFX_PotentialPoints: return Kind::TrickPoints;
        case game::kHFX_PotentialBonusPoints: return Kind::BonusPoints;
        case game::kHFX_PotentialComboPoints: return Kind::ComboPoints;
        case game::kHFX_PotentialPower: return Kind::BoostComing;
        case game::kHFX_CurrentPower: return Kind::Boost;
        case game::kHFX_TotalPoints: return Kind::TotalPoints;
        case game::kHFX_BuildUber: return Kind::BuildUber;
        case game::kHFX_UberState: return Kind::UberState;
        case game::kHFX_AirUber: return Kind::AirUber;
        case game::kHFX_WipeoutRecover: return Kind::Recover;
        case game::kHFX_StyleLabel: return Kind::StyleLabel;
        case game::kHFX_CashOrPointsAdded: return Kind::PointsAdded;
        case game::kHFX_EarnAirTimePoints: return Kind::BigAir;
        case game::kHFX_EarnLongRailPoints: return Kind::LongRail;
        case game::kHFX_EarnLongGrabPoints: return Kind::LongGrab;
        case game::kHFX_EarnWipeoutRecover: return Kind::Recovered;
        case game::kHFX_EarnPoints: return Kind::EarnPoints;
        case game::kHFX_EarnRepeatPoints: return Kind::EarnRepeatPoints;
        case game::kHFX_LosePoints: return Kind::LosePoints;
        case game::kHFX_EarnComboPoints: return Kind::EarnCombo;
        case game::kHFX_LoseComboBonusPoints: return Kind::LoseCombo;
        case game::kHFX_LoseBonusPoints: return Kind::LoseBonus;
        case game::kHFX_EarnMonsterTrick: return Kind::MonsterTrick;
        case game::kHFX_WrongWay: return Kind::OffLimits;
        default: return Kind::None;
      }
    };
    const Effect *points = nullptr, *uber = nullptr, *doing = nullptr;
    show.effects.reserve(static_cast<size_t>(metrix.getNumHUDfx()));
    for (int i = 0; i < metrix.getNumHUDfx(); ++i) {
      const game::cHUDFX& fx = *metrix.getHUDfx(i);
      if (fx.isFree()) continue;
      const Effect::Kind kind = kindOf(fx.getID());
      if (kind == Effect::Kind::None) continue;
      const Effect& e = show.effects.emplace_back(Effect{kind, fx.MaxDecay, fx.MaxDecay < 0.0f ? fx.getAnimPercent() : fx.CurDecay, fx.getDisplayInt(), fx.getData(), fx.getAdditionalData(), fx.getDisplayStr()});
      if (kind == Effect::Kind::TrickPoints) points = &e;
      if (kind == Effect::Kind::UberState) uber = &e;
      if (kind == Effect::Kind::AirUber) doing = &e;
    }
    // The stars pop when there are more of them.
    if (points) {
      if (levelUp_ >= 0.0f) GoOnce(levelUp_, 1.0f / 48.0f);
      if (level_ >= 0 && level_ != points->data) levelUp_ = 0.0f;
      level_ = points->data;
    } else {
      levelUp_ = -1.0f, level_ = -1;
    }
    if (!doing) uberSpin_ = -1.0f;
    else if (uberSpin_ < 0.0f) uberSpin_ = 0.5f;
    else GoRound(uberSpin_, 0.0879163444f, 1.0f);
    if (!uber || uber->Part() >= 1.0f) uberGlow_ = -1.0f;
    else if (uberGlow_ < 0.0f) uberGlow_ = 1.0f;
    else GoRound(uberGlow_, 0.0333333351f / (std::clamp(1.0f - uber->Part(), 0.0f, 1.0f) * 0.9104143977f + 0.02997256f), 2.0f);
    show.uberGlow = uberGlow_, show.uberSpin = uberSpin_, show.levelUp = levelUp_;

    show.boost = r.BoostPowerBar;
    show.boostComing = std::min(r.BoostPowerBar + metrix.getCurTrickPower(), 1.0f);
    show.uberLeft = r.UberStateSec;
    show.backwards = r.IsRidingFakie != r.IsGoofyStance;
    downFor_ = Down() ? downFor_ + 1 : 0;
    show.down = std::min(static_cast<float>(downFor_) / 25.0f, 1.0f);
  }

  // What there is to hear (cRider's Audio members and cSSXAudio).
  void ShowNoise(RideNoise& n) {
    const game::cPlayer& r = R();
    const game::tHeard& heard = stage_.App().Heard;
    n.speed = r.AudioSpeed, n.pressure = r.AudioPressure, n.edging = r.AudioEdging, n.braking = r.AudioBraking;
    n.pace = Length(Three(r.getVelocity()));
    using On = RideNoise::On;
    n.on = Down() ? On::Crash : state_.onRail ? On::Rail : state_.inAir ? On::Air : r.getMotionState() == game::MS_Ground ? On::Ground : On::None;
    n.kind = static_cast<GroundKind>(std::clamp(static_cast<int>(r.SurfaceType), 0, static_cast<int>(GroundKind::Count) - 1));
    n.fall = !DownOnTheGround() ? RideNoise::Fall::None : heard.Slides ? RideNoise::Fall::Slides : heard.Tumbles ? RideNoise::Fall::Tumbles : RideNoise::Fall::None;
    n.boosts = r.BoostWarp > 0.0f;
    n.ubers = r.RiderMetrix->getTotals().NumUberTricks + r.RiderMetrix->getTotals().NumSuperUberTricks;
    if (r.getMotionState() == game::MS_Air) {
      n.flight = r.AirPredictor->isSimDone() ? r.AirPredictor->TotalAirTime : 0.0f;
      n.flown = r.AirPredictor->getCurrentAirTime();
      n.rises = std::max(r.getVelocity().z, 0.0f) / 980.0f;
    }
    if (heard.Land) landed_ = heard.LandSpeed;
    n.landed = landed_;
    const float boost = r.BoostPowerBar;
    n.happened = (heard.Lift ? RideNoise::Lifts : 0) | (heard.Land ? RideNoise::Lands : 0) | (heard.Wall ? RideNoise::Hits : 0) | (heard.Crash ? RideNoise::Crashes : 0) |
                 (heard.CrashHit ? RideNoise::HitsGround : 0) | (heard.Bump || heard.Object ? RideNoise::Bumps : 0) | (heard.GetsUp ? RideNoise::GetsUp : 0) |
                 (heard.Tweak ? RideNoise::Tweaks : 0) | (heard.TurboDeny ? RideNoise::NoBoost : 0) | (heard.Reset ? RideNoise::PutBack : 0) |
                 (boost > boost_ ? RideNoise::Earns : 0);
    boost_ = boost;
  }

  const online::Ground& ground_;
  bool figure_;
  Stage stage_;
  online::RiderState state_;
  float sun_ = -1.0f;
  float uberGlow_ = -1.0f, uberSpin_ = -1.0f, levelUp_ = -1.0f;
  int level_ = -1, downFor_ = 0;
  float landed_ = 0.0f, boost_ = 0.0f;
};

class Ssx3Style final : public online::Style {
public:
  Ssx3Style(std::string filesDir, OnlineOptions options) : filesDir_(std::move(filesDir)), options_(std::move(options)) {}
  const char* GameId() const override { return "ssx3"; }
  double StepSeconds() const override { return 1.0 / 60.0; }
  double StartSeconds() const override { return 4.5; }  // a look around, then three that are counted

  std::unique_ptr<online::RideSounds> LoadSounds(std::string_view courseId, std::string_view characterId, std::string* error) const override {
    return MakeSounds(filesDir_, courseId, characterId, error);
  }

  std::unique_ptr<online::Hud> LoadHud(std::string* error) const override {
    std::array<std::vector<u8>, 4> files;
    constexpr std::array<const char*, 4> kPaths{"DATA/UI/OV.LUI", "DATA/UI/OV_1.SSH", "DATA/FONTS/HUDFONT.SFN", "DATA/FONTS/FEFONT.SFN"};
    for (size_t i = 0; i < files.size(); ++i) {
      if (platform::ReadFile(platform::JoinPath(filesDir_, kPaths[i]), files[i])) continue;
      if (error) *error = std::format("{} is missing", kPaths[i]);
      return nullptr;
    }
    const bool exact = std::any_of(options_.begin(), options_.end(), [](const auto& o) { return o.first == "time_milliseconds" && (o.second == "true" || o.second == "1"); });
    std::vector<u8> effects;
    (void)platform::ReadFile(platform::JoinPath(filesDir_, "DATA/TEXTURES/PARTICLE.SSH"), effects);
    return MakeHud({files[0], files[1], files[2], files[3], effects}, exact, error);
  }

  bool Do(std::string_view what, online::RideInput& in) const override {
    using enum online::PadButton;
    if (what == "grab2") in.leftTrigger = 1.0f;
    else if (what == "grab4") in.rightTrigger = 1.0f;
    else {
      constexpr std::pair<std::string_view, online::PadButton> kWords[] = {
          {"jump", South}, {"boost", West}, {"reset", Back}, {"spin-left", Left}, {"spin-right", Right},
          {"flip-forward", Up}, {"flip-back", Down}, {"grab1", LeftShoulder}, {"grab3", RightShoulder}};
      const auto* word = std::find_if(std::begin(kWords), std::end(kWords), [&](const auto& w) { return w.first == what; });
      if (word == std::end(kWords)) return false;
      in.Press(word->second);
    }
    return true;
  }
  std::unique_ptr<online::Rider> NewRider(const online::Ground& ground, const online::CourseRoute& route, std::shared_ptr<const online::Moves> moves, Vec3 start, Vec3 direction) const override {
    // Moves of this game are RiderMoves: its content makes no others.
    const bool ours = moves && std::string_view(moves->GameId()) == GameId();
    std::vector<u8> controls;
    if (!filesDir_.empty()) (void)platform::ReadFile(platform::JoinPath(filesDir_, "DATA/CONFIG/INPUT.MAP"), controls);
    return std::make_unique<Ssx3Rider>(ground, route, ours ? std::static_pointer_cast<const RiderMoves>(std::move(moves)) : nullptr, std::string(controls.begin(), controls.end()), start, direction);
  }

private:
  std::string filesDir_;
  OnlineOptions options_;
};

}  // namespace

std::unique_ptr<online::Style> MakeOnlineStyle(std::string filesDir, OnlineOptions options) {
  return std::make_unique<Ssx3Style>(std::move(filesDir), std::move(options));
}

}  // namespace ssx::online::ssx3
