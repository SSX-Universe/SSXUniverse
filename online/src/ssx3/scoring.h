#pragma once

// What a rider's tricks are called and worth, the chains they make, and what the race display says of it all. Ported from
// the decomp's ai/ridermetrix.cpp (cRiderMetrix and cHUDFX), and what fe/ovstatehud.cpp keeps from one frame to the next.
//
// Not here yet: handplants, presses and grinds, and what pays in money or comes with other riders.
#include "ssx/online/course.h"
#include "ssx/online/style.h"

#include <array>
#include <string>
#include <vector>

namespace ssx::online::ssx3 {

// A trick's name in parts (tTrickNameDef), without those of tricks that aren't here yet. Numbers into the game's lists.
struct TrickName {
  u8 rail = 0, railSpin = 0, takeoff = 0, orient = 0, spin = 0, reps = 0, flip = 0, special = 0, postSpin = 0, grab = 0, lateGrab = 0, land = 0, monster = 0;
  bool toLate = false;
  bool operator==(const TrickName&) const = default;
  std::string Text() const;
};

// Grabs by their place in the game's list of names: the plain ones, then tweaked ones, then ubers.
constexpr int kFirstTweak = 19, kFirstUber = 35, kLastUber = 80;
struct GrabWorth {
  float points = 0.0f, each = 0.0f;  // for making it, and for every second it is held
};
GrabWorth WorthOf(int grab);

// Something on the race display (cHUDFX): how far through it is, 0 to 1, or how full, and what it says.
struct Effect {
  // In the order they are drawn. Each up to the last of the first group is there once at most.
  enum class Kind : u8 {
    TrickName, TrickPoints, BonusPoints, ComboPoints, BoostComing, Boost, TotalPoints, BuildUber, UberState, AirUber, Recover, StyleLabel,
    PointsAdded, BigAir, LongRail, LongGrab, Recovered, kSingle,
    EarnPoints = kSingle, EarnRepeatPoints, LosePoints, EarnCombo, LoseCombo, LoseBonus, MonsterTrick, OffLimits, None
  };
  Kind kind = Kind::None;
  float lasts = -1.0f, age = 0.0f;  // seconds; -1 for as long as it is wanted, and then `age` is how far through
  int number = 0, data = 0, more = 0;
  std::string text;
  float Part() const { return lasts < 0.0f ? age : age / lasts; }
};

// What there is to hear of a rider (cRider's Audio members, and what the game tells its sound system).
struct RideNoise {
  // As they last were on the ground, 0 to 1: how fast, how deep in the snow, how far over on an edge, how hard they brake.
  float speed = 0.0f, pressure = 0.0f, edging = 0.0f, braking = 0.0f;
  float pace = 0.0f;  // cm/s, now
  online::GroundKind kind = online::GroundKind::PackedSnow;  // under the board
  enum class On : u8 { Ground, Air, Rail, Crash, None } on = On::None;
  enum class Fall : u8 { None, Slides, Tumbles } fall = Fall::None;  // down on the ground after a crash
  bool boosts = false;
  float flight = 0.0f, flown = 0.0f, rises = 0.0f;  // seconds: a whole jump (0 until it is known), so far, and until its top
  float landed = 0.0f;  // cm/s into the ground, the last time
  int ubers = 0;        // landed since the start
  // What happened in this step.
  enum Happened : u32 { Lifts = 1, Lands = 2, Hits = 4, Crashes = 8, HitsGround = 16, Bumps = 32, GetsUp = 64, Tweaks = 128, NoBoost = 256, PutBack = 512, Earns = 1024 };
  u32 happened = 0;
};

// All of it, for this game's HUD and sounds.
struct RideShow final : online::RideDetails {
  const char* GameId() const override { return "ssx3"; }
  std::vector<Effect> effects;
  // How far through their turns the glow of an uber, the letters of one being done and the stars of a better trick are;
  // less than 0 for not at all.
  float uberGlow = -1.0f, uberSpin = -1.0f, levelUp = -1.0f;
  bool otherHelp = false;  // which of the two lines about ubers to show
  float boost = 0.0f;        // how full their boost is, 0 to 1
  float boostComing = 0.0f;  // and how full it would be if what they are doing paid off now
  bool backwards = false;    // riding the other way round than they like to
  float down = 0.0f;         // how far they have fallen over, 0 to 1
  float uberLeft = 0.0f;     // seconds for ubers
  RideNoise noise;
};

class Scoring {
public:
  // How the rider is, in the game's units.
  struct Now {
    float speed = 0.0f;
    bool upsideDown = false, onGround = false, windingUp = false;
    float recovered = -1.0f;                    // how much of a crash is shaken off, or -1 if there is none to
    bool turning = false;                       // a spin or flip goes on
    float turnWay = 0.0f, stickWay = 0.0f;      // which way that goes and the stick pulls, as angles
    bool pulling = false;                       // whether it does
    float inverted = 0.0f, offAxis = 0.0f;      // 0 to 1
    float boost = 0.0f;
    int uber = 0;                               // Riding's
    float uberLeft = 0.0f;
  };
  Scoring();
  void Step(const Now& now);

