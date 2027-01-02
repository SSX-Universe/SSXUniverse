// SSX 3 as a way to play SSX Online. Riders are moved, animated, scored and filmed by the game's own code (stage.h); here
// is what the online engine wants to know of them.
#include "ssx/online/ssx3/style.h"

#include "../knockdown_times.h"
#include "../ea/fonts.h"
#include "display_wire.h"
#include "guests.h"
#include "heard.h"
#include "hud.h"
#include "loading.h"
#include "program.h"
#include "riders.h"
#include "rider_shade.h"
#include "show.h"
#include "sounds.h"
#include "stage.h"
#include "things.h"

#include "ai/airpredictor.h"
#include "ai/rideranim.h"
#include "ai/riderhandler.h"
#include "ai/ridermetrix.h"
#include "camera/camera.h"
#include "visualfx/avalanche.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/vector_font.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/online/content.h"
#include "ssx/net/wire.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <array>
#include <charconv>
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

online::Placement ToPlacement(const game::tPose& pose, float size) {
  game::t4Matrix m;
  pose.matrix(m);
  return {Three(m.getXAxis()) * size, Three(m.getYAxis()) * size, Three(m.getZAxis()) * size, Three(pose.P) * kMetres};
}

// What there is to see and hear of one of those on a stage.
class Shown {
public:
  Shown(const online::Ground& ground, const Stage& stage, size_t index, bool figure) : ground_(ground), stage_(stage), index_(index), figure_(figure) { Show(); }
  const online::RiderState& State() const { return state_; }

private:
  bool Down() const { return R().getMotionState() == game::MS_Wipeout; }
  bool DownOnTheGround() const { return Down() && R().getWipeoutMotionState() == game::cWipeoutMotionState::kWMS_Ground; }
  bool InAir() const { return R().getMotionState() == game::MS_Air || (Down() && !DownOnTheGround()); }
  game::cPlayer& R() const { return stage_.Rider(index_); }
  // Along the board, across it and off it.
  online::Placement Board() const { return ToPlacement(R().AnimModel->getSkelPose()[R().BoardRootSkelIndex], 1.0f); }

public:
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
    ShowFlight();
    LightUp();
    const float through = r.FadePercent;  // of being put back
    state_.fade = r.getControlState() == game::CS_Reset ? std::clamp(1.0f - std::abs(through * 2.0f - 1.0f), 0.0f, 1.0f) : 0.0f;

    auto show = std::make_shared<RideShow>();
    ShowTricks(*show);
    show->gameMode = stage_.GameMode(), show->gameEvent = stage_.ShownEvent(), show->peakEvent = stage_.PeakEvent();
    ShowNoise(show->noise);
    const auto& totals = r.RiderMetrix->getTotals();
    state_.points = static_cast<u32>(std::max(totals.TotalPoints, 0));
    // cRiderMetrix::evFinishRace, which has its turn a step after the race is over.
    const game::cRiderMetrix& tricks = *r.RiderMetrix;
    state_.pointsToCome = !r.isPastFinishLine() && !stage_.Knockdown() && tricks.NumCombos >= 2 ? static_cast<u32>(std::max(tricks.ComboPoints, 0)) : 0;
    if (stage_.Knockdown()) {
      const auto count = [](int n) { return static_cast<u16>(std::clamp(n, 0, 0xFFFF)); };
      state_.points = online::Knocks{count(totals.NumFrags), count(totals.NumDeaths)}.Points();
    }

    const game::cPunchFX& punch = *r.RiderHandler;
    state_.doing = Doing{r.getMotionState(), r.getControlState(), r.isBlocking(), r.isPunching(), r.isPastFinishLine(), r.Lean.Value, r.BoostWarp, r.SpeedBoostSec > 0.0f, r.TrickBoostSec > 0.0f,
                         r.UberState, punch.mActive ? r.PunchStrength : 0.0f, punch.mRightHand}.Pack();

