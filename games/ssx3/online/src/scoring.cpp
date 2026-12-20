#include "scoring.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace ssx::games::ssx3 {
namespace {

using Kind = Effect::Kind;

constexpr float kPi = std::numbers::pi_v<float>, kStep = 1.0f / 60.0f;
constexpr float kPower = 1.0f / 10000.0f;  // of a full bar of boost, for a point

// The parts of names, as the game lists them.
constexpr std::array<const char*, 7> kTakeoffs{
    "", "Switch ", "Rail To ", "Rail To Switch ", "Late ", "Nose Press To ", "Tail Press To "};
constexpr std::array<const char*, 3> kOrients{
    "", "FS ", "BS "};
constexpr std::array<const char*, 15> kSpins{
    "", "180 ", "360 ", "540 ", "720 ", "900 ", "1080 ", "1260 ", "1440 ", "1620 ", "1800 ", "1980 ", "2160 ", "2340 ", "2520 "};
constexpr std::array<const char*, 6> kReps{
    "", "", "Double ", "Triple ", "Quad ", "5x "};
constexpr std::array<const char*, 5> kFlips{
    "", "Front Flip ", "Back Flip ", "Rodeo ", "Misty "};
constexpr std::array<const char*, 55> kSpecials{
    "", "???", "Crippler ", "Egg Flip ", "Mc Twist ", "Haakon Flip ", "Wetcat ", "Full On ", "Breakdancer ", "Scratch Artist ", "Famous ", "DJ ",
    "Mindless ", "Banzai ", "Shiny ", "Torpedo ", "Twister ", "Nose Picker ", "Horrifying ", "Gross ", "Backwash ", "Ambulance Trip ", "Ligament ",
    "Cartilage ", "Hospitalized ", "Life Insurance ", "Tripped Out ", "Plain Brown Wrapper ", "Brown Bag ", "Lunch Box ", "Grab Bag ",
    "Crippled Squirrel ", "Montezuma ", "Homesick ", "Double Jointed ", "Spider ", "Chunks ", "Heimlich ", "Gargle ", "Sick ", "Shell Cracker ",
    "Deathwish ", "Iron Lung ", "Multiple Fracture ", "Roadkill ", "Cheesy McQueen ", "Disco Dancer ", "Bento Box ", "Side of Fries ",
    "Washer Drier ", "Tasty Mix ", "Funkadelic ", "Dizzy Dene ", "Big Toe ", "Flip A Nator "};
constexpr std::array<const char*, 6> kRails{
    "", "50/50 Rail ", "Switch 50/50 Rail ", "FS Rail ", "BS Rail ", "Bonk "};
constexpr std::array<const char*, 85> kGrabs{
    "", "Combo Grab ", "", "Indy ", "Method ", "Mute ", "Stalefish ", "Nosegrab ", "Tailgrab ", "Stiffy ", "Chicken Salad ", "Lein ", "Melancholy ",
    "Seatbelt ", "Shifty ", "Spaghetti ", "Stalemasky ", "Swiss Cheese ", "", "SINFUL Indy ", "Method MADNESS ", "MUTATION ", "FILET O'Stalefish ",
    "NOSEBLEED ", "Tail WAG ", "IFFY Stiffy ", "RUBBER Chicken Salad ", "MEAN Lein ", "GLEEFUL Melancholy ", "BUCKLED Seatbelt ", "NIFTY Shifty ",
    "MEATBALLED Spaghetti ", "FRESH Stalemasky ", "RIPE Swiss Cheese ", "", "Springer ", "Tricky Flicky ", "G-Money ", "Superman ", "Smithereen ",
    "Torpedo ", "Extended Play ", "Can Opener ", "Mattrickulater ", "Karolicker ", "Judo ", "dnL BOOST ", "Reach Around ", "Mahogany ", "jib O ",
    "Indian ", "Hand in Hand ", "Kort Martial ", "Clean Sweep ", "Counter Point ", "Bar Hop ", "SSXorcist ", "dnL FlipIt ", "Katana ",
    "Amazing Spenco ", "Jay Tear ", "Morgan Grinder ", "Slinger ", "Svelton ", "Lukeloo ", "Big Unit ", "Kickin A ", "Madonna ", "Vacation ",
    "Footloose ", "Trickitello ", "Acrobat ", "Superman Barspin ", "Capo ", "Banger ", "Pommel Me ", "Walking the Dog ", "Sugar Rush ",
    "LaLaLa Lock Step ", "Pirouette Grind ", "Guillotine ", "Dirt Nap ", "Old School Funk ", "Nibbler ", "Ball O Fun "};
constexpr std::array<const char*, 25> kMonsters{
    "", "Da Housecat ", "Aphrodite ", "Thrice ", "Swollen Member ", "Yellowcard ", "Alpine Star ", "MxPx ", "Ultimate dnL BOOST ", "Black Eyed Pea ",
    "Deepsky ", "Basement Jaxx ", "Fischerspooner ", "Chemical Brother ", "X-Executioner ", "Ultimate dnL FlipIt ", "Juana's Addicion ",
    "Audio Bully ", "Finger 11 ", "N.E.R.D. Fly or Die ", "Overseer ", "Stoneage ", "Autopilot Off ", "The Automator ", "Placebo "};
constexpr std::array<const char*, 4> kLands{
    "", "Air", "To Fakie", "To Rail"};

// The special trick for each number of half spins and flips, off a kicker and in a pipe; 14 spins and 5 flips more are the other way round.
constexpr u8 kKickerSpecials[29][11] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50},
    {0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50},
    {0, 0, 0, 19, 7, 45, 0, 0, 38, 26, 50},
    {0, 0, 0, 19, 7, 45, 0, 0, 38, 26, 50},
    {0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49},
    {0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49},
    {0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49},
    {0, 8, 10, 20, 17, 46, 27, 29, 44, 36, 49},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 22, 52, 0, 0, 0, 42, 53},
    {0, 0, 0, 0, 22, 52, 0, 0, 0, 42, 53},
    {0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53},
    {0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53},
    {0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54},
    {0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54},
    {0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54},
    {0, 13, 14, 16, 23, 51, 32, 33, 41, 43, 54},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
};
constexpr u8 kPipeSpecials[29][11] = {
    {0, 3, 0, 0, 0, 0, 3, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50},
    {0, 0, 0, 0, 7, 45, 0, 0, 0, 26, 50},
    {0, 6, 0, 19, 7, 45, 0, 0, 38, 26, 50},
    {0, 0, 0, 19, 7, 45, 0, 0, 38, 26, 50},
    {0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49},
    {0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49},
    {0, 8, 10, 19, 17, 46, 27, 29, 38, 36, 49},
    {0, 8, 10, 20, 17, 46, 27, 29, 44, 36, 49},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 9, 11, 20, 18, 47, 28, 30, 44, 37, 48},
    {0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, 4, 0, 0, 22, 52, 0, 0, 0, 42, 53},
    {0, 0, 0, 0, 22, 52, 0, 0, 0, 42, 53},
    {0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53},
    {0, 0, 0, 21, 22, 52, 0, 0, 40, 42, 53},
    {0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54},
    {0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54},
    {0, 13, 14, 21, 23, 51, 32, 33, 40, 43, 54},
    {0, 13, 14, 16, 23, 51, 32, 33, 41, 43, 54},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
    {0, 12, 15, 16, 24, 25, 31, 34, 41, 35, 39},
};

