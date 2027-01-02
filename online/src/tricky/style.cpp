#include "ssx/online/tricky/style.h"

#include "../knockdown_times.h"
#include "../ea/fonts.h"
#include "effect_pictures.h"
#include "guest_riders.h"
#include "hud/hud.h"
#include "hud/loadscreen.h"
#include "racesound/race_sounds.h"
#include "own_course.h"
#include "ride/party_wire.h"
#include "ride/camera_files.h"
#include "ride/race_stage.h"
#include "rider_archive.h"
#include "riders.h"
#include "standing.h"
#include "ssx/games/common/ps2_skin.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/sounds.h"

#include <algorithm>
#include <numeric>
#include <charconv>
#include <cmath>
#include <cstring>
#include <array>
#include <format>
#include <map>
#include <sstream>
#include <utility>

namespace ssx::online::tricky {
namespace {

using Banks = std::map<int, std::vector<u8>>;

class TrickyRiders final : public online::Riders {
public:
  TrickyRiders(const Ground& ground, const CourseRoute& route, std::vector<StageRider> riders, std::vector<bool> shown, std::shared_ptr<const Banks> banks, StageCameras cameras, std::array<std::string, 2> buttons, const StageRules& rules)
      : buttons_(std::move(buttons)), shown_(std::move(shown)), banks_(std::move(banks)), states_(riders.size()) {
    std::vector<StageBank> data;
    for (const auto& [number, bytes] : *banks_) data.push_back({number, bytes});
    stage_ = std::make_unique<RaceStage>(ground, route, OwnCourseOf(ground), riders, data, std::move(cameras), buttons_[0], rules);
    states_.resize(stage_->Count());
    senders_.resize(states_.size()), receivers_.resize(states_.size());
    Show();
  }

  size_t Count() const override { return states_.size(); }
  void Step(std::span<const RideInput> inputs) override {
    stage_->Step(inputs);
    Show();
  }
  const RiderState& State(size_t rider) const override { return states_[rider]; }
  void Place(size_t rider, const RiderState* state) override {
    if (rider >= states_.size() || stage_->Here(rider)) return;
    stage_->Place(rider, state, state ? &receivers_[rider].Step(*state, 1.0f / 60.0f) : nullptr);
  }
  std::vector<online::Blow> TakeBlows() override {
    std::vector<online::Blow> all;
    for (const RaceStage::Hit& h : stage_->TakeHits()) all.push_back({h.from, h.to, PackPunch({h.impulse, h.way})});
    return all;
  }
  void Receive(const online::Blow& blow) override {
    if (const std::optional<Punch> punch = ReadPunch(blow.what)) stage_->Punched({blow.from, blow.to, punch->impulse, punch->way});
  }
  void TakeOver(size_t rider, const online::TakenOver& from) override {
    if (rider >= states_.size() || stage_->Here(rider)) return;
    stage_->TakeOver(rider, from);
    senders_[rider].GoOn(receivers_[rider].Next());
    Show();
  }
  void Correct(size_t rider, const online::Correction& to) override { stage_->Correct(rider, to); }
  void Watch(size_t rider, size_t player) override {
    stage_->Watch(rider, player);
    ShowViews();
  }
  void NextCamera(size_t player) override { stage_->NextCamera(player); }
  Motors Rumble(size_t player) const override { return stage_->Rumble(player); }
  void SetControlLayout(std::string_view layout) override {
    if (const size_t now = layout == "pro" ? 1 : 0; std::exchange(layout_, now) != now) stage_->SetButtons(buttons_[now]);
  }
  std::string CameraName(size_t player) const override { return stage_->CameraName(player); }
  // cBoarderRender::updateLOD, by the game's angle: half of what a 4:3 picture shows across.
  size_t Detail(Vec3 place, const CameraView& view) const override {
    const float depth = Dot(place - view.position, view.Forward()) * std::tan(view.fieldOfView * 0.5f) / 0.75f * 100.0f * 0.05f;
    return depth < 26.020023f ? 0 : depth < 45.182713f ? 1 : 2;
  }
  void Meet(CourseLife* life) override { stage_->Meet(life); }
  void Take(const LifeGift& gift) override { stage_->Take(gift); }
  void SetOff(size_t rider, Vec3 place, Vec3 direction) override { stage_->SetOff(rider, place, direction); }

private:
  std::array<std::string, 2> buttons_;  // the game's own files for its layouts, Original and Pro
  size_t layout_ = 0;