    heard_.Step(show->noise);
    state_.heard = heard_.Pack();
    state_.display = PackDisplay(*show);
    state_.details = show;
    game::cCamera* const mine = stage_.CameraOf(index_);
    if (!mine) return;
    game::cCamera& camera = *mine;
    // What the HUD's drops on the camera are told (visualfx/splashfx.h).
    game::cSSXApp& app = stage_.App();
    show->lens = {.eye = Three(camera.getPosition()), .indoors = state_.inside >= 0.5f, .wiped = std::exchange(app.LensWiped[R().getViewIndex()], false)};
    for (const game::cSSXApp::tSplash& s : app.Splashes) show->lens->splashes.push_back({Three(s.At), s.Speed});
    const Vec3 way = Normalised(Three(camera.getDirection()));
    // The game's angle is half of what a 4:3 picture shows across; ours is the whole of what any shows up and down.
    state_.camera = {.position = Three(camera.getPosition()) * kMetres,
                     .yaw = std::atan2(way.y, way.x),
                     .pitch = std::atan2(way.z, std::hypot(way.x, way.y)),
                     .fieldOfView = 2.0f * std::atan(std::tan(camera.getFOV()) * 0.75f)};
  }

  // Of one whom another machine moves: what there is to hear of them, and what their display shows, as that one says.
  void ShowElsewhere(const online::RiderState& there) {
    const game::cPlayer& r = R();
    auto show = std::make_shared<RideShow>();
    show->noise = stillHeard_;
    show->noise.calls.clear();
    if (!heardFrom_.Read(there.heard, show->noise)) {
      state_.details = nullptr;
      return;
    }
    stillHeard_ = show->noise;
    show->noise.motion = r.getMotionState(), show->noise.uber = r.UberState;
    show->gameMode = stage_.GameMode(), show->gameEvent = stage_.ShownEvent(), show->peakEvent = stage_.PeakEvent();
    display_.Step(there.display, kStep, *show);
    show->noise.at = there.board.offset * (1.0f / kMetres), show->noise.velocity = there.velocity * (1.0f / kMetres);
    state_.details = std::move(show);
  }

  // It is this machine's from now on, which goes on saying what there is to hear of them.
  void TakeOver() {
    heard_.GoOn(heardFrom_.Next());
    Show();
  }

  // What they throw up, with the pictures as LoadPictures has them, and how they glow (cRider::renderBody and
  // SetRiderLights).
  void ShowSpray() {
    const game::cPlayer& r = R();
    const game::cPlayerLights& lights = *r.RiderHandler;
    const bool ultra = r.UberState >= game::eUS_UltraUber;
    state_.glow = {.whole = lights.mPlayerIsAdditive || ultra, .underfoot = lights.mBoardIsAdditive || ultra};
    if (lights.mNumDirectionalLights > 0) {  // there is only ever the trick boost's
      const auto& c = lights.mDirectionalLightColours[0];
      state_.glow.from = Three(lights.mDirectionalLightDirections[0]), state_.glow.light = {c.R, c.G, c.B};
    }
    const game::tRiderEffects& from = stage_.Effects(index_);
    if (from.Puffs.empty() && from.Edges.empty()) {
      state_.spray = nullptr;
      return;
    }
    auto spray = std::make_shared<online::RiderSpray>();
    const auto colour = [](const float (&c)[4]) { return std::array<float, 4>{c[0], c[1], c[2], c[3]}; };
    spray->puffs.reserve(from.Puffs.size());
    for (const auto& p : from.Puffs) {
      spray->puffs.push_back({p.Texture, Three(p.P) * kMetres, Three(p.Moved) * kMetres, p.Size * kMetres, colour(p.Colour), p.Adds ? online::SpriteBlend::Add : online::SpriteBlend::Alpha});
    }
    spray->edges.reserve(from.Edges.size());
    for (const auto& e : from.Edges) spray->edges.push_back({Three(e.P) * kMetres, Three(e.Moved) * kMetres, {e.U, e.V}, colour(e.Colour)});
    constexpr float kNearer = 0.15f;  // m: as much as the snow that is drawn can be over a trail (RenderMultipleBoardTrails' kSnowOver)
    for (const auto& b : from.Ribbons) {
      spray->ribbons.push_back({b.Texture, static_cast<u32>(b.First), static_cast<u32>(b.Count), b.Adds ? online::SpriteBlend::Add : online::SpriteBlend::Alpha, b.Wraps, b.OnGround, b.OnGround ? kNearer : 0.0f});
    }
    state_.spray = std::move(spray);
  }