// Tricks with a name of their own and points for it (tMonsterTrick).
struct Monster {
  int name, points;
  u8 orient, spin, reps, flip, postSpin, grab, lateGrab;
};
constexpr Monster kMonsterTricks[] = {
    {1, 10000, 1, 3, 0, 0, 0, 37, 0},
    {2, 10000, 0, 0, 3, 2, 0, 38, 0},
    {3, 10000, 1, 0, 1, 3, 4, 39, 0},
    {4, 10000, 2, 4, 0, 0, 0, 40, 0},
    {5, 10000, 2, 5, 0, 0, 0, 43, 0},
    {6, 20000, 1, 0, 2, 2, 3, 44, 0},
    {7, 10000, 0, 0, 1, 2, 0, 7, 45},
    {8, 20000, 1, 0, 1, 3, 4, 46, 0},
    {9, 10000, 2, 5, 0, 0, 0, 49, 0},
    {10, 10000, 1, 5, 0, 0, 0, 50, 4},
    {11, 20000, 2, 0, 1, 4, 5, 51, 0},
    {12, 20000, 2, 0, 1, 2, 2, 52, 6},
    {13, 20000, 0, 0, 2, 2, 0, 55, 5},
    {14, 30000, 1, 0, 3, 2, 1, 56, 0},
    {15, 20000, 1, 0, 2, 1, 2, 57, 3},
    {16, 20000, 2, 4, 0, 0, 0, 3, 58},
    {17, 10000, 1, 6, 0, 0, 0, 61, 0},
    {18, 20000, 2, 0, 1, 2, 2, 62, 0},
    {19, 30000, 1, 0, 1, 4, 4, 63, 7},
    {20, 30000, 0, 0, 3, 2, 0, 7, 64},
    {21, 20000, 2, 0, 2, 2, 1, 67, 0},
    {22, 20000, 0, 0, 2, 2, 0, 68, 30},
    {23, 20000, 2, 2, 0, 0, 0, 30, 69},
    {24, 20000, 2, 3, 0, 0, 0, 3, 70},
};