  void Show() {
    for (size_t i = 0; i < states_.size(); ++i) {
      stage_->Show(i, states_[i]);
      if (stage_->Here(i)) senders_[i].Step(stage_->Word(i), states_[i]);
      if (!shown_[i]) states_[i].bones.clear(), states_[i].shapes.clear();
    }
    ShowViews();
  }
  void ShowViews() {
    for (size_t i = 0; i < states_.size(); ++i) stage_->View(i, states_[i].camera);
  }

  std::vector<bool> shown_;  // who has bones of this game
  std::shared_ptr<const Banks> banks_;
  std::unique_ptr<RaceStage> stage_;
  std::vector<RiderState> states_;
  std::vector<WordSender> senders_;
  std::vector<WordReceiver> receivers_;  // of those whom other machines move
};

// Without riders, when the game's files can't be read: everybody stays where they are.
class Nobody final : public online::Riders {
public:
  explicit Nobody(std::span<const RiderSetup> riders) : states_(riders.size()) {
    for (size_t i = 0; i < states_.size(); ++i) {
      states_[i].board.offset = riders[i].start;
      states_[i].camera.position = riders[i].start + Vec3{0, 0, 2};
    }
  }
  size_t Count() const override { return states_.size(); }
  void Step(std::span<const RideInput>) override {}
  const RiderState& State(size_t rider) const override { return states_[rider]; }

private:
  std::vector<RiderState> states_;
};

class TrickyStyle final : public online::Style {
public:
  explicit TrickyStyle(std::string filesDir) : filesDir_(std::move(filesDir)) {}
  const char* GameId() const override { return "tricky"; }
  double StepSeconds() const override { return 1.0 / 60.0; }
  double StartSeconds() const override { return 2.5; }  // cCountdownHandler
  size_t Players() const override { return RaceStage::kMostPlayers; }
  bool RunsOwnCourses() const override { return false; }
  // Shadows belong to how the game rides.
  void AdaptCourse(Course& course) const override { course.look.shadow = kRiderShadow, course.look.ridersNearer = kRidersNearer; }
  std::vector<Image> LoadPictures() const override { return ThrownPictures(filesDir_); }
  bool AdaptCharacter(Character& character, std::string* error) const override { return AdaptGuestCharacter(filesDir_, character, error); }

  std::optional<double> TimeLimit(std::string_view courseId, const EventRules& rules, float metres) const override {
    return rules.kind == EventKind::Knockdown ? KnockdownSeconds(courseId, metres) : EventSeconds(courseId, rules.kind);
  }

  float Abilities(const EventChoices& choices, std::string_view) const override { return RulesFrom({.choices = choices}).abilities; }

  std::vector<EventOption> Options() const override {
    std::vector<EventOption> options = {{.key = "abilities", .name = "Rider abilities", .choices = {{"0", "As the game begins"}, {"50", "Halfway"}, {"100", "The most they can be"}}, .standard = "100"},
            {.key = "difficulty", .name = "Difficulty", .choices = {{"0", "Easy"}, {"1", "Medium"}, {"2", "Hard"}}, .standard = "1", .forOpponents = true}};
    ea::AddModifiers(options, "SSX Tricky");
    return options;
  }

  bool TakesWholeStick() const override { return true; }  // cInput::readAxis

  bool Do(std::string_view what, RideInput& in) const override {
    using enum PadButton;
    if (what == "grab2") in.leftTrigger = 1.0f;
    else if (what == "shove-left") in.right.x = -1.0f;
    else if (what == "shove-right") in.right.x = 1.0f;
    else if (what == "grab4") in.rightTrigger = 1.0f;
    else {
      constexpr std::pair<std::string_view, PadButton> kWords[] = {{"jump", South}, {"boost", West}, {"reset", Back}, {"spin-left", Left}, {"spin-right", Right},
                                                                   {"flip-forward", Up}, {"flip-back", Down}, {"grab1", LeftShoulder}, {"grab3", RightShoulder}};
      const auto* word = std::find_if(std::begin(kWords), std::end(kWords), [&](const auto& w) { return w.first == what; });
      if (word == std::end(kWords)) return false;
      in.Press(word->second);
    }
    return true;
  }