private:
  void ShowFlight() {
    const bool before = state_.inAir, slid = state_.onRail;
    online::RiderFlight& f = state_.flight;
    state_.inAir = InAir();
    state_.onRail = R().getMotionState() == game::MS_Railslide;
    state_.fallen = Down();
    f.since += kStep;
    if (state_.inAir != before || state_.onRail != slid) f.since = 0.0f, f.turnedAt = state_.board.offset;
    const game::cAirPredictor& flight = *R().AirPredictor;
    const bool foreseen = state_.inAir && R().getMotionState() == game::MS_Air && flight.isSimDone() && flight.getAirTimeLeft() > 0.0f;
    f.landsIn = foreseen ? flight.getAirTimeLeft() : 0.0f;
    f.landsAt = foreseen ? Three(flight.GuessLandPosition) * kMetres : Vec3{};
  }

  void LightUp() {
    const game::cPlayer& r = R();
    const game::cAirPredictor& flight = *r.AirPredictor;
    shade_.Step(ground_, {.at = Three(r.Orientation.P) * kMetres, .onRail = state_.onRail, .inAir = state_.inAir, .inTunnel = r.InTunnel, .foreseen = flight.isSimDone(),
                          .landsIn = flight.getAirTimeLeft(), .whole = flight.TotalAirTime, .landsAt = Three(flight.GuessLandPosition) * kMetres});
    state_.sun = shade_.sun, state_.inside = shade_.inside;
  }

  // What the race display goes by (cRiderMetrix's cHUDFX).
  void ShowTricks(RideShow& show) {
    const game::cPlayer& r = R();
    game::cRiderMetrix& metrix = *r.RiderMetrix;
    for (int i = 0; i < metrix.getNumHUDfx(); ++i) {
      const game::cHUDFX& fx = *metrix.getHUDfx(i);
      if (!fx.isFree()) show.effects.push_back({i, fx.getID(), fx.MaxDecay, fx.CurDecay, fx.getDisplayInt(), fx.getData(), fx.getAdditionalData(), fx.getDisplayStr()});
    }
    show.boost = r.BoostPowerBar;
    show.backwards = r.IsRidingFakie != r.IsGoofyStance;
    downFor_ = Down() ? downFor_ + 1 : 0;
    show.down = std::min(static_cast<float>(downFor_) / 25.0f, 1.0f);
  }

  // What there is to hear (cRider's Audio members and what the ride told cSSXAudio).
  void ShowNoise(RideNoise& n) {
    const game::cPlayer& r = R();
    n.motion = r.getMotionState(), n.surface = r.SurfaceType;
    n.at = Three(r.Orientation.P), n.velocity = Three(r.getVelocity());
    n.speed = r.AudioSpeed, n.pressure = r.AudioPressure, n.edging = r.AudioEdging, n.braking = r.AudioBraking;
    const game::cAirPredictor& flight = *r.AirPredictor;
    n.flightKnown = flight.isSimDone();
    n.flight = flight.TotalAirTime, n.flown = flight.CurAirTime, n.top = flight.ApexTime;
    n.landed = r.LastLandSpeed;
    n.uberLeft = r.UberStateSec, n.uber = r.UberState;
    n.level = stage_.App().Build[index_].Stats.cSpeed;
    n.identity = stage_.App().Build[index_].Voice, n.heading = r.PathHeading;
    for (const game::tSoundCall& c : stage_.App().Heard[index_]) n.calls.push_back({c.What, c.A, c.B, c.Motion, c.Surface, c.Uber, c.Id, {c.X, c.Y, c.Z}, c.With, c.With2});
    const game::tAvalanchePositionalData near = game::cAvalanche::getAvalancheDataByPosition(game::t3Vector(r.Orientation.P));
    if (near.m_numNodes > 0) {
      n.avalancheAt = Three(near.m_averagePosition), n.avalancheScale = near.m_averageScale;
      n.avalancheDistance = near.m_distance, n.avalancheParts = near.m_numNodes;
    }
  }

  const online::Ground& ground_;
  const Stage& stage_;
  size_t index_;
  bool figure_;
  online::RiderState state_;
  RiderShade shade_;
  HeardSender heard_;
  HeardReceiver heardFrom_;
  DisplayReceiver display_;
  RideNoise stillHeard_;  // what it last said of how they ride
  int downFor_ = 0;
};

class Ssx3Riders final : public online::Riders {
public:
  Ssx3Riders(const online::Ground& ground, const online::CourseRoute& route, std::string_view courseId, std::span<const StageRider> riders, std::array<std::string, 2> controls, const StageRules& rules)
      : controls_(std::move(controls)), setups_(riders.begin(), riders.end()), stage_(ground, route, courseId, riders, controls_[0], true, rules) {
    stage_.Enter();
    for (size_t v = 0; v < stage_.Views(); ++v) stage_.Camera(v)->update();
    shown_.reserve(stage_.Count());
    for (size_t i = 0; i < stage_.Count(); ++i) shown_.emplace_back(ground, stage_, i, setups_[i].moves != nullptr);
  }