constexpr bool IsShared(Kind kind) { return kind >= Kind::kSingle; }

float Towards(float value, float target, float by) { return value < target ? std::min(value + by, target) : std::max(value - by, target); }
int Towards(int value, int target, int by) { return value < target ? std::min(value + by, target) : std::max(value - by, target); }

// To the nearest half turn (gRound180), in half turns.
int HalfTurns(float angle) {
  const int degrees = static_cast<int>(std::clamp(angle, -1e5f, 1e5f) * (180.0f / kPi)), rest = degrees % 180;
  return (degrees - rest + (rest < -90 ? -180 : rest > 90 ? 180 : 0)) / 180;
}

// How many stars (calcTrickLevel).
int LevelOf(int points) { return points < 1000 ? 0 : points < 2500 ? 1 : points < 4000 ? 2 : points < 7500 ? 3 : points < 11500 ? 4 : 5; }

// Goes round from 0 to `most` (updateAnimPlayCycle), and once from 0 to 1 (updateAnimPlayOnce).
void GoRound(float& frame, float by, float most) {
  frame += by;
  while (frame > most) frame -= most;
}
void GoOnce(float& frame, float by) { frame = frame >= 1.0f ? -1.0f : std::min(frame + by, 1.0f); }

}  // namespace

std::string TrickName::Text() const {
  std::string out;
  const auto add = [&out](const auto& list, size_t i) { out += i < list.size() ? list[i] : ""; };
  add(kRails, rail);
  add(kSpins, railSpin);
  add(kTakeoffs, takeoff);
  add(kOrients, orient);
  add(kSpins, spin);
  add(kReps, reps);
  add(kFlips, flip);
  add(kSpecials, special);
  add(kSpins, postSpin);
  add(kGrabs, grab);
  if (toLate) out += "To Late ";
  add(kGrabs, lateGrab);
  add(kLands, land);
  add(kMonsters, monster);
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out;
}

// cBELibrary::grabPointsDB
GrabWorth WorthOf(int grab) {
  if (grab >= 71 && grab <= kLastUber) return {3000, 4000};
  if (grab >= kFirstUber && grab < 71) {
    constexpr std::array<float, 3> kByKind{1000, 2000, 2500};  // two of each
    return {kByKind[static_cast<size_t>(grab - kFirstUber) % 6 / 2], 3000};
  }
  if (grab >= kFirstTweak && grab <= 33) return {200, 500};
  if (grab >= 3 && grab <= 17) return {grab <= 6 ? 200.0f : grab <= 9 ? 250.0f : grab == 14 ? 350.0f : 300.0f, 400};
  return {};
}

Scoring::Scoring() = default;

// --- What is on the display ---