  std::unique_ptr<online::Riders> NewRiders(const Ground& ground, const CourseRoute& route, std::string_view courseId, std::span<const RiderSetup> riders, const EventRules& rules) const override {
    std::vector<StageRider> all;
    std::vector<bool> shown;
    for (const RiderSetup& r : riders) {
      std::shared_ptr<const RiderJoints> joints;
      if (r.moves && std::string_view(r.moves->GameId()) == GameId()) joints = std::static_pointer_cast<const RiderJoints>(r.moves);  // its content makes no others
      if (joints && !CanRide(*joints)) joints = nullptr;
      shown.push_back(joints != nullptr);
      if (!joints) joints = Anybody();
      if (!joints) return std::make_unique<Nobody>(riders);
      all.push_back({std::move(joints), r.start, r.direction, r.by});
    }
    if (!ReadBanks(all)) return std::make_unique<Nobody>(riders);
    std::vector<u8> books;
    std::array<std::string, 2> buttons;
    if (!platform::ReadFile(platform::JoinPath(filesDir_, "DATA/TUTORIAL/TRICKDEF.DAT"), books) || !ReadTrickBooks(books)) log::Warn("SSX Tricky: the trick books can't be read");
    for (size_t i = 0; i < buttons.size(); ++i) {
      std::vector<u8> file;
      if (!platform::ReadFile(platform::JoinPath(filesDir_, std::format("DATA/CONFIG/BTNMAP{}.DAT", i)), file)) log::Warn("SSX Tricky: the game's buttons can't be read");
      buttons[i].assign(file.begin(), file.end());
    }
    StageRules stage = RulesFrom(rules);
    if (const CourseDetails* details = ground.Details()) stage.seconds = details->TimeLimit(courseId, rules.kind);
    return std::make_unique<TrickyRiders>(ground, route, std::move(all), std::move(shown), banks_, CamerasFor(ground), std::move(buttons), stage);
  }