  size_t Count() const override { return shown_.size(); }
  const online::RiderState& State(size_t rider) const override { return shown_[rider].State(); }
  void Step(std::span<const online::RideInput> inputs) override {
    begun_ = true;
    stage_.Step(inputs);
    for (size_t i = 0; i < shown_.size(); ++i) {
      if (setups_[i].by != online::MovedBy::Elsewhere) shown_[i].Show();
      shown_[i].ShowSpray();
    }
  }
  void Place(size_t rider, const online::RiderState* state) override {
    stage_.Place(rider, state);
    if (state && rider < shown_.size() && setups_[rider].by == online::MovedBy::Elsewhere) shown_[rider].ShowElsewhere(*state);
  }
  void Meet(online::CourseLife* life) override { stage_.Meet(life); }
  void Take(const online::LifeGift& gift) override { stage_.Take(gift); }
  void SetOff(size_t rider, Vec3 place, Vec3 direction) override { stage_.SetOff(rider, place, direction); }
  void TakeOver(size_t rider, const online::TakenOver& from) override {
    if (rider >= shown_.size() || setups_[rider].by != online::MovedBy::Elsewhere) return;
    setups_[rider].by = online::MovedBy::Computer;
    stage_.TakeOver(rider, from);
    shown_[rider].TakeOver();
  }
  void Correct(size_t rider, const online::Correction& to) override { stage_.Correct(rider, to); }
  void Watch(size_t rider, size_t player) override { stage_.Watch(rider, player); }
  void NextCamera(size_t player) override { stage_.NextCamera(player); }
  Motors Rumble(size_t player) const override { return stage_.Rumble(player); }
  void SetControlLayout(std::string_view layout) override {
    if (const size_t now = layout == "pro" ? 1 : 0; std::exchange(layout_, now) != now) stage_.SetControls(controls_[now]);
  }
  std::string CameraName(size_t player) const override { return stage_.CameraName(player); }
  const online::ThingsNow& Things() const override { return stage_.Things(); }
  online::CoursePicture* Picture(rhi::Device& device) override { return stage_.Picture(device); }

  void SetRenderDistance(float times) override {
    times = std::clamp(times, 1.0f, 8.0f);
    // Before the race what is that far away comes in at once, rather than in view.
    if (!begun_ && times > stage_.App().RenderDistance && !setups_.empty()) stage_.StreamIn(setups_[0].start, times);
    stage_.App().RenderDistance = times;
  }

  // cRider::updateLOD, by the game's angle: half of what a 4:3 picture shows across.
  size_t Detail(Vec3 place, const online::CameraView& view) const override {
    const float depth = Dot(place - view.position, view.Forward()) * std::tan(view.fieldOfView * 0.5f) / 0.75f;
    return depth < 6.0f ? 0 : depth < 10.0f ? 1 : 2;
  }

  // A punch: how hard (f32) and which way (3 f32).
  std::vector<online::Blow> TakeBlows() override {
    std::vector<online::Blow> all;
    for (const game::cSSXApp::tBlow& b : stage_.App().Blows) {
      online::Blow& blow = all.emplace_back();
      blow.from = static_cast<size_t>(b.From), blow.to = static_cast<size_t>(b.To);
      net::Writer w(blow.what);
      for (const float v : {b.Strength, b.Direction.x, b.Direction.y, b.Direction.z}) w.F32(v);
    }
    stage_.App().Blows.clear();
    return all;
  }
  void Receive(const online::Blow& blow) override {
    net::Reader r(blow.what);
    const float strength = r.F32();
    const float x = r.F32(), y = r.F32(), z = r.F32();
    if (r.Ok()) stage_.Punched(blow.from, blow.to, strength, {x, y, z});
  }

private:
  std::array<std::string, 2> controls_;  // the game's own files for its layouts, Original and Pro
  size_t layout_ = 0;
  std::vector<StageRider> setups_;
  Stage stage_;
  bool begun_ = false;
  std::vector<Shown> shown_;
};

class Ssx3Style final : public online::Style {
public:
  explicit Ssx3Style(std::string filesDir) : filesDir_(std::move(filesDir)) {}
  const char* GameId() const override { return "ssx3"; }
  double StepSeconds() const override { return 1.0 / 60.0; }
  size_t Players() const override { return game::cGameViewMan::kMostViews; }
  double StartSeconds() const override { return 4.5; }  // a look around, then three that are counted