void Scoring::Add(Kind kind, std::string text, float lasts, int number, int data) {
  size_t slot = static_cast<size_t>(kind);
  if (IsShared(kind)) {  // a free one, or the one nearest its end (allocHUDfx)
    slot = static_cast<size_t>(Kind::kSingle);
    for (size_t i = slot; i < effects_.size(); ++i) {
      if (effects_[i].kind == Kind::None) {
        slot = i;
        break;
      }
      if (effects_[i].Part() > effects_[slot].Part()) slot = i;
    }
  }
  effects_[slot] = {.kind = kind, .lasts = lasts, .number = number, .data = data, .text = std::move(text)};
}

void Scoring::Keep(Kind kind, float part, int number, int data, int more) { Of(kind) = {.kind = kind, .age = part, .number = number, .data = data, .more = more}; }

void Scoring::Remove(Kind kind) { Of(kind).kind = Kind::None; }

void Scoring::RemoveBonuses() {
  for (const Kind k : {Kind::BigAir, Kind::LongRail, Kind::LongGrab}) Remove(k);
}

// Rounded down to tens.
int Scoring::Points() const {
  const int points = static_cast<int>(power_ * 10000.0f + 5.0f);
  return points - points % 10;
}
int Scoring::StylePoints() const {
  const int points = static_cast<int>(style_ * 10000.0f + 5.0f);
  return points - points % 10;
}

// updateBonusLevelAndCalcPoints: something went on long enough for the next reward.
int Scoring::BonusFor(int& level, float value, std::span<const Bonus> bonuses, Kind kind) {
  if (static_cast<size_t>(level) >= bonuses.size() || value < bonuses[static_cast<size_t>(level)].from) return 0;
  const int points = static_cast<int>(bonuses[static_cast<size_t>(level++)].points);
  RemoveBonuses();
  Add(kind, "", 1.5f, points);
  return points;
}

void Scoring::Step(const Now& now) {
  static constexpr std::array<Bonus, 3> kAir{{{6, 5000}, {8, 5000}, {10, 10000}}}, kGrab{{{3, 4000}, {6, 2000}, {9, 1000}}};
  static constexpr std::array<Bonus, 11> kRail{{{10000, 1000}, {12000, 3000}, {14000, 5000}, {16000, 7000}, {18000, 9000}, {20000, 12000}, {22000, 16000}, {24000, 20000}, {26000, 30000}, {28000, 40000}, {30000, 50000}}};
  if (comboLeft_ >= 0.0f && now.onGround && !now.windingUp) {
    comboLeft_ -= kStep;
    if (comboLeft_ <= 0.0f) EarnCombo();
  }
  if (inAir_ >= 0.0f) bonus_ += BonusFor(airLevel_, inAir_ += kStep, kAir, Kind::BigAir);
  if (held_ >= 0.0f) {
    power_ += each_;
    bonus_ += BonusFor(grabLevel_, held_ += kStep, kGrab, Kind::LongGrab);
  }
  if (slid_ >= 0.0f) {
    const float far = now.speed * kStep;
    power_ += far * 0.5f * kPower;
    if (now.upsideDown) style_ += far * 2.0f * kPower;
    bonus_ += BonusFor(railLevel_, slid_ += far, kRail, Kind::LongRail);
  }
  ShowNow(now);
  for (Effect& e : effects_) {
    if (e.kind != Kind::None && e.lasts >= 0.0f && (e.age += kStep) >= e.lasts) e.kind = Kind::None;
  }
}

