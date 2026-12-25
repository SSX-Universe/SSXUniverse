#include "ssx/online/tricky/style.h"

#include "own_course.h"
#include "ride/race_stage.h"
#include "rider_archive.h"
#include "riders.h"
#include "standing.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/hud.h"
#include "ssx/online/sounds.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <sstream>
#include <utility>

namespace ssx::online::tricky {
namespace {

using Banks = std::map<int, std::vector<u8>>;

// Their looks at the race so far: from behind, until the game's own camera is here.
class Behind {
public:
  void Look(const RiderState& at, bool first, CameraView& out) {
    constexpr float kBack = 4.5f, kUp = 1.9f, kAhead = 2.0f, kFollows = 0.08f, kSlow = 2.0f;
    const Vec3 flat{at.velocity.x, at.velocity.y, 0.0f};
    const Vec3 way = Length(flat) > kSlow ? Normalised(flat) : Normalised(Vec3{at.board.y.x, at.board.y.y, 0.0f});
    way_ = first ? way : Normalised(way_ + (way - way_) * kFollows);
    if (!(Length(way_) > 0.5f)) way_ = way;
    const Vec3 up{0, 0, 1};
    out.position = at.board.offset - way_ * kBack + up * kUp;
    const Vec3 to = at.board.offset + way_ * kAhead + up * 0.8f - out.position;
    out.yaw = std::atan2(to.y, to.x);
    out.pitch = std::atan2(to.z, std::hypot(to.x, to.y));
  }

private:
  Vec3 way_{0, 1, 0};
};

class TrickyRiders final : public online::Riders {
public:
  TrickyRiders(const Ground& ground, const CourseRoute& route, std::vector<StageRider> riders, std::vector<bool> shown, std::shared_ptr<const Banks> banks, const std::string& buttons, const StageRules& rules)
      : shown_(std::move(shown)), banks_(std::move(banks)), states_(riders.size()) {
    std::vector<StageBank> data;
    for (const auto& [number, bytes] : *banks_) data.push_back({number, bytes});
    stage_ = std::make_unique<RaceStage>(ground, route, OwnCourseOf(ground), riders, data, buttons, rules);
    states_.resize(stage_->Count());
    Show(true);
  }

  size_t Count() const override { return states_.size(); }
  void Step(std::span<const RideInput> inputs) override {
    stage_->Step(inputs);
    Show(false);
  }
  const RiderState& State(size_t rider) const override { return states_[rider]; }
  void Place(size_t rider, const RiderState* state) override { stage_->Place(rider, state); }
  void Watch(size_t rider) override {
    if (rider < states_.size() && std::exchange(watched_, rider) != rider) camera_.Look(states_[watched_], true, states_[0].camera);
  }
  void Meet(CourseLife* life) override { stage_->Meet(life); }
  void Take(const LifeGift& gift) override { stage_->Take(gift); }

private:
  void Show(bool first) {
    for (size_t i = 0; i < states_.size(); ++i) {
      stage_->Show(i, states_[i]);
      if (!shown_[i]) states_[i].bones.clear(), states_[i].shapes.clear();
    }
    if (!states_.empty()) camera_.Look(states_[watched_], first, states_[0].camera);
  }

  std::vector<bool> shown_;  // who has bones of this game
  std::shared_ptr<const Banks> banks_;
  std::unique_ptr<RaceStage> stage_;
  std::vector<RiderState> states_;
  Behind camera_;
  size_t watched_ = 0;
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
  bool RunsOwnCourses() const override { return false; }

  std::optional<double> TimeLimit(std::string_view courseId, const EventRules& rules) const override {
    if (rules.kind != EventKind::Slopestyle || ContentGame(courseId) != GameId()) return std::nullopt;
    const std::string_view code = courseId.substr(courseId.rfind('/') + 1);
    for (const games::tricky::EventCourse& c : games::tricky::EventCourses()) {
      if (code == c.code) return ShowoffSeconds(c.id);
    }
    return std::nullopt;
  }