  std::unique_ptr<online::RideSounds> LoadSounds(std::string_view courseId, std::string_view characterId, const online::CourseDetails* details,
                                                 std::string* error) const override {
    return MakeSounds(filesDir_, courseId, characterId, details, error);
  }

  // On the buttons as the game has them at first (what each does is in the game's own configuration, which it reads).
  std::vector<online::Control> Controls() const override {
    using In = platform::PadInput;
    using platform::Key;
    return {
        {"left", "Steer left", In::LeftStickLeft, Key::A, {{"pro", "Steer, or spin left"}}},
        {"right", "Steer right", In::LeftStickRight, Key::D, {{"pro", "Steer, or spin right"}}},
        {"crouch", "Crouch for speed", In::LeftStickUp, Key::W, {{"pro", "Crouch, or flip forward"}}},
        {"brake", "Brake", In::LeftStickDown, Key::S, {{"pro", "Brake, or flip back"}}},
        {"jump", "Jump", In::South, Key::Space},
        {"boost", "Boost, or tweak a grab", In::West, Key::E},
        {"handplant", "Handplant", In::East, Key::Q, {{"pro", "Circle button (results: back)"}}},
        {"camera", "Next camera, when watching", In::North, Key::F, {{"pro", "Handplant (watching: next camera)"}}},
        {"spin_left", "Spin left", In::Left, Key::Left, {{"pro", "Steer or spin left (2nd)"}}},
        {"spin_right", "Spin right", In::Right, Key::Right, {{"pro", "Steer or spin right (2nd)"}}},
        {"flip_forward", "Flip forward", In::Up, Key::Up, {{"pro", "Crouch or flip forward (2nd)"}}},
        {"flip_back", "Flip back", In::Down, Key::Down, {{"pro", "Brake or flip back (2nd)"}}},
        {"grab_1", "Grab 1, or punch left", In::LeftShoulder, Key::I},
        {"grab_2", "Grab 2, or punch left", In::LeftTrigger, Key::K},
        {"grab_3", "Grab 3, or punch right", In::RightShoulder, Key::O},
        {"grab_4", "Grab 4, or punch right", In::RightTrigger, Key::L},
        {"nose", "Nose press", In::RightStickUp, Key::Y},
        {"tail", "Tail press", In::RightStickDown, Key::H},
        {"pivot_left", "Turn a press left", In::RightStickLeft, Key::G},
        {"pivot_right", "Turn a press right", In::RightStickRight, Key::J},
        {"reset", "Back on the track", In::Back, Key::R}};
  }
  std::vector<LookOption> LookOptions() const override {
    return {ea::FontsOption(), {std::string(kDjSpeech), "DJ speech", "The radio DJ opens the event, says which song plays and talks on the way down the mountain.", true}};
  }
  std::unique_ptr<online::LoadingScreen> LoadLoadingScreen(const online::LoadingEvent& event, std::string* error) const override { return MakeLoadingScreen(filesDir_, event, error); }
  std::unique_ptr<online::Hud> LoadHud(std::string* error) const override {
    std::array<std::vector<u8>, 5> files;
    constexpr std::array<const char*, 5> kPaths{"DATA/UI/OV.LUI", "DATA/UI/OV_1.SSH", "DATA/FONTS/HUDFONT.SFN", "DATA/FONTS/FEFONT.SFN", kProgram};
    for (size_t i = 0; i < files.size(); ++i) {
      if (platform::ReadFile(platform::JoinPath(filesDir_, kPaths[i]), files[i])) continue;
      if (error) *error = std::format("{} is missing", kPaths[i]);
      return nullptr;
    }
    std::vector<u8> effects;
    (void)platform::ReadFile(platform::JoinPath(filesDir_, "DATA/TEXTURES/PARTICLE.SSH"), effects);
    std::vector<u8> lens;
    (void)platform::ReadFile(platform::JoinPath(filesDir_, "DATA/TEXTURES/EFFECTS.SSH"), lens);
    std::vector<u8> outlines[2];
    for (size_t i = 0; i < 2; ++i) (void)platform::ReadFile(games::common::VectorFontPath(platform::JoinPath(filesDir_, kPaths[2 + i])), outlines[i]);
    const Words words(filesDir_);
    return MakeHud({files[0], files[1], files[2], files[3], files[4], &words, effects, lens, outlines[0], outlines[1]}, error);
  }