// updateStaticHUD: what stays there.
void Scoring::ShowNow(const Now& now) {
  if (const int points = Points(); points > 0) Add(Kind::TrickPoints, std::to_string(points), -1.0f, points, LevelOf(points));
  if (now.recovered >= 0.0f) Keep(Kind::Recover, std::min(now.recovered, 1.0f));
  else Remove(Kind::Recover);
  ShowStyle(now);
  const auto slide = [&](Kind kind, float to) { Keep(kind, Of(kind).kind == Kind::None ? now.boost : Towards(Of(kind).Part(), to, kStep)); };
  slide(Kind::BoostComing, std::min(now.boost + power_, 1.0f));
  slide(Kind::Boost, now.boost);
  ShowUbers(now);
  Keep(Kind::TotalPoints, 0.0f, total_);
  if (const Effect& e = Of(Kind::ComboPoints); e.kind != Kind::None) {
    Keep(Kind::ComboPoints, Towards(e.Part(), 1.0f, kStep), Towards(e.number, comboPoints_, 70), links_, comboLeft_ < 0.0f ? 4 : static_cast<int>(comboLeft_ * (196.0f / 60.0f)));
  }
  const int style = StylePoints(), bonus = bonus_ + style;
  if (const Effect& e = Of(Kind::BonusPoints); e.kind != Kind::None) Keep(Kind::BonusPoints, e.number - e.data == bonus_ ? Towards(e.Part(), 1.0f, kStep) : 0.0f, bonus, style);
  else if (bonus > 0) Keep(Kind::BonusPoints, 0.0f, bonus, style);

  // The stars pop when there are more of them.
  if (const Effect& e = Of(Kind::TrickPoints); e.kind != Kind::None) {
    if (levelUp_ >= 0.0f) GoOnce(levelUp_, 1.0f / 48.0f);
    if (level_ >= 0 && level_ != e.data) levelUp_ = 0.0f;
    level_ = e.data;
  } else {
    levelUp_ = -1.0f;
    level_ = -1;
  }
}

// Pulling another way than one turns earns a little, and has names.
void Scoring::ShowStyle(const Now& now) {
  const int before = Of(Kind::StyleLabel).kind != Kind::None ? Of(Kind::StyleLabel).data : 0;
  Remove(Kind::StyleLabel);
  if (!now.turning || !now.pulling) return;
  const float apart = std::remainder(now.turnWay - now.stickWay, 2.0f * kPi), far = std::abs(apart), way = std::abs(now.turnWay), stick = std::abs(now.stickWay);
  const char* label = nullptr;
  int which = 0;
  float worth = 0.0f;
  const auto is = [&](const char* text, int number, float by) { label = text, which = number, worth = by; };
  if (far > kPi * 0.875f) {
    is("STALLED!", 1, way > kPi * 0.875f || way < kPi * 0.125f ? 1.0f : way > kPi * 0.375f && way < kPi * 0.625f ? 5.0f : 2.0f);
  } else if (far > kPi * 0.375f) {
    const float side = apart * now.turnWay;
    if ((side > 0.0f && way > kPi * 0.5f) || (side < 0.0f && way < kPi * 0.5f)) {
      if (now.offAxis > 0.1f) is("OFF-AXIS!", 2, 3.0f);
    } else if (now.inverted > 0.1f) {
      is("INVERTED!", 3, 2.0f);
    }
  } else if (far > kPi * 0.125f) {
    if (stick < kPi * 0.25f || stick > kPi * 0.75f) is("LATE SPIN!", 4, 1.0f);
    else is("LATE FLIP!", 5, 2.0f);
  }
  if (!label) return;
  Add(Kind::StyleLabel, label, -1.0f, 0, which);
  style_ += worth * 0.05f * kStep;
  if (which != before) Keep(Kind::BonusPoints, 0.0f, bonus_ + StylePoints(), StylePoints());
}