  std::vector<EventOption> Options() const override {
    return {{.key = "abilities", .name = "Rider abilities", .choices = {{"0", "As the game begins"}, {"50", "Halfway"}, {"100", "The most they can be"}}, .standard = "0"},
            {.key = "difficulty", .name = "Difficulty", .choices = {{"0", "Easy"}, {"1", "Medium"}, {"2", "Hard"}}, .standard = "1", .forOpponents = true}};
  }

  bool Do(std::string_view what, RideInput& in) const override {
    using enum PadButton;
    if (what == "grab2") in.leftTrigger = 1.0f;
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

  std::unique_ptr<online::Riders> NewRiders(const Ground& ground, const CourseRoute& route, std::string_view, std::span<const RiderSetup> riders, const EventRules& rules) const override {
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
    std::vector<u8> books, buttons;
    if (!platform::ReadFile(platform::JoinPath(filesDir_, "DATA/TUTORIAL/TRICKDEF.DAT"), books) || !ReadTrickBooks(books)) log::Warn("SSX Tricky: the trick books can't be read");
    if (!platform::ReadFile(platform::JoinPath(filesDir_, "DATA/CONFIG/BTNMAP0.DAT"), buttons)) log::Warn("SSX Tricky: the game's buttons can't be read");
    return std::make_unique<TrickyRiders>(ground, route, std::move(all), std::move(shown), banks_, std::string(buttons.begin(), buttons.end()), RulesFrom(rules));
  }

  std::unique_ptr<Hud> LoadHud(std::string* error) const override {
    if (error) *error = "SSX Tricky's isn't in SSX Online yet";
    return nullptr;
  }
  std::unique_ptr<RideSounds> LoadSounds(std::string_view, std::string_view, const CourseDetails*, std::string* error) const override {
    if (error) *error = "SSX Tricky's sounds aren't in SSX Online yet";
    return nullptr;
  }

  // The race alone, without what is around it. Null if somebody can't ride.
  std::unique_ptr<RaceStage> StageFor(const Ground& ground, const CourseRoute& route, std::span<const RiderSetup> riders, const EventRules& rules, bool plain) const {
    StageRules stage = RulesFrom(rules);
    stage.plain = plain;
    std::vector<StageRider> all;
    for (const RiderSetup& r : riders) all.push_back({std::static_pointer_cast<const RiderJoints>(r.moves), r.start, r.direction, r.by});
    if (!ReadBanks(all)) return nullptr;
    std::vector<StageBank> data;
    for (const auto& [number, bytes] : *banks_) data.push_back({number, bytes});
    return std::make_unique<RaceStage>(ground, route, OwnCourseOf(ground), all, data, std::string(), std::move(stage));
  }

private:
  static StageRules RulesFrom(const EventRules& rules) {
    const auto number = [&](const char* key, int low, int high, int standard) {
      const auto found = rules.choices.find(key);
      int n = standard;
      if (found != rules.choices.end()) (void)std::from_chars(found->second.data(), found->second.data() + found->second.size(), n);
      return n >= low && n <= high ? n : standard;
    };
    return {.kind = rules.kind, .abilities = static_cast<float>(number("abilities", 0, 100, 0)) / 100.0f, .difficulty = number("difficulty", 0, 2, 1)};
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

bool CheckRide(const std::string& filesDir, std::string_view characterId, std::string_view outfit, const Ground& ground, const CourseRoute& route, const std::string& path) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes)) return false;
  std::vector<RideLine> lines;
  std::istringstream in(std::string(bytes.begin(), bytes.end()));
  for (std::string text; std::getline(in, text);) {
    RideLine line;
    if (ReadLine(text, line) && line.rider == 0) lines.push_back(line);
  }
  if (lines.size() < 2) return false;
  Character who;
  std::string error;
  if (!LoadRider(filesDir, characterId.substr(characterId.rfind('/') + 1), outfit, who, &error)) {
    log::Error("{}", error);
    return false;
  }
  const RiderSetup setup{who.moves, lines[0].place * 0.01f, lines[0].front, MovedBy::Player};
  const TrickyStyle style(filesDir);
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
  return true;
}

std::unique_ptr<online::Style> MakeOnlineStyle(std::string filesDir) { return std::make_unique<TrickyStyle>(std::move(filesDir)); }

}  // namespace ssx::online::tricky
