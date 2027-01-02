#pragma once

// What SSX 3's own code (game/, copied from it) rides on: for a race, the parts of the game it asks for (a cSSXApp), with
// the online engine's course, its way down and the players' controllers behind them, and everybody who rides in it.
//
// The copies reach all of it through one pointer, so Enter has to be called before anything of theirs is, and they can only
// be used by one thread at a time.
#include "animations.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/ground.h"
#include "ssx/online/options.h"
#include "ssx/online/route.h"
#include "ssx/online/style.h"

#include "common.h"
#include "outside.h"
#include "ai/player.h"
#include "animation/animmodel.h"
#include "camera/camera.h"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ssx::online::ssx3 {

class CourseWorld;

inline constexpr float kMetres = 0.01f;  // in one of the game's units, a centimetre

inline game::t4Vector Four(online::Vec3 v, float w = 0.0f) { return {v.x, v.y, v.z, w}; }
inline online::Vec3 Three(const game::t4Vector& v) { return {v.x, v.y, v.z}; }

// One of those in a race.
struct StageRider {
  std::shared_ptr<const RiderMoves> moves;  // null for one without a figure
  online::Vec3 start, direction;
  online::MovedBy by = online::MovedBy::Player;
};

// What the others' machines have to know of a rider here beyond what shows (RiderState::doing).
struct Doing {
  int motion = 0, control = 0;
  bool blocks = false, punches = false, finished = false;
  float lean = 0.0f;  // -1 to 1
  // What glows and trails behind them goes by these.
  float boost = 0.0f;  // 0 to 1
  bool speedBoost = false, trickBoost = false;  // from what they picked up
  int uber = 0;        // eUberState
  float punch = 0.0f;  // how far a punch is wound up, 0 to 1
  bool punchesRight = false;
  u32 Pack() const {
    const int leans = lean > -1.0f && lean < 1.0f ? static_cast<int>(lean * 7.0f + 7.5f) : lean >= 1.0f ? 14 : 0;
    // Rounded up, so that a little is never none.
    const auto part = [](float v, float most) { return static_cast<u32>(std::ceil(std::clamp(v, 0.0f, 1.0f) * most)); };
    return static_cast<u32>((motion & 15) | (control & 31) << 4 | (blocks ? 512 : 0) | (punches ? 1024 : 0) | (finished ? 2048 : 0) | leans << 12) |
           part(boost, 15.0f) << 16 | (speedBoost ? 1u << 20 : 0) | (trickBoost ? 1u << 21 : 0) | static_cast<u32>(uber & 15) << 22 | part(punch, 7.0f) << 26 | (punchesRight ? 1u << 29 : 0);
  }
  static Doing Unpack(u32 from) {
    const auto on = [from](int bit) { return (from >> bit & 1) != 0; };
    return {static_cast<int>(from & 15), static_cast<int>(from >> 4 & 31), on(9), on(10), on(11), static_cast<float>(from >> 12 & 15) / 7.0f - 1.0f,
            static_cast<float>(from >> 16 & 15) / 15.0f, on(20), on(21), static_cast<int>(from >> 22 & 15), static_cast<float>(from >> 26 & 7) / 7.0f, on(29)};
  }
};

// What can be chosen about an event.
struct StageRules {
  online::EventKind kind = online::EventKind::Race;
  int abilities = 0;   // the level of all seven of a player's, 1 to 11; 0 for what computer riders have on that peak
  int difficulty = 1;  // how well computer riders do: 0 to 2
  game::tModifiers modifiers;
  bool mirrored = false;  // EventRules::mirrored
  u32 seed = 1;           // EventRules::seed
  bool collides = true, sharesCollectables = true;  // online::RidersCollide, SharesCollectables
  // Only the course is the game's: everybody is MovedBy::Elsewhere, ridden by another game's rules, and what the course does
  // to them is handed out (Stage::TakeGiven). The first is this machine's player. The race goes by the first input, and it is
  // looked at from where Stage::Look says.
  bool courseOnly = false;
  size_t players = 1;  // then: how many of them, from the first on, play at this window
};

// What somebody finds a thing to be that they ran into (Stage::Hit).
struct StageHit {
  bool there = true, rebounds = true;
  float mass = 0.0f;
};

class Stage {
public:
  static constexpr size_t kMostRiders = PORT_MAX_RIDERS;