void Scoring::ShowUbers(const Now& now) {
  const auto part = [&](Kind kind) { return Of(kind).kind == Kind::None ? 0.0f : Of(kind).Part(); };
  const int done = std::min(now.uber, 10);
  if (done > 0) Keep(Kind::BuildUber, Towards(part(Kind::BuildUber), std::min(static_cast<float>(done - 1) / 9.0f, 1.0f), 0.4f * kStep), 0, done - 1);
  else Remove(Kind::BuildUber);

  const int doing = std::min(ubers_ + (uber_ ? 1 : 0), 10 - done);
  if (doing > 0) {
    Keep(Kind::AirUber, Towards(part(Kind::AirUber), static_cast<float>(doing) / 9.0f, kStep), 0, doing);
    if (uberSpin_ < 0.0f) uberSpin_ = 0.5f;
    else GoRound(uberSpin_, 0.0879163444f, 1.0f);
  } else {
    Remove(Kind::AirUber);
    uberSpin_ = -1.0f;
  }

  constexpr float kLasts = 20.0f;  // seconds an uber can be done in
  if (Of(Kind::UberState).kind == Kind::None) {
    if (now.uberLeft > 0.0f) Keep(Kind::UberState, 0.0f);
  } else if (part(Kind::UberState) == 1.0f && now.uberLeft == 0.0f) {
    Remove(Kind::UberState);
  } else {
    Keep(Kind::UberState, Towards(part(Kind::UberState), std::min(1.0f - now.uberLeft / kLasts, 1.0f), kStep), 0, now.uber);
  }
  const float gone = part(Kind::UberState);
  if (Of(Kind::UberState).kind == Kind::None || gone == 1.0f) {
    if (uberGlow_ >= 0.0f) otherHelp_ = !otherHelp_;
    uberGlow_ = -1.0f;
  } else if (uberGlow_ < 0.0f) {
    uberGlow_ = 1.0f;
  } else {
    GoRound(uberGlow_, 0.0333333351f / (std::clamp(1.0f - gone, 0.0f, 1.0f) * 0.9104143977f + 0.02997256f), 2.0f);
  }
}

std::shared_ptr<const RideShow> Scoring::Show() const {
  auto show = std::make_shared<RideShow>();
  for (const Effect& e : effects_) {
    if (e.kind != Kind::None) show->effects.push_back(e);
  }
  show->uberGlow = uberGlow_;
  show->uberSpin = uberSpin_;
  show->levelUp = levelUp_;
  show->otherHelp = otherHelp_;
  return show;
}

// --- What happens ---

void Scoring::ResetTrick() {
  power_ = style_ = 0.0f;
  fromBackwards_ = fromPipe_ = late_ = uber_ = false;
  fromRail_ = rail_ = ubers_ = bonus_ = airLevel_ = grabLevel_ = railLevel_ = 0;
  slid_ = inAir_ = held_ = -1.0f;
  spin_ = flip_ = each_ = 0.0f;
  grabs_ = {};
}

void Scoring::ResetCombo() {
  Remove(Kind::ComboPoints);
  links_ = comboPoints_ = 0;
  comboLeft_ = -1.0f;
}

void Scoring::EarnCombo() {
  if (links_ >= 2 && comboPoints_ > 0) {
    total_ += comboPoints_;
    Add(Kind::EarnCombo, std::to_string(comboPoints_), 1.5f, comboPoints_, links_);
    Add(Kind::PointsAdded, "", 0.7f, comboPoints_);
  }
  ResetCombo();
}

void Scoring::Turned(float spin, float flip) {
  constexpr float kSpinWorth = 500.0f * kPower / kPi, kFlipWorth = 900.0f * kPower / kPi;
  power_ += (std::abs(spin) - std::abs(spin_)) * kSpinWorth + (std::abs(flip) - std::abs(flip_)) * kFlipWorth;
  power_ = std::max(power_, 0.0f);
  spin_ = spin;
  flip_ = flip;
}

void Scoring::TurnedOnRail(float spin, int stance) {
  rail_ = stance;
  Turned(spin, flip_);
}

void Scoring::Hold(int grab) {
  const GrabWorth worth = WorthOf(grab);
  power_ += worth.points * kPower;
  each_ = worth.each * kPower * kStep;
  held_ = std::max(held_, 0.0f);
  if (grab >= kFirstUber) uber_ = true;
  comboLeft_ = -1.0f;
}

void Scoring::Release(int grab) {
  for (size_t i = 0; i < grabs_.size(); ++i) {  // the same again isn't another one
    if (grabs_[i] != 0 && !(grabs_[i] == grab && i + 1 < grabs_.size() && grabs_[i + 1] == 0)) continue;
    grabs_[i] = grab;
    break;
  }
  if (grab >= kFirstUber) ++ubers_;
  held_ = -1.0f;
  uber_ = false;
}