  // cGame draws a plain rectangle over everything, the race display too: 1.0 is the console's 128, half as bright as white.
  Fade FadesTo() const override { return {{128.0f / 255.0f, 128.0f / 255.0f, 128.0f / 255.0f}, true}; }
  // On the buttons as the game has them at first (what each does is in the game's own configuration, which it reads).
  std::vector<Control> Controls() const override {
    using In = platform::PadInput;
    using platform::Key;
    return {
        {"left", "Steer left", In::LeftStickLeft, Key::A, {{"pro", "Steer, or spin left"}}},
        {"right", "Steer right", In::LeftStickRight, Key::D, {{"pro", "Steer, or spin right"}}},
        {"crouch", "Crouch for speed", In::LeftStickUp, Key::W, {{"pro", "Crouch, or flip forward"}}},
        {"brake", "Brake", In::LeftStickDown, Key::S, {{"pro", "Brake, or flip back"}}},
        {"jump", "Jump", In::South, Key::Space},
        {"boost", "Boost, or tweak a grab", In::West, Key::E},
        {"circle", "Circle button (results: back)", In::East, Key::Q},
        {"camera", "Next camera, when watching", In::North, Key::F, {{"pro", "Rider's view (watching: next camera)"}}},
        {"spin_left", "Spin left", In::Left, Key::Left, {{"pro", "Steer or spin left (2nd)"}}},
        {"spin_right", "Spin right", In::Right, Key::Right, {{"pro", "Steer or spin right (2nd)"}}},
        {"flip_forward", "Flip forward", In::Up, Key::Up, {{"pro", "Crouch or flip forward (2nd)"}}},
        {"flip_back", "Flip back", In::Down, Key::Down, {{"pro", "Brake or flip back (2nd)"}}},
        {"grab_1", "Grab 1", In::LeftShoulder, Key::I},
        {"grab_2", "Grab 2", In::LeftTrigger, Key::K},
        {"grab_3", "Grab 3", In::RightShoulder, Key::O},
        {"grab_4", "Grab 4", In::RightTrigger, Key::L},
        {"shove_forward", "Shove forward", In::RightStickUp, Key::Y},
        {"shove_back", "Shove back", In::RightStickDown, Key::H},
        {"shove_left", "Shove left", In::RightStickLeft, Key::G},
        {"shove_right", "Shove right", In::RightStickRight, Key::J},
        {"reset", "Back on the track", In::Back, Key::R}};
  }
  std::vector<LookOption> LookOptions() const override { return {ea::FontsOption()}; }
  std::unique_ptr<Hud> LoadHud(std::string* error) const override { return MakeHud(filesDir_, error); }
  std::unique_ptr<LoadingScreen> LoadLoadingScreen(const LoadingEvent& event, std::string* error) const override { return MakeLoadingScreen(filesDir_, event, error); }
  std::unique_ptr<RideSounds> LoadSounds(std::string_view courseId, std::string_view, const CourseDetails*, std::string* error) const override {
    // The game's sound lists go by the names of its course files. SSX (2000) has most of this game's places too, under nearly the same
    // codes; any other course sounds like one that races are held on, always the same.
    const std::vector<games::tricky::EventCourse>& all = games::tricky::EventCourses();
    const std::string_view code = courseId.substr(courseId.rfind('/') + 1);
    std::vector<size_t> raced;
    for (size_t i = 0; i < all.size(); ++i) {
      if (std::string_view(all[i].code) != "untrack" && std::string_view(all[i].code) != "pipe") raced.push_back(i);
    }
    size_t pick = raced[std::accumulate(courseId.begin(), courseId.end(), size_t{0}, [](size_t sum, char c) { return sum + static_cast<unsigned char>(c); }) % raced.size()];
    int venue = -1;
    for (size_t i = 0; i < all.size(); ++i) {
      if (ContentGame(courseId) == GameId() ? code == all[i].code : ContentGame(courseId) == "ssx" && code.starts_with(all[i].code)) pick = i, venue = all[i].id;
    }
    std::string track = all[pick].code;
    std::transform(track.begin(), track.end(), track.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
    return LoadRaceSounds(filesDir_, std::move(track), venue, error);
  }

  // The race alone, without what is around it. Null if somebody can't ride.
  std::unique_ptr<RaceStage> StageFor(const Ground& ground, const CourseRoute& route, std::span<const RiderSetup> riders, const EventRules& rules, bool plain) const {
    StageRules stage = RulesFrom(rules);
    stage.plain = plain;
    stage.levelBoards = false;  // it is held against the game
    std::vector<StageRider> all;
    for (const RiderSetup& r : riders) all.push_back({std::static_pointer_cast<const RiderJoints>(r.moves), r.start, r.direction, r.by});
    if (!ReadBanks(all)) return nullptr;
    std::vector<StageBank> data;
    for (const auto& [number, bytes] : *banks_) data.push_back({number, bytes});
    return std::make_unique<RaceStage>(ground, route, OwnCourseOf(ground), all, data, CamerasFor(ground), std::string(), std::move(stage));
  }

private:
  static StageRules RulesFrom(const EventRules& rules) {
    const auto number = [&](const char* key, int low, int high, int standard) {
      const auto found = rules.choices.find(key);
      int n = standard;
      if (found != rules.choices.end()) (void)std::from_chars(found->second.data(), found->second.data() + found->second.size(), n);
      return n >= low && n <= high ? n : standard;
    };
    return {.kind = rules.kind, .abilities = static_cast<float>(number("abilities", 0, 100, 0)) / 100.0f, .difficulty = number("difficulty", 0, 2, 1), .seed = rules.seed, .mirrored = rules.mirrored, .collides = RidersCollide(rules), .modifiers = ea::ChosenModifiers(rules.choices)};
  }

  // The game's views: of the course if it is one of its own, and those for every course.
  StageCameras CamerasFor(const Ground& ground) const {
    const auto read = [&](const std::string& name) {
      std::vector<u8> file;
      std::string why = "it is missing";
      if (name.empty() || (platform::ReadFile(platform::JoinPath(filesDir_, "DATA/CAMERA/" + name + ".CML"), file) && ReadyCameraFile(file, &why))) return file;
      log::Warn("SSX Tricky: the cameras {}: {}", name, why);
      return std::vector<u8>{};
    };
    const std::optional<OwnCourse> own = OwnCourseOf(ground);
    // kCameraShakeOffsets, where the American version has it (the decomp's symbol_addrs.txt).
    std::vector<float> shakes(kShakeOffsets);
    std::vector<u8> program;
    (void)platform::ReadFile(platform::JoinPath(filesDir_, "SLUS_203.26"), program);
    if (const size_t at = games::common::OffsetInProgram(program, 0x337798, kShakeOffsets * 4); at != 0) std::memcpy(shakes.data(), program.data() + at, kShakeOffsets * 4);
    for (float& s : shakes) s = s >= -10.0f && s <= 10.0f ? s : 0.0f;
    return {.course = read(own ? CameraFileOf(own->venue) : ""), .common = read("COMMONOB"), .scripts = read("SCRIPTS"), .shakes = std::move(shakes)};
  }

  // Somebody of this game, whose bones another game's rider goes by.
  std::shared_ptr<const RiderJoints> Anybody() const {
    if (anybody_) return anybody_;
    Character mac;
    std::string error;
    if (!LoadRider(filesDir_, "mac", {}, mac, &error)) log::Warn("SSX Tricky: nobody can ride: {}", error);
    else if (const auto joints = std::static_pointer_cast<const RiderJoints>(mac.moves); CanRide(*joints)) anybody_ = joints;
    return anybody_;
  }

  // The animations of all who ride, each bank once for as long as the style is there.
  bool ReadBanks(std::span<const StageRider> riders) const {
    if (!banks_) banks_ = std::make_shared<Banks>();
    std::optional<Archive> archive;
    for (const StageRider& r : riders) {
      for (const int number : BanksFor(*r.joints)) {
        std::string why = "it is missing";
        if (!banks_->contains(number)) {
          if (!archive && !archive.emplace().Open(filesDir_, "ANM.BIG")) return false;
          std::vector<u8> bytes;
          if (!archive->Read(BankFile(number) + ".afl", bytes)) {
            log::Warn("SSX Tricky: the animations {} are missing", BankFile(number));
            return false;
          }
          bytes.resize((bytes.size() + 3) & ~size_t{3});
          banks_->emplace(number, std::move(bytes));
        }
        if (!CheckBank(banks_->at(number), r.joints->parts, &why)) {
          log::Warn("SSX Tricky: the animations {}: {}", BankFile(number), why);
          return false;
        }
      }
    }
    return true;
  }

  std::string filesDir_;
  mutable std::shared_ptr<const RiderJoints> anybody_;
  mutable std::shared_ptr<Banks> banks_;
};

struct Spread {
  std::vector<float> all;
  std::string Text() {
    if (all.empty()) return "none";
    std::sort(all.begin(), all.end());
    const auto at = [&](double part) { return all[static_cast<size_t>(part * static_cast<double>(all.size() - 1))]; };
    return std::format("half within {:.4g}, 90% within {:.4g}, 99% within {:.4g}, most {:.4g}", at(0.5), at(0.9), at(0.99), at(1.0));
  }
};

bool ReadLine(const std::string& text, RideLine& l) {
  std::istringstream in(text);
  const auto three = [&](Vec3& v) { in >> v.x >> v.y >> v.z; };
  in >> l.tick >> l.rider >> l.motion >> l.control >> l.surface >> l.fakie >> l.goofy;
  for (Vec3* v : {&l.place, &l.front, &l.up, &l.velocity, &l.normal, &l.dampNormal, &l.slip, &l.dig}) three(*v);
  for (float& t : l.turn) in >> t;
  for (Vec3* v : {&l.lean, &l.crouch, &l.brake}) three(*v);
  for (float* f : {&l.boostWarp, &l.timeWarp, &l.speedBoost, &l.trickBoost, &l.boost, &l.snow, &l.knee, &l.topSpeed, &l.spin, &l.flip, &l.leaning, &l.height, &l.launch, &l.heading, &l.path, &l.left}) in >> *f;
  in >> l.commandFor >> std::hex >> l.command;
  return !in.fail();
}

}  // namespace

std::optional<double> EventSeconds(std::string_view courseId, EventKind kind) {
  if (kind != EventKind::Slopestyle || ContentGame(courseId) != "tricky") return std::nullopt;
  const std::string_view code = courseId.substr(courseId.rfind('/') + 1);
  for (const games::tricky::EventCourse& c : games::tricky::EventCourses()) {
    if (code == c.code) return ShowoffSeconds(c.id);
  }
  return std::nullopt;
}

bool CheckRide(const std::string& filesDir, std::string_view characterId, std::string_view outfit, const Ground& ground, const CourseRoute& route, const std::string& path) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes)) return false;
  std::map<int, std::vector<RideLine>> everybody;
  std::istringstream in(std::string(bytes.begin(), bytes.end()));
  for (std::string text; std::getline(in, text);) {
    RideLine line;
    if (!ReadLine(text, line)) continue;
    everybody[line.rider].push_back(line);
  }
  const std::vector<RideLine>& lines = everybody[0];
  if (lines.size() < 2) return false;
  Character who;
  std::string error;
  if (!LoadRider(filesDir, characterId.substr(characterId.rfind('/') + 1), outfit, who, &error)) {
    log::Error("{}", error);
    return false;
  }
  const RiderSetup setup{who.moves, lines[0].place * 0.01f, lines[0].front, MovedBy::Player};
  const TrickyStyle style(filesDir);
  // What the camera did in the same steps (record_view), if that is there: its place, the way it looks and its angle.
  struct Seen {
    Vec3 place, way;
    float angle = 0;
  };
  std::map<int, Seen> views;
  int seenRider = 0;  // whom it shows
  if (std::vector<u8> text; platform::ReadFile(path + ".view", text)) {
    std::istringstream from(std::string(text.begin(), text.end()));
    for (std::string l; std::getline(from, l);) {
      std::istringstream parts(l);
      int tick = 0, rider = 0, motion = 0, control = 0;
      Seen v;
      if (parts >> tick >> rider >> motion >> control >> v.place.x >> v.place.y >> v.place.z >> v.way.x >> v.way.y >> v.way.z >> v.angle) views[tick] = v, seenRider = rider;
    }
  }
  for (const bool plain : {false, true}) {
    auto stage = style.StageFor(ground, route, {&setup, 1}, {}, plain);
    if (!stage) return false;
    log::Info("Riding check, with a {} abilities:", plain ? "computer rider's (as the game's demo has them)" : "player's");
    const RideInput going{.phase = RidePhase::Riding};
    // Off from the gate by the commands alone, until they are a metre apart. How the stick was held in the countdown isn't
    // written down: back or not at all, and as at its end for some part of it.
    size_t longest = 0;
    int bestHeld = 0;
    constexpr u32 kBack = 0x21;  // tControlCmd::GateCmd's Anticipate, -31
    u32 bestBefore = 0;
    const auto ride = [&](u32 before, int held, bool tell) {
      stage = style.StageFor(ground, route, {&setup, 1}, {}, plain);
      constexpr int kCountdown = 150;
      for (int i = 0; i <= kCountdown; ++i) {
        const RideInput waiting{.phase = RidePhase::Waiting, .waits = static_cast<float>(kCountdown - i) / 60.0f};
        stage->Follow(0, i > kCountdown - held ? lines[0].command : before);
        stage->Step({i < kCountdown ? &waiting : &going, 1});  // the race's first step, which the recording leaves out, last
      }
      for (size_t i = 0; i < lines.size(); ++i) {
        stage->Follow(0, lines[i].command);
        stage->Step({&going, 1});
        const RideLine l = stage->Line(0);
        if (tell && (i < 3 || i % 60 == 0)) log::Debug("  step {}: {:.3f} cm apart, {:.3f} cm/s (motion {} {}, control {} {})", i, Length(l.place - lines[i].place), Length(l.velocity - lines[i].velocity), l.motion, lines[i].motion, l.control, lines[i].control);
        if (Length(l.place - lines[i].place) > 100.0f) return i;
      }
      return lines.size();
    };
    for (const u32 before : {0u, kBack}) {
      for (int held = 0; held <= 60; ++held) {
        if (const size_t steps = ride(before, held, false); steps > longest) longest = steps, bestHeld = held, bestBefore = before;
      }
    }
    ride(bestBefore, bestHeld, true);
    log::Info("  from the gate on the same for {} of {} steps, within a metre (the stick held for {} of the countdown)", longest, lines.size(), bestHeld);
    // Then from what was written down, one step at a time.
    constexpr const char* kKinds[] = {"on the ground", "in the air", "on rails", "crashing"};
    struct {
      Spread place, speed, front, up;
      int steps = 0, other = 0;
    } results[4];
    std::map<std::string, int> others;
    for (size_t i = 0; i + 1 < lines.size(); ++i) {
      const RideLine &from = lines[i], &to = lines[i + 1];
      if (to.tick != from.tick + 1) continue;
      const int kind = from.motion == 2 ? 0 : from.motion == 1 ? 1 : from.motion == 3 ? 2 : from.motion == 5 ? 3 : -1;
      if (kind < 0) continue;
      stage->Put(0, from);
      stage->Follow(0, to.command);
      stage->Step({&going, 1});
      const RideLine l = stage->Line(0);
      auto& r = results[kind];
      ++r.steps;
      if (l.motion != to.motion) {
        ++r.other, ++others[std::format("{} to {}, there {}", from.motion, l.motion, to.motion)];
        continue;
      }
      if (plain && kind != 3 && (Length(l.place - to.place) > 1.0f || Length(l.velocity - to.velocity) > 50.0f)) {
        const Vec3 off = l.place - to.place, turned = l.velocity - from.velocity, there = to.velocity - from.velocity;
        log::Debug("  step {} ({}) at {:.2f} {:.2f} {:.2f}: apart by {:.2f} {:.2f} {:.2f} cm, speed changed by {:.0f} {:.0f} {:.0f}, there {:.0f} {:.0f} {:.0f}", from.tick, kKinds[kind], from.place.x * 0.01f, from.place.y * 0.01f, from.place.z * 0.01f, off.x, off.y, off.z, turned.x, turned.y, turned.z, there.x, there.y, there.z);
      }
      r.place.all.push_back(Length(l.place - to.place)), r.speed.all.push_back(Length(l.velocity - to.velocity));
      r.front.all.push_back(Length(l.front - to.front) * 57.29578f), r.up.all.push_back(Length(l.up - to.up) * 57.29578f);
    }
    for (size_t k = 0; k < std::size(results); ++k) {
      auto& r = results[k];
      if (r.steps == 0) continue;
      log::Info("  {}, {} steps, {} of them into another way of moving", kKinds[k], r.steps, r.other);
      log::Info("    place (cm): {}", r.place.Text());
      log::Info("    velocity (cm/s): {}", r.speed.Text());
      log::Info("    front (degrees): {}", r.front.Text());
      log::Info("    up (degrees): {}", r.up.Text());
    }
    for (const auto& [what, times] : others) log::Debug("  motion {}: {} times", what, times);
  }
  // The camera follows whom it showed all the way along, on its own.
  const std::vector<RideLine>& shown = everybody[seenRider];
  if (views.empty() || shown.empty()) return true;
  auto stage = style.StageFor(ground, route, {&setup, 1}, {}, true);
  if (!stage) return false;
  Spread away, turned, wider;
  for (size_t i = 0; i < shown.size(); ++i) {
    const RideInput going{.phase = RidePhase::Riding};
    stage->Put(0, shown[i > 0 ? i - 1 : 0]);
    stage->Follow(0, shown[i].command);
    stage->Step({&going, 1});
    const auto seen = views.find(shown[i].tick);
    CameraView view;
    if (i < 240 || seen == views.end() || !stage->View(0, view)) continue;
    const float angle = 2.0f * std::atan(std::tan(std::clamp(seen->second.angle * 0.5f, 0.054831136f, 1.3962634f)) * 0.75f);
    away.all.push_back(Length(view.position * 100.0f - seen->second.place));
    turned.all.push_back(Length(view.Forward() - seen->second.way) * 57.29578f);
    wider.all.push_back(std::abs(view.fieldOfView - angle) * 57.29578f);
    if (i % 60 == 0) log::Debug("  camera step {} (motion {}): {:.2f} cm, {:.2f} degrees apart", i, shown[i].motion, away.all.back(), turned.all.back());
  }
  log::Info("The camera, after rider {} of the recording, {} steps", seenRider, away.all.size());
  log::Info("    place (cm): {}", away.Text());
  log::Info("    way (degrees): {}", turned.Text());
  log::Info("    angle (degrees): {}", wider.Text());
  return true;
}

std::unique_ptr<online::Style> MakeOnlineStyle(std::string filesDir) { return std::make_unique<TrickyStyle>(std::move(filesDir)); }

}  // namespace ssx::online::tricky