  void AdaptCourse(online::Course& course) const override { AdaptGuestCourse(filesDir_, course); }
  bool AdaptCharacter(online::Character& character, std::string* error) const override { return AdaptGuestCharacter(filesDir_, character, error); }

  std::vector<Image> LoadPictures() const override { return ThrownPictures(filesDir_); }

  bool Do(std::string_view what, online::RideInput& in) const override {
    using enum online::PadButton;
    if (what == "grab2") in.leftTrigger = 1.0f;
    else if (what == "grab4") in.rightTrigger = 1.0f;
    else if (what == "press-nose") in.right.y = 1.0f;
    else if (what == "press-tail") in.right.y = -1.0f;
    else {
      constexpr std::pair<std::string_view, online::PadButton> kWords[] = {
          {"jump", South}, {"boost", West}, {"handplant", East}, {"reset", Back}, {"spin-left", Left}, {"spin-right", Right},
          {"flip-forward", Up}, {"flip-back", Down}, {"grab1", LeftShoulder}, {"grab3", RightShoulder}};
      const auto* word = std::find_if(std::begin(kWords), std::end(kWords), [&](const auto& w) { return w.first == what; });
      if (word == std::end(kWords)) return false;
      in.Press(word->second);
    }
    return true;
  }
  std::unique_ptr<online::Riders> NewRiders(const online::Ground& ground, const online::CourseRoute& route, std::string_view courseId,
                                            std::span<const online::RiderSetup> riders, const online::EventRules& rules) const override {
    std::vector<StageRider> all;
    for (const online::RiderSetup& r : riders) {
      // Moves of this game are RiderMoves: its content makes no others.
      const bool ours = r.moves && std::string_view(r.moves->GameId()) == GameId();
      all.push_back({ours ? std::static_pointer_cast<const RiderMoves>(r.moves) : nullptr, r.start, r.direction, r.by});
    }
    std::array<std::string, 2> controls;
    for (size_t i = 0; i < controls.size() && !filesDir_.empty(); ++i) {
      std::vector<u8> file;
      (void)platform::ReadFile(platform::JoinPath(filesDir_, i == 0 ? "DATA/CONFIG/INPUT.MAP" : "DATA/CONFIG/INPUT2.MAP"), file);
      controls[i].assign(file.begin(), file.end());
    }
    return std::make_unique<Ssx3Riders>(ground, route, courseId, all, std::move(controls), RulesFrom(rules));
  }

  std::optional<double> TimeLimit(std::string_view courseId, const online::EventRules& rules, float metres) const override {
    return rules.kind == online::EventKind::Knockdown ? online::KnockdownSeconds(courseId, metres) : EventSeconds(filesDir_, courseId, rules.kind);
  }

  bool ComputersTakeCheckpoints() const override { return false; }  // cRiderMetrix::evCheckpoint

  float Abilities(const online::EventChoices& choices, std::string_view courseId) const override {
    const auto chosen = choices.find(kAbilities);
    int level = kMostAbility;
    if (chosen != choices.end() && chosen->second == kByPeak) level = AbilityOnPeak(LocationOf(courseId));
    else if (chosen != choices.end()) (void)std::from_chars(chosen->second.data(), chosen->second.data() + chosen->second.size(), level);
    return static_cast<float>(std::clamp(level, 1, kMostAbility) - 1) / static_cast<float>(kMostAbility - 1);
  }