// The trick so far gets its name; what follows is another.
void Scoring::TurnLate(bool backwards) {
  if (TrickName name; Name(name, false, false, 0, false)) {
    if (name.monster != 0) {
      const int points = kMonsterTricks[name.monster - 1].points;
      power_ += static_cast<float>(points) * kPower;
      Add(Kind::MonsterTrick, "", 1.5f, points);
    }
    Repeats(name);
    last_ = name;
    Add(Kind::TrickName, name.Text(), 3.0f);
  }
  if (power_ > 0.0f) {
    fromBackwards_ = backwards;
    spin_ = flip_ = 0.0f;
    fromPipe_ = false;
    fromRail_ = 0;
    held_ = -1.0f;
    late_ = true;
    grabs_ = {};
  }
  comboLeft_ = -1.0f;
}

float Scoring::Land(bool backwards, bool pipe, int stance, bool goofy) {
  if (stance != 0 && power_ > 0.0f) power_ += 0.13f;
  const float earned = Earn(backwards, pipe, stance, goofy, false);
  ResetTrick();
  fromBackwards_ = backwards;
  fromPipe_ = pipe;
  fromRail_ = rail_ = stance;
  if (stance != 0) slid_ = 0.0f;
  return earned;
}

float Scoring::TakeOff(bool backwards, bool pipe, bool goofy) {
  const int from = rail_;
  const float earned = Earn(false, false, 0, goofy, true);
  ResetTrick();
  fromRail_ = from;
  fromPipe_ = pipe;
  fromBackwards_ = backwards;
  inAir_ = 0.0f;
  return earned;
}

// losePoints: shows what is thrown away.
void Scoring::LoseAll() {
  const auto lose = [&](int points, Kind from, Kind to) {
    if (points <= 0) return;
    Remove(from);
    Add(to, std::to_string(points), 1.5f, points);
  };
  lose(Points(), Kind::TrickPoints, Kind::LosePoints);
  lose(comboPoints_, Kind::ComboPoints, Kind::LoseCombo);
  lose(bonus_ + StylePoints(), Kind::BonusPoints, Kind::LoseBonus);
  RemoveBonuses();
  ResetTrick();
  ResetCombo();
}

float Scoring::Wipeout() {
  const float costs = Points() > 0 ? -0.25f : 0.0f;
  LoseAll();
  return costs;
}

float Scoring::Recover(bool shaken) {
  if (!shaken) return 0.0f;
  Add(Kind::Recovered, "", 1.5f);
  return 0.1f;
}

// The game has it the other way round from what its names say: being reset costs a tenth, asking for it most of the bar.
float Scoring::Reset(bool asked, float boost) {
  LoseAll();
  return boost * (asked ? -0.7f : -0.1f);
}

void Scoring::Finish() {
  if (!finished_) EarnCombo();
  finished_ = true;
}

// --- Names and points ---