  // `controls` is the install's INPUT.MAP, or empty for controls like it. The camera follows the first player, unless
  // nobody is `filmed`. At most kMostRiders.
  Stage(const online::Ground& ground, const online::CourseRoute& route, std::string_view courseId, std::span<const StageRider> riders, const std::string& controls, bool filmed = true, const StageRules& rules = {});
  // One rider alone.
  Stage(const online::Ground& ground, const online::CourseRoute& route, online::Vec3 start, online::Vec3 direction, bool filmed = true);
  ~Stage();
  Stage(const Stage&) = delete;
  Stage& operator=(const Stage&) = delete;

  void Enter() const;
  // Another layout of the controls, from a file like the first. One that can't be read changes nothing.
  void SetControls(const std::string& controls);
  // Streams the course's world in around `at` (metres), for a check that puts a rider anywhere on it.
  void SetOff(size_t rider, Vec3 place, Vec3 direction);  // Riders::SetOff
  void Correct(size_t rider, const online::Correction& to);  // Riders::Correct
  void TakeOver(size_t rider, const online::TakenOver& from);  // Riders::TakeOver
  void StreamIn(Vec3 at, float times = 1.0f);  // so many times as far as the game does before a race
  void Step(std::span<const online::RideInput> inputs);
  // A rider whom another machine moves: where they are now, or null for nowhere.
  void Place(size_t rider, const online::RiderState* state);
  // On another game's course: who says what its things do (course_life.h), and what that gives a rider here.
  void Meet(online::CourseLife* life);
  void Take(const online::LifeGift& gift) { gifts_.push_back(gift); }
  // With StageRules::courseOnly:
  void Look(const online::CameraView& from, float renderDistance, size_t view = 0);
  void Is(size_t rider, bool computer, bool here);
  void Body(size_t rider, std::span<const online::Placement> bones);  // after Place: where their body is, whoever's it is
  // `mesh` of the thing `id` was run into (metres, and metres a second).
  StageHit Hit(size_t rider, u32 id, int mesh, Vec3 place, Vec3 normal, Vec3 velocity);
  std::vector<game::cRider::tGiven> TakeGiven() { return std::exchange(given_, {}); }
  const CourseWorld& World() const;
  // Each player of this machine has a view, in the order of the riders.
  void Watch(size_t rider, size_t view = 0);  // whom the camera follows
  void NextCamera(size_t view = 0);           // from how far away it follows whom Watch chose
  const char* CameraName(size_t view = 0) const;
  online::Riders::Motors Rumble(size_t view = 0) const;  // of the player's controller
  // One of them punched a rider of this machine. Nothing happens if it can't have.
  void Punched(size_t by, size_t rider, float strength, online::Vec3 direction);