  // What happens. Those that give a number say how much of a full bar of boost it is worth.
  void Turned(float spin, float flip);  // how far they have turned since the trick began, in radians
  void TurnedOnRail(float spin, int stance);
  void Hold(int grab);
  void Release(int grab);
  void TurnLate(bool backwards);
  float Land(bool backwards, bool pipe, int stance, bool goofy);  // `stance`: how they slide, as Riding::Stance, 0 for not
  float TakeOff(bool backwards, bool pipe, bool goofy);
  float Wipeout();
  float Recover(bool shaken);
  float Reset(bool asked, float boost);
  void OffLimits() { Add(Effect::Kind::OffLimits, "", 1.5f); }
  void Finish();

  float Power() const { return power_; }        // what the trick is worth so far, in parts of a full bar
  int Total() const { return total_; }
  int Ubers() const { return totalUbers_; }     // landed since the start
  const TrickName& Last() const { return last_; }
  std::shared_ptr<RideShow> Show() const;

private:
  static constexpr size_t kShared = 10;  // how many of the others there can be at once
  struct Bonus {
    float from, points;
  };
  Effect& Of(Effect::Kind kind) { return effects_[static_cast<size_t>(kind)]; }
  void Add(Effect::Kind kind, std::string text, float lasts, int number = 0, int data = 0);
  void Keep(Effect::Kind kind, float part, int number = 0, int data = 0, int more = 0);  // stays until taken away
  void Remove(Effect::Kind kind);
  void RemoveBonuses();
  int BonusFor(int& level, float value, std::span<const Bonus> bonuses, Effect::Kind kind);
  int Points() const;
  int StylePoints() const;
  void ResetTrick();
  void ResetCombo();
  void EarnCombo();
  void LoseAll();
  bool Name(TrickName& out, bool backwards, bool pipe, int stance, bool goofy);
  int Repeats(const TrickName& name);
  float Earn(bool backwards, bool pipe, int stance, bool goofy, bool takingOff);
  void ShowStyle(const Now& now);
  void ShowUbers(const Now& now);
  void ShowNow(const Now& now);

  std::array<Effect, static_cast<size_t>(Effect::Kind::kSingle) + kShared> effects_;
  // The trick being done.
  float power_ = 0.0f, style_ = 0.0f;
  bool fromBackwards_ = false, fromPipe_ = false, late_ = false;
  int fromRail_ = 0, rail_ = 0;
  float slid_ = -1.0f, inAir_ = -1.0f, held_ = -1.0f;  // centimetres, seconds, seconds; -1 for not
  float spin_ = 0.0f, flip_ = 0.0f, each_ = 0.0f;
  std::array<int, 3> grabs_{};
  int ubers_ = 0, bonus_ = 0, airLevel_ = 0, grabLevel_ = 0, railLevel_ = 0;
  bool uber_ = false;
  // The chain of them.
  int links_ = 0, comboPoints_ = 0;
  float comboLeft_ = -1.0f;
  std::array<TrickName, 10> lately_;
  size_t nextLately_ = 0;
  TrickName last_;
  int total_ = 0, totalUbers_ = 0;
  bool finished_ = false;
  // The display's.
  float uberGlow_ = -1.0f, uberSpin_ = -1.0f, levelUp_ = -1.0f;
  int level_ = -1;
  bool otherHelp_ = false;
};

}  // namespace ssx::online::ssx3