// buildTrickName, and what makes it one with a name of its own. False if there is nothing to name.
bool Scoring::Name(TrickName& out, bool backwards, bool pipe, int stance, bool goofy) {
  out = {};
  const int spin = HalfTurns(fromBackwards_ ? -spin_ : spin_), turned = HalfTurns(rail_ == 4 ? -flip_ : flip_);
  const int flips = std::abs(turned / 2), spins = std::abs(spin);
  if (rail_ != 0) {
    if (slid_ <= 50.0f) {
      out.rail = 5;
      return true;
    }
    out.rail = static_cast<u8>(goofy && rail_ <= 2 ? 3 - rail_ : rail_);
    out.railSpin = static_cast<u8>(std::min(spins, 10));
    return true;
  }
  const int corks = std::min(flips, spins / 3);  // a flip with three half turns of spin each
  const int spinAt = spin > 0 || spins >= 15 ? spins + 14 : spins, flipAt = turned < 0 || flips >= 6 ? flips + 5 : flips;
  const int grabs = static_cast<int>(std::find(grabs_.begin(), grabs_.end(), 0) - grabs_.begin());
  if (spinAt >= 29 || flipAt >= 11) {
    out.special = 1;
    return true;
  }
  out.takeoff = fromRail_ != 0 ? (fromBackwards_ ? 3 : 2) : late_ ? 4 : fromBackwards_ ? 1 : 0;
  out.special = (fromPipe_ && pipe ? kPipeSpecials : kKickerSpecials)[spinAt][flipAt];
  if (out.special == 0) {
    if (spins > 0) out.orient = spin > 0 ? 2 : 1;
    if (flips == 0) out.spin = static_cast<u8>(spins);
    out.reps = static_cast<u8>(flips);
    if (flips > 0) out.flip = corks == flips ? (flip_ > 0.0f ? 4 : 3) : (flip_ > 0.0f ? 1 : 2);
  }
  if (flips > 0 && spins != flips * 3) out.postSpin = static_cast<u8>(spins);
  if (stance != 0) out.land = 3;
  else if (out.special == 0 && (corks == 0 || out.postSpin != 0)) out.land = backwards && !fromBackwards_ ? 2 : spins == 0 && flips == 0 && grabs > 0 ? 1 : 0;
  if (grabs > 0) out.grab = static_cast<u8>(grabs_[0]);
  if (grabs > 1) {
    out.toLate = true;
    out.lateGrab = static_cast<u8>(grabs == 2 ? grabs_[1] : 1);
  }
  if (flips == 0 && spins == 0 && grabs == 0) return false;
  for (const Monster& m : kMonsterTricks) {
    if (out.orient != m.orient || out.spin != m.spin || out.reps != m.reps || out.flip != m.flip || out.postSpin != m.postSpin || out.grab != m.grab || out.lateGrab != m.lateGrab) continue;
    out = {};
    out.monster = static_cast<u8>(m.name);
    break;
  }
  return true;
}

// addToHistory: how many of the last ten were the same.
int Scoring::Repeats(const TrickName& name) {
  if (late_ || rail_ != 0) return 0;
  const int same = name.lateGrab != 1 && name.special != 1 ? static_cast<int>(std::count(lately_.begin(), lately_.end(), name)) : 0;
  lately_[nextLately_++ % lately_.size()] = name;
  return same;
}

// earnNameAndPoints: the less the more often it was done lately.
float Scoring::Earn(bool backwards, bool pipe, int stance, bool goofy, bool takingOff) {
  Remove(Kind::TrickPoints);
  Remove(Kind::BonusPoints);
  RemoveBonuses();
  if (finished_) return 0.0f;
  float boost = 0.0f;
  if (Points() > 0) {
    int times = 1;
    if (TrickName name; Name(name, backwards, pipe, stance, goofy)) {
      if (name.monster != 0) {
        const int extra = kMonsterTricks[name.monster - 1].points;
        power_ += static_cast<float>(extra) * kPower;
        Add(Kind::MonsterTrick, "", 1.5f, extra);
      }
      times += Repeats(name);
      last_ = name;
      Add(Kind::TrickName, name.Text(), 3.0f);
    }
    const int whole = Points(), style = StylePoints();
    if (const int link = whole / times; link > 0) {  // addToComboChain
      ++links_;
      comboLeft_ = -1.0f;
      comboPoints_ += static_cast<int>(static_cast<float>(link) * std::clamp((static_cast<float>(links_) + 10.0f) * 0.05f, 0.5f, 2.0f));
      Keep(Kind::ComboPoints, 0.0f, Of(Kind::ComboPoints).kind == Kind::None ? 0 : Of(Kind::ComboPoints).number, links_);
    }
    boost = power_ / static_cast<float>(times);
    int points = whole / times;
    points += bonus_ + style - points % 10;
    total_ += points;
    totalUbers_ += ubers_;
    Add(times > 1 ? Kind::EarnRepeatPoints : Kind::EarnPoints, std::to_string(points), 2.5f, points, LevelOf(whole));
    Add(Kind::PointsAdded, "", 0.7f, points);
  }
  // Going on along a rail keeps the chain.
  if (takingOff ? rail_ != 0 : stance != 0) return boost;
  if (power_ > 0.0f || comboLeft_ < 0.0f) comboLeft_ = std::max(comboLeft_, 1.5f);
  return boost;
}

}  // namespace ssx::games::ssx3
