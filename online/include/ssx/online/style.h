#pragma once

#include "ssx/core/image.h"
#include "ssx/online/course_effects.h"
#include "ssx/online/course_life.h"
#include "ssx/online/course_picture.h"
#include "ssx/online/figure.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/ground.h"
#include "ssx/online/options.h"
#include "ssx/online/placement.h"
#include "ssx/online/race.h"
#include "ssx/online/rider_flight.h"
#include "ssx/online/route.h"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online {

// A controller's buttons, by where they are. A keyboard stands in for one.
enum class PadButton : u8 { South, East, West, North, LeftShoulder, RightShoulder, Up, Down, Left, Right, Back, LeftStick, RightStick, Count };

// How a player holds their controller. Only the style of play knows what any of it means: there is no button for jumping
// here, as the games don't agree on one, nor on what there is to do at all.
struct RideInput {
  Vec2 left, right;                          // the sticks: -1 to 1, right and up
  float leftTrigger = 0.0f, rightTrigger = 0.0f;  // 0 to 1
  u32 buttons = 0;                           // a bit for each PadButton
  RidePhase phase = RidePhase::Riding;
  float waits = 0.0f;                        // seconds until the start, while they wait

  bool Down(PadButton b) const { return (buttons >> static_cast<u32>(b) & 1) != 0; }
  void Press(PadButton b) { buttons |= 1u << static_cast<u32>(b); }
};

// What a game keeps about a rider besides, such as their points or a boost meter: only that game's own style and HUD look
// into it.
class RideDetails {
public:
  virtual ~RideDetails() = default;
  virtual const char* GameId() const = 0;
};

// How a rider lights up.
struct RiderGlow {
  bool whole = false, underfoot = false;  // all of them, or what they stand on, is light on top of what is behind it
  Vec3 from{0, 0, 1}, light;              // and more light on them, from one way (unit length)
};

// How a rider is right now: what it takes to draw them, and the few things true in any game.
struct RiderState {
  std::vector<float> shapes;     // how much of each of their figure's shapes
  std::vector<Placement> bones;  // of their figure; none if they have none, and then something plain stands on the board
  Placement board;       // x its right side, y its front, z up off it
  Vec3 velocity;         // m/s
  bool inAir = false;
  bool fallen = false;  // they lie there, or tumble; only known where they are moved
  bool gettingUp = false;  // after that; known like it
  bool onRail = false;
  RiderFlight flight;
  float sun = 1.0f;      // how much of the sun gets to them, 0 to 1
  float inside = 0.0f;   // how far they are in a tunnel or the like, 0 to 1, where neither sky nor snow gets in
  u32 points = 0;       // for tricks, which every SSX game gives
  u32 doing = 0;         // in their own game's numbers, what others who ride by the same game have to know: whether they duck, say
  // What there is to hear of them, in their own game's terms: another machine's riders make the same sounds of it. At most
  // kMostHeard bytes. As word of it may get lost, it says again what sounded lately.
  std::vector<u8> heard;
  static constexpr size_t kMostHeard = 255;
  // What their game's race display shows of them, in its own terms, for who watches them from another machine. At most
  // kMostDisplay bytes. A party only sends it once somebody is through, as nobody watches before.
  std::vector<u8> display;
  static constexpr size_t kMostDisplay = 400;
  std::shared_ptr<const RiderSpray> spray;  // what they throw up; null for nothing
  RiderGlow glow;
  // How strong the shadow of what they stand on is beside their own, 0 to 1. Not said: whole in the air, and none on the ground.
  std::optional<float> boardShadow;
  float fade = 0.0f;     // how much of the picture has gone to Style::FadeColour, 0 to 1: they are being put back on the course
  float seen = 1.0f;     // and how solid they are themselves meanwhile, 0 for not there at all
  std::shared_ptr<const RideDetails> details;  // may be null
  CameraView camera;
};

// Who moves a rider: a player at this machine, this machine itself, or another machine, which says where they are.
enum class MovedBy : u8 { Player, Computer, Elsewhere };

struct RiderSetup {
  std::shared_ptr<const Moves> moves;  // their character's, or null for a rider without a figure
  Vec3 start, direction;
  MovedBy by = MovedBy::Player;
};

// What a rider of this machine did to one of another's, such as a punch, for that machine to let them feel. What it was is
// their game's to say and to read.
struct Blow {
  size_t from = 0, to = 0;  // which riders
  std::vector<u8> what;
};