  size_t Count() const { return riders_.size(); }
  game::cPlayer& Rider(size_t i = 0) const { return *riders_[i].rider; }
  // The view that a rider has, or null.
  game::cCamera* CameraOf(size_t i) const { return Rider(i).getViewIndex() >= 0 ? Camera(static_cast<size_t>(Rider(i).getViewIndex())) : nullptr; }
  // What a rider threw up in the last step: nothing while nobody looks.
  const game::tRiderEffects& Effects(size_t i) const { return app_->Effects[i]; }
  // What the game plays (be/belibrary.h).
  int GameMode() const { return mode_; }
  bool Knockdown() const { return rules_.kind == online::EventKind::Knockdown; }
  int GameEvent() const { return event_; }
  // What the race display goes by: down a whole peak with others, the game's rival races (its peak events are alone, and
  // show no places).
  int ShownEvent() const;
  int PeakEvent() const;   // which of the six down a whole peak, races first; -1 for any other
  size_t Views() const { return views_.size(); }
  game::cCamera* Camera(size_t view = 0) const { return view < views_.size() ? views_[view].camera.get() : nullptr; }
  game::cSSXApp& App() const { return *app_; }
  const online::ThingsNow& Things() const;
  // The course as the game draws it (course_picture.h), once its world is loaded; null for another game's course.
  online::CoursePicture* Picture(rhi::Device& device);
  // Whether the course is the game's own, which the game draws with the riders' board trails in it (Picture).
  bool DrawsCourse() const;

private:
  struct Set;
  struct Riding {
    int setsOffIn = -1;  // the mountain's location it was sent to last (SetOff)
    std::unique_ptr<game::cPlayer> rider;
    std::vector<std::vector<game::tMdfBone>> bones;  // what the model is made of, which it keeps to
    std::vector<std::vector<int>> shapes;
    StageRider setup;
    float size = 1.0f;
    float shake = 0.0f, shakes = 0.0f;  // what another game's course does to their camera: how much, and for how long yet (s)
    bool began = false;
    bool there = false;  // for one whom another machine moves
    bool seen = false;   // and whether where their bones are is known
    // For a computer rider: how fast they have been getting on (cm/s), and where on the way they are while carried.
    float pace = 1600.0f;
    struct Carried {
      size_t way;   // of the course's ways
      float along;  // metres
      float until = 0.0f;  // and how much further at least
    };
    std::optional<Carried> carried;
    game::t4Vector stoodAt{};  // where they were last seen getting on, and for how many steps they haven't since
    int stood = 0;
    game::t4Vector snowUp{0.0f, 0.0f, 1.0f, 0.0f};  // for one whom another machine moves: the way the snow under them faces
    float flown = 0.0f, flight = 0.0f;  // and for how long they have been in the air (s), and will be in all, 0 for not known
  };
  void Add(const StageRider& setup, bool filmed);
  void Make(size_t index, const StageRider& setup, int view);  // riders_[index] anew; view: below 0 for none of their own
  std::vector<Riding> before_;  // as whom those who were taken over rode until then: something of the game's may still look at them
  struct View {
    std::unique_ptr<game::cCamera> camera;
    size_t rider = 0;               // whose it is
    std::optional<size_t> watched;  // who is looked at, once Watch was asked for: the world follows them (CourseWorld::Follow)
    online::CameraView eye;         // with StageRules::courseOnly
    std::optional<game::t4Vector> was;  // where the rider was a step ago (cm)
    std::optional<size_t> followed;     // Followed(), as of the last step
    int part = -1, since = 0;           // the part of the mountain (eBESectionID) under that one, and how many steps ago it was seen
  };
  std::vector<View> views_;
  void PointCameras();
  // Who is followed instead of this machine's only player: whoever is watched, or, where another game rides, is next to the
  // camera. All that goes by where the game's own player is (its colours and weather, the music, which parts of the mountain
  // are there) goes by them then, but never anything that reaches a ride.
  std::optional<size_t> Followed() const;
  void GoWith();  // what of that is found out once a step is done
  StageRules rules_;
  int mode_ = game::kGAMEMODE_RACE, event_ = game::kGAMEEVENT_RACE;
  void NewStep();
  void MeetThings(game::cPlayer& rider);
  void StandOnGround(Riding& me);
  void Fly(Riding& me, const online::RiderState& state);
  void Follow();
  void ThrowUp();
  void StartOnTheCourse(game::cRider& rider, const game::t4Vector& place, const game::t4Vector& way);
  void Carry(size_t rider);
  void Give(const online::LifeGift& gift);
  std::unique_ptr<Set> set_;
  game::cSSXApp* app_;
  std::shared_ptr<const RiderMoves> moves_;  // whose animations everybody's come from: they are the same for all
  std::vector<Riding> riders_;
  bool waited_ = false;  // somebody waited for the start (CourseWorld::Work)
  std::vector<online::LifeGift> gifts_;  // for the next step
  std::vector<game::cRider::tGiven> given_;
  struct Met {
    size_t rider;
    u32 id;
  };
  std::vector<Met> met_;  // what was hit since the last step
  std::vector<int> route_;  // the locations of a peak event (LocationsOf)
  bool begun_ = false;
  int sinceBack_ = 0;  // steps, that it is still to be taken for just put back at the start
  bool told_ = false;  // the last step's Heard and Blows are still there
  int section_ = -1;   // of the world, that the first rider is on, as the sounds know it
  std::unique_ptr<online::CoursePicture> picture_;  // goes before the world it draws
};

// Which of the game's courses it is (eBELocationID), as the game's code knows it.
game::eBELocationID LocationOf(std::string_view courseId);
bool HasGate(game::eBELocationID at);  // CourseRoute::gate
// The level of ability that riders have on the peak of that place, as cComputer::setAttributeLevels has it.
int AbilityOnPeak(game::eBELocationID location);

}  // namespace ssx::online::ssx3
