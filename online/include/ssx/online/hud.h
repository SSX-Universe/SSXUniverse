#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/online/race.h"
#include "ssx/online/song.h"
#include "ssx/online/style.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ssx::online {

// What a race shows over the picture, in the look of the game that is played, whichever game the course is from. It reads it from the player's install and lays it out; the
// engine only draws what comes back, so that it needs to know nothing of any game's fonts or meters.

// The buttons of a controller that a display can have pictures of, by where they are.
enum class HudButton : u8 { South, East, West, North, LeftShoulder, RightShoulder, LeftTrigger, RightTrigger, DPad };

// A part of a picture somewhere on the screen, or a triangle (of a picture or plain) or a plain line.
struct HudQuad {
  enum class Shape : u8 { Picture, Triangle, Line };
  i32 picture = -1;  // of Hud::Pictures; -1 for a plain one
  Vec2 at, size;  // a size below 0 goes the other way from `at` and shows the picture mirrored
  Vec2 from, to{1, 1};  // which part of the picture, 0 to 1
  Color colour;
  i32 layer = 0;
  Shape shape = Shape::Picture;
  float angle = 0.0f;  // of a picture, turned about its middle, radians (towards +y)
  // Of a triangle or a line, in place of all the above but the layer: its corners or ends, and the colour at each. A triangle
  // of a picture has `colour` instead, and at each corner this place of the picture, 0 to 1.
  Vec2 points[3];
  Color colours[3];
  Vec2 uv[3];
  // The button that the picture shows, if it shows one: the player may have chosen to see another controller's.
  std::optional<HudButton> button = {};
};

// How somebody did, or does so far.
struct HudPlaced {
  std::string name;  // UTF-8
  bool me = false, here = true;  // whether they are still in the race
  std::optional<double> time;    // at the finish, in seconds
  u32 points = 0;                // so far, or at the finish
  bool out = false;              // didn't finish in time
  float left = 0.0f;             // metres to go
  bool watched = false;          // whether they are the one this player watches
  i32 rider = -1;                // their number among the race's riders (Riders::State), 0 for this machine's player
  bool player = false;           // one of several at this machine: `name` says which, and isn't a character's to shorten
};

// What a menu of the display's is told to do, and what was chosen on it.
enum class HudKey { Up, Down, Left, Right, Accept, Back };
// Lobby is back to where the event was set up, Leave all the way out of it.
enum class HudChoice { None, Again, Lobby, Leave };

struct HudView {
  float width = 640.0f;  // of the screen, in units of which it is 480 high; at least 640
  EventKind event = EventKind::Race;  // a slopestyle event goes by points
  RidePhase phase = RidePhase::Riding;
  bool starts = true;    // whether there is a countdown
  double clock = 0.0;    // seconds since the start, below zero before it; goes on after the finish
  double time = 0.0;     // the rider's, which stops at the finish
  double best = 0.0;     // and the best so far, 0 for none
  double toBeat = 0.0;   // in a time challenge the time to beat, the best's or a ghost's; 0 for none
  double LeftToBeat() const { return toBeat - (clock < 0.0 ? 0.0 : time); }  // below zero once it is missed
  // After the finish, somebody else still riding: the results wait. What is said below of the rider is then about that one,
  // while `phase` is still this player's.
  bool watching = false;
  bool looksOn = false;   // this player isn't in the race at all: there is no finish or result of theirs to show before that
  bool through = false;   // whether the one who is watched is at the finish by now
  std::string camera;     // and which of the game's cameras follows them (Riders::CameraName); UTF-8
  double endsIn = -1.0;  // seconds until the race is over for who is still in it, once somebody has finished; below zero before
  double limit = -1.0;   // how long the event lasts (Style::TimeLimit), below zero without a limit
  std::vector<float> checkpoints;  // those that give more time: how far down the course each is, in metres
  bool bestNow = false;  // whether this one beat an earlier one
  float distance = 0.0f, length = 0.0f;  // how far down the course they are, and how far that goes, in metres
  i32 lap = 0, laps = 0;                 // which round they are on, from 1, and how many there are; 0 on a course without
  float speed = 0.0f;                    // m/s
  bool metric = false;                   // whether the player wants to read it in km/h, else in mph
  float flakes = 0.0f;                   // how hard it snows where the eye is (CourseSnowfall::Thickness)
  i32 place = 1;                         // among everybody in the race, 1 for who is in front
  std::vector<float> others;             // how far down the course each of the others is, in metres; empty when riding alone
  std::shared_ptr<const RideDetails> details;  // what else there is to the rider, from the same game's style; may be null
  std::shared_ptr<const RideDetails> own;      // and to this machine's own player, whoever is watched; may be null
  std::shared_ptr<const SongPlaying> song;  // what can be heard of music, if anything
  std::string course;                    // its name; UTF-8
  // From this player's finish on, for a display that shows the results (in an event that goes by points all along):
  std::vector<HudPlaced> standings;  // of those who race against each other, the first first
  bool party = false;                // whether they are people, on machines of their own
  bool offersAgain = true;           // whether racing again is up to this player,
  bool canAgain = true;              // and possible now
  std::string status;                // what has to be waited for, if anything; UTF-8
  // Racing against a ghost: how far this player is behind it where they are, or ahead, in words such as "-1.2" for a time or
  // "+350" for points. Empty for none.
  std::string gap;
  bool ahead = false;
  std::optional<double> behind;  // the same in seconds, below zero for ahead, while racing a ghost's time
  std::vector<std::string> lines;        // what else to say, at the bottom; UTF-8
  // How much of the way somebody has behind them, 0 to 1.
  float Done(const HudPlaced& p) const { return p.time ? 1.0f : length > 0.0f && std::isfinite(p.left) ? std::clamp(1.0f - p.left / length, 0.0f, 1.0f) : 0.0f; }
};

class Hud {
public:
  virtual ~Hud() = default;
  virtual const std::vector<Image>& Pictures() const = 0;
  // What is chosen of its game's look options (Style::LookOptions): the keys of those that are on, and "key=choice" for those
  // that are a choice. Can change at any time.
  virtual void SetLook(std::span<const std::string> chosen) { (void)chosen; }
  // A race is about to begin, or begins again.
  virtual void Begin() {}
  // How things are after each step of the rider (Style::StepSeconds), for what moves on it.
  virtual void Step(const HudView&) {}
  // Adds what is to be drawn, what comes first furthest back.
  virtual void Draw(const HudView& view, std::vector<HudQuad>& out) const = 0;

  // Adds somebody's name in the display's own letters, `height` high and in white, for over their head: `at` is the middle of its
  // foot. False if it hasn't all the letters.
  virtual bool Name(std::string_view name, Vec2 at, float height, std::vector<HudQuad>& out) const { return (void)name, (void)at, (void)height, (void)out, false; }

  // Whether it shows the results after the finish, and asks there what to do next. If not, the engine does in its own plain way.
  virtual bool ShowsResults() const { return false; }
  virtual bool ResultsUp() const { return false; }
  // Whether it still shows how this player finished: until then their picture stays on them, or it would look like the finish of
  // whom they watch next.
  virtual bool FinishUp() const { return false; }  // and whether they are up now, after whatever comes before them
  virtual void Press(HudKey) {}  // for the next step
  virtual HudChoice TakeChoice() { return HudChoice::None; }
  // Adds what is to be heard of it since it was last asked, by numbers that only RideSounds::Play of the same game knows.
  virtual void TakeSounds(std::vector<i32>& out) { (void)out; }
};

}  // namespace ssx::online