// From where a rider is to where an earlier run of theirs was at that moment: how far, turned about which way and by how much,
// and how fast they went then.
struct Correction {
  Vec3 by;                // m
  Vec3 axis{0, 0, 1};
  float turn = 0.0f;      // radians about it
  Vec3 velocity;          // m/s
  bool inAir = false, fallen = false, onRail = false;  // as they were
  bool far = false;       // put somewhere else rather than moved there
};
Correction CorrectionTo(const RiderState& is, const RiderState& was);

// Everybody who rides in a race, as one machine has them: they can touch each other, as far as their game lets them. Moves
// in steps of a fixed length, so that the same input always gives the same ride.
class Riders {
public:
  // The slow, strong motor of a controller and the quick, light one: 0 still to 1.
  struct Motors {
    float low = 0.0f, high = 0.0f;
    bool operator==(const Motors&) const = default;
  };
  virtual ~Riders() = default;
  virtual size_t Count() const = 0;
  // One input for each rider. A computer rider's and one's who is elsewhere hold nothing, but the phase is everybody's own.
  virtual void Step(std::span<const RideInput> inputs) = 0;
  virtual const RiderState& State(size_t rider) const = 0;
  // Where somebody is whom another machine moves, before each step; null while nothing is known of them or they are gone.
  virtual void Place(size_t rider, const RiderState* state) { (void)rider, (void)state; }
  // Before a step: a rider of this machine goes on from where an earlier run of theirs was. For a run from before the riding
  // changed, which its input alone doesn't give again: what they do stays the input's, and where they are is the run's.
  virtual void Correct(size_t rider, const Correction& to) { (void)rider, (void)to; }
  // Of the calls that are about one player of this machine, `player` is the rider that is theirs; several can be, as many as
  // Style::Players says. Each has a camera, which is in their own RiderState::camera.
  // Whom that player's camera shows from now on: themself, or another to watch them.
  virtual void Watch(size_t rider, size_t player) { (void)rider, (void)player; }
  // Another of the game's ways to look at whom Watch chose, if it has several: each time the next, and after the last the
  // first again.
  virtual void NextCamera(size_t player) { (void)player; }
  // What to call the one it is now, for the player; empty where the game has only one.
  virtual std::string CameraName(size_t player) const {
    (void)player;
    return {};
  }
  // How what this machine's players hold is understood, for a game with more than one way of that: by the id its own settings
  // have for it. One that it doesn't know, or an empty one, is how it is at first. At any time.
  virtual void SetControlLayout(std::string_view layout) { (void)layout; }
  // How many times as far as the game's own camera sees, 1 or more. Changes nothing about the ride.
  virtual void SetRenderDistance(float times) { (void)times; }
  // How much of the picture shown before is still in the one after it, 60 of them a second, 0 to 1: some games blur what a
  // player sees this way for a moment. Only for a single view.
  virtual float LastPicture() const { return 0.0f; }
  // Which of their character's figures the game draws somebody with who is at `place`, as seen from `view`: 0 for the
  // finest, 1 on for Character::simpler.
  virtual size_t Detail(Vec3 place, const CameraView& view) const {
    (void)place, (void)view;
    return 0;
  }
  // The blows of the last step for other machines to hear of, and one from there.
  virtual std::vector<Blow> TakeBlows() { return {}; }
  virtual void Receive(const Blow& blow) { (void)blow; }
  // On another game's course: who says what its things do as these riders run into them (CourseLife::Met), or null. It has to
  // outlive them, or be taken back.
  virtual void Meet(CourseLife* life) { (void)life; }
  // What such a course gives one of this machine's riders, or does to them, between two steps.
  virtual void Take(const LifeGift& gift) { (void)gift; }
  // Has one of this machine's riders put at `place` on the course, facing `direction`, the way the game puts back who is lost:
  // in a freeride, whoever has got to the end, or has picked a place on the course's map. It may take some steps, and they ride
  // on from there.
  virtual void SetOff(size_t rider, Vec3 place, Vec3 direction) { (void)rider, (void)place, (void)direction; }
  // How that player's controller shakes after the last step.
  virtual Motors Rumble(size_t player) const {
    (void)player;
    return {};
  }
  // How the course's things are after the last step.
  virtual const ThingsNow& Things() const {
    static const ThingsNow kNone;
    return kNone;
  }
  // The course as the riders' game draws it, where that game has it (course_picture.h); null where the engine draws it.
  // Lives as long as the riders.
  virtual CoursePicture* Picture(rhi::Device& device) {
    (void)device;
    return nullptr;
  }
};

// Somebody who rides alone.
class Rider {
public:
  explicit Rider(std::unique_ptr<Riders> all) : all_(std::move(all)) {}
  void Step(const RideInput& input) { all_->Step({&input, 1}); }
  const RiderState& State() const { return all_->State(0); }

private:
  std::unique_ptr<Riders> all_;
};