  std::vector<online::EventOption> Options() const override {
    online::EventOption abilities{.key = kAbilities, .name = "Players' abilities", .choices = {{kByPeak, "Better on higher peaks", "Low on Peak 1 (level 1), middling on Peak 2 (4), good on Peak 3 (7), as SSX 3 has its own riders."}}, .standard = std::to_string(kMostAbility)};
    for (int i = 1; i <= kMostAbility; ++i) {
      const char* word = i == 1 ? " (beginner)" : i == kMostAbility ? " (the best)" : "";
      abilities.choices.push_back({std::to_string(i), std::format("Level {} of {}{}", i, kMostAbility, word),
                                   std::format("Every player has {} of {} in speed, tricks and all other abilities, on any peak.", i, kMostAbility)});
    }
    return {std::move(abilities),
            {.key = kDifficulty, .name = "AI opponents ride", .choices = {{"0", "Easy", "As SSX 3 has it on easy."}, {"1", "Medium", "As SSX 3 has it on medium."}, {"2", "Hard", "As SSX 3 has it on hard."}}, .standard = "1", .forOpponents = true},
            // SSX 3's cheats, as its port has them on its Cheats page, and what else its own code can do.
            {.key = kBoost, .name = "Boost", .choices = {{"usual", "Usual", "Earned with tricks and used up by boosting."}, {"endless", "Never runs out", "Everybody's boost is always full."},
                                                         {"leaky", "Drains quickly", "What isn't used is soon gone."}, {"none", "None", "Nobody can boost, whatever they do."}}, .standard = "usual", .modifier = true},
            {.key = kSpeed, .name = "Top speed", .choices = {{"usual", "Usual", "Up to what the rider's abilities allow."}, {"free", "No limit", "As fast as the slopes and boosts take you."}}, .standard = "usual", .modifier = true},
            {.key = kPush, .name = "Acceleration", .choices = {{"usual", "Usual", "As SSX 3 has it."}, {"fast", "Fast", "Everybody gets up to speed in a moment."}}, .standard = "usual", .modifier = true},
            {.key = kJumps, .name = "Jumps", .choices = {{"usual", "Usual", "As SSX 3 has them."}, {"floaty", "Floaty", "Half the gravity in the air: higher, longer, and more time for tricks."}}, .standard = "usual", .modifier = true},
            {.key = kSize, .name = "Rider size", .choices = {{"tiny", "Tiny", "Everybody at half their size."}, {"small", "Small", "Everybody at three quarters of their size."}, {"usual", "Usual", "As they are."},
                                                              {"big", "Big", "Everybody half as big again."}, {"giant", "Giant", "Everybody at two and a half times their size."}}, .standard = "usual", .modifier = true},
            {.key = kFalls, .name = "Getting up", .choices = {{"slow", "Slow", "Falls cost more time."}, {"usual", "Usual", "As SSX 3 has it."}, {"quick", "Quick", "Falls cost less time."}}, .standard = "usual", .modifier = true},
            {.key = kResets, .name = "Auto reset", .choices = {{"usual", "Usual", "Whoever leaves the course is put back on it."}, {"never", "Never", "Players ride on wherever they get to, unless they fall out of the world. The reset button still works."}}, .standard = "usual", .modifier = true},
            {.key = kSpectral, .name = "Spectral mode", .choices = {{"off", "Off", "SSX 3's hidden Ultra Uber."}, {"on", "On", "SSX 3's hidden Ultra Uber: ghostly players with endless, much faster boost."}}, .standard = "off", .modifier = true}};
  }

private:
  static constexpr const char *kAbilities = "abilities", *kDifficulty = "difficulty", *kByPeak = "peak";
  static constexpr const char *kBoost = "boost", *kSpeed = "speed", *kPush = "push", *kJumps = "jumps", *kSize = "size", *kFalls = "falls", *kResets = "resets", *kSpectral = "spectral";
  static constexpr int kMostAbility = 11;
  static StageRules RulesFrom(const online::EventRules& rules) {
    const online::EventChoices& choices = rules.choices;
    const auto number = [&](const char* key, int low, int high, int standard) {
      const auto found = choices.find(key);
      int n = standard;
      if (found != choices.end()) (void)std::from_chars(found->second.data(), found->second.data() + found->second.size(), n);
      return n >= low && n <= high ? n : standard;
    };
    const auto is = [&](const char* key, std::string_view choice) {
      const auto found = choices.find(key);
      return found != choices.end() && found->second == choice;
    };
    game::tModifiers m;
    m.BoostMode = is(kBoost, "endless") ? game::kBOOST_Unlimited : is(kBoost, "leaky") ? game::kBOOST_ExtraLeaky : is(kBoost, "none") ? game::kBOOST_Off : game::kBOOST_Normal;
    m.RecoveryMode = is(kFalls, "slow") ? game::kWRM_Slower : is(kFalls, "quick") ? game::kWRM_Faster : game::kWRM_Normal;
    m.Spectral = is(kSpectral, "on");
    m.NoSpeedLimit = is(kSpeed, "free");
    m.FastAcceleration = is(kPush, "fast");
    m.NoReset = is(kResets, "never");
    m.RiderSize = is(kSize, "tiny") ? 0.5f : is(kSize, "small") ? 0.75f : is(kSize, "big") ? 1.5f : is(kSize, "giant") ? 2.5f : 1.0f;
    m.AirGravity = is(kJumps, "floaty") ? 0.5f : 1.0f;
    return {.kind = rules.kind, .abilities = number(kAbilities, 1, kMostAbility, 0), .difficulty = number(kDifficulty, 0, 2, 1), .modifiers = m, .mirrored = rules.mirrored, .seed = rules.seed, .collides = online::RidersCollide(rules), .sharesCollectables = online::SharesCollectables(rules)};
  }