struct Course;
class Hud;
class RideSounds;

// How a game plays: its controls, riding, tricks, scoring, camera, HUD and sounds. One implementation per game, in
// online/src/<title>/, and none of them is the usual one: what a game doesn't say here, it doesn't have. A style sees a
// course only through this engine's types, as the course may be another game's.
class Style {
public:
  virtual ~Style() = default;
  virtual const char* GameId() const = 0;
  virtual double StepSeconds() const = 0;
  // How long riders wait at the start of a race before they may go.
  virtual double StartSeconds() const = 0;
  // How long an event on a course may last, in seconds from the start, if the game has a limit: who hasn't finished by then
  // is out, and its display can count down. The same on every machine, so it isn't sent.
  virtual std::optional<double> TimeLimit(std::string_view courseId, const EventRules& rules) const {
    (void)courseId, (void)rules;
    return std::nullopt;
  }
  // Whether a computer rider who is the first at a checkpoint has its seconds, too, or only players (Checkpoints).
  virtual bool ComputersTakeCheckpoints() const { return true; }
  // What players can choose about its events. The menus ask before a game's files are known.
  virtual std::vector<EventOption> Options() const { return {}; }
  // How many players of one machine can ride in it, each with a camera of their own.
  virtual size_t Players() const { return 1; }
  // Whether its riders see to what this game's own courses do by themselves, so that nobody else has to: what stands on them,
  // what is given there and what is heard. If not, the course's details do it, as on another game's (CourseDetails::NewLife).
  virtual bool RunsOwnCourses() const { return true; }
  // How this game takes in a course of another game, right after it was read and before anybody rides or sees it: which of its
  // own things it puts in place of what such a course can't bring, like the snow that falls, and what it makes of
  // the ground's kinds. The course stays its own game's in everything else. Every machine must get the same from it.
  virtual void AdaptCourse(Course& course) const { (void)course; }
  // The same for a character of another game, who needs moves of this one. False (with `error`) if they can't ride here.
  virtual bool AdaptCharacter(Character& character, std::string* error) const {
    (void)character;
    if (error) *error = "they can't ride by another game's rules yet";
    return false;
  }
  // Moves of another game are for a style to leave alone. `ground` and `route` must outlive the riders. `courseId` is there
  // for what a game has to say about one of its own courses. The first player is who the camera follows.
  virtual std::unique_ptr<Riders> NewRiders(const Ground& ground, const CourseRoute& route, std::string_view courseId, std::span<const RiderSetup> riders,
                                             const EventRules& rules) const = 0;
  std::unique_ptr<Rider> NewRider(const Ground& ground, const CourseRoute& route, std::shared_ptr<const Moves> moves, Vec3 start, Vec3 direction) const;
  // What its races show over the picture. Null (with `error`) if it can't be read; races then show something plain.
  virtual std::unique_ptr<Hud> LoadHud(std::string* error) const = 0;
  // What the picture fades to while a rider is put back on the course (RiderState::fade), and whether the race display does too.
  struct Fade {
    Vec3 colour{1, 1, 1};
    bool overHud = false;
  };
  virtual Fade FadesTo() const { return {}; }
  // What players can choose about its look on their own machine, whoever they play with: what is chosen is told
  // to its display (Hud::SetLook). Asked before the game's files are known, as Options is.
  virtual std::vector<LookOption> LookOptions() const { return {}; }
  // What there is to do, and the inputs that do it, but for the menu, which is always Start's and Escape's. What isn't in here
  // can't be done with a keyboard. Asked before the game's files are known, as Options is.
  virtual std::vector<Control> Controls() const { return {}; }
  // The pictures of what its riders throw up (RiderSpray).
  virtual std::vector<Image> LoadPictures() const { return {}; }
  // What a race sounds like, with the character's own voice: content ids, which may be another game's, and the course's
  // details (Course::details, which may be null or another game's), for what the course itself sounds like. Null (with
  // `error`) if it can't be read; races are then silent.
  virtual std::unique_ptr<RideSounds> LoadSounds(std::string_view courseId, std::string_view characterId, const CourseDetails* details,
                                                 std::string* error) const = 0;
  // Holds the controller as it takes to do something the game has a word for, such as "jump" (scripted test runs). False
  // if it knows no such word.
  virtual bool Do(std::string_view what, RideInput& input) const = 0;
};

// Between two states, for a picture taken between two steps.
RiderState Between(const RiderState& from, const RiderState& to, float part);

// Whether a camera at `eye` is so close to them, or in them, that the picture would show little else. Riders often start one
// behind another, where one's camera is.
bool FillsTheView(const RiderState& rider, Vec3 eye);

}  // namespace ssx::online