  std::string filesDir_;
};

}  // namespace

// The game's limits (cBENewRaceInterface::getTimeLimit, from cBELibrary::simDB in the player's program): for a slopestyle
// event on one of its slopestyle, big air, superpipe or backcountry courses, as in a single event (heat 3, else 1).
// The game has none for its race courses, so SSX Online gives them its own (kRaceCourseLimits). Races last until the
// riders are down.
std::optional<double> EventSeconds(const std::string& filesDir, std::string_view courseId, online::EventKind kind) {
  // Seconds for a slopestyle event on each race course: SSX Online's choice, which the owner agreed to. The slowest of the
  // computer riders of all three games gets down in a race with some 20 seconds to spare.
  static constexpr std::pair<std::string_view, double> kRaceCourseLimits[] = {{"ARA1", 270.0}, {"BRA2", 255.0}, {"CRA3", 285.0}, {"DRA4", 300.0}, {"ERA5", 300.0}};
  constexpr u32 kSimAt = 0x00440B38;  // NTSC-U (the decomp's symbol_addrs.txt); 30 rows of 8 shorts
  constexpr size_t kRows = 30, kRow = 16;
  const std::string_view code = courseId.substr(std::min(courseId.rfind('/') + 1, courseId.size()));
  const auto& courses = games::ssx3::EventCourses();
  const auto course = std::find_if(courses.begin(), courses.end(), [&](const games::ssx3::EventCourse& c) { return code == c.code; });
  // Down a whole peak, a showoff lasts as the game's (cBENewRaceInterface::getPeakTimeLimit, from cBELibrary::peakDB, its
  // first round); a peak race has no limit.
  if (kind == online::EventKind::Slopestyle && online::ContentGame(courseId) == "ssx3" && code.size() == 5 && code.starts_with("PEAK") && code[4] >= '1' && code[4] <= '3') {
    constexpr u32 kPeakAt = 0x00440D18;  // NTSC-U (symbol_addrs.txt); 18 rows of 0x14 bytes, three for each peak event
    constexpr size_t kPeakRows = 18, kPeakRow = 0x14;
    constexpr i32 kFirstShowoff = 9;  // kGAMEEVENT_POINTS_PEAK1
    std::vector<u8> bytes;
    if (!platform::ReadFile(platform::JoinPath(filesDir, kProgram), bytes)) return std::nullopt;
    const Bytes d(bytes);
    const size_t at = InProgram(d, kPeakAt, kPeakRows * kPeakRow);
    const i32 event = kFirstShowoff + (code[4] - '1');
    for (size_t row = 0; at != 0 && row < kPeakRows; ++row) {
      const size_t r = at + row * kPeakRow;
      const i32 seconds = d.U16(r + 6);
      if (static_cast<i16>(d.U16(r)) == event && static_cast<i16>(d.U16(r + 2)) == 1 && seconds > 0 && seconds <= 7200) return seconds;
    }
    return std::nullopt;
  }
  std::vector<u8> program;
  if (kind != online::EventKind::Slopestyle || online::ContentGame(courseId) != "ssx3" || course == courses.end() || code.empty() ||
      !platform::ReadFile(platform::JoinPath(filesDir, kProgram), program)) {
    return std::nullopt;
  }
  for (const auto& [race, seconds] : kRaceCourseLimits) {
    if (code == race) return seconds;
  }
  const Bytes d(program);
  const size_t at = InProgram(d, kSimAt, kRows * kRow);
  const i32 location = static_cast<i32>(course - courses.begin());
  for (const i32 heat : {3, 1}) {
    for (size_t row = 0; at != 0 && row < kRows; ++row) {
      const size_t r = at + row * kRow;
      const i32 seconds = static_cast<i16>(d.U16(r + 14));
      if (static_cast<i16>(d.U16(r)) == location && static_cast<i16>(d.U16(r + 2)) == heat && seconds > 0 && seconds <= 3600) return seconds;
    }
  }
  return std::nullopt;
}

std::unique_ptr<online::Style> MakeOnlineStyle(std::string filesDir) {
  return std::make_unique<Ssx3Style>(std::move(filesDir));
}

}  // namespace ssx::online::ssx3
