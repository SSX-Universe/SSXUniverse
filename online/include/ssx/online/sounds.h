#pragma once

#include "ssx/audio/stage.h"
#include "ssx/online/race.h"
#include "ssx/online/song.h"
#include "ssx/online/style.h"

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace ssx::online {

// How a race was just after a step of it.
struct SoundMoment {
  const RiderState& rider;
  const CameraView& ear;  // what hears it: where the picture is seen from
  RidePhase phase = RidePhase::Riding;
  bool starts = true;     // whether there is a countdown
  double clock = 0.0;     // seconds since the start, below zero before it; goes on after the finish
  float step = 0.0f;      // seconds
  EventKind event = EventKind::Race;
  i32 place = 0;          // this rider's in the standings once they are finished, from 1; 0 before, or when nobody else rides
  // Everybody else in the race, in the same order at every step; null for who isn't there just now.
  std::span<const RiderState* const> others = {};
  // The further players at this window, who are the first of `others` (RideSounds::SetPlayers).
  struct Player {
    CameraView ear;
    RidePhase phase = RidePhase::Riding;
    i32 place = 0;     // as `place`
    i32 standing = 1;  // in the standings now, from 1
    float done = 0.0f;  // as `done`
  };
  std::span<const Player> players = {};
  // Whether their parts of the window are left and right (the odd ones of them, from 0, on the right) and not one above the other.
  bool leftAndRight = false;
  i32 standing = 1;  // this rider's now
  float done = 0.0f;  // how much of the way this rider has behind them, 0 to 1
  // Somebody of the other game who talks over the race, an announcer or a DJ, is speaking or just about to (`Talks` of the one, for
  // the other): whoever does here waits, so that there is never more than one of them.
  bool talkedOver = false;
  // Who this machine's only player looks at instead of themself, once through or only here to watch: what follows a race, above all its
  // music, follows that one. Without a value it is the player.
  struct Watched {
    size_t other = 0;     // in `others`
    bool rides = false;   // and hasn't finished yet
    i32 standing = 1;     // in the standings now, from 1
  };
  std::optional<Watched> watched = {};
};

// Something a rider from another game has to say, which their own game has the words for (RiderVoices).
struct Remark {
  enum class Kind : u8 {
    Hurt,      // a cry
    Spun,      // somebody ran into them so that they turn
    Hits,      // they hit `other`
    IsHit,     // `other` hit them
    Passes,    // they go by `other`
    IsPassed,  // `other` goes by them
    LongJump,
    Glad,
    Thrilled,
    Sorry,
  };
  Kind kind = Kind::Hurt;
  size_t rider = 0, other = 0;  // by their numbers in the race, this machine's own 0; the same twice for nobody
};

// The voices of a game's riders in a race by another game's rules. Those say who speaks and when (RideSounds::TakeRemarks);
// what is said is this one's.
class RiderVoices {
public:
  virtual ~RiderVoices() = default;
  virtual bool Speaks(size_t rider) const = 0;  // whether somebody has a voice from here
  // After RideSounds::Begin.
  virtual void Begin(audio::Stage& stage) = 0;
  // After every step; of the remarks, those of riders without a voice from here are passed over.
  virtual void Step(std::span<const Remark> remarks, const SoundMoment& now, audio::Stage& stage) = 0;
  virtual bool Talks() const { return false; }  // SoundMoment::talkedOver
  virtual void Pause(bool paused, audio::Stage& stage) = 0;
};

// What a race sounds like in the game that is played: its effects, voices and music, with recordings from the player's
// install. The engine only gives it a stage to play them on, and knows nothing of what makes a sound, when, or how loud.
// What only this game knows about a rider comes in their RideDetails. The stage has to outlive it.
class RideSounds {
public:
  virtual ~RideSounds() = default;
  // How many play at this window, told before the first race: with several there is one mix of all they hear, as the games
  // have it with a split screen, with each one's own board and voice, everybody else from the nearest camera, and one music.
  virtual void SetPlayers(size_t players) { (void)players; }
  // What the player chose of the game's look options, as Hud::SetLook has it: some are of sounds.
  virtual void SetLook(std::span<const std::string> chosen) { (void)chosen; }
  // A race is about to begin, or begins again: what still plays from the last one is its own to stop.
  virtual void Begin(audio::Stage& stage) = 0;
  virtual void Step(const SoundMoment& now, audio::Stage& stage) = 0;
  // Which riders, by their numbers in the race, have a voice from their own game (RiderVoices). A game without one for them
  // hands out what they would say.
  virtual void SetVoiced(std::vector<bool> riders) { (void)riders; }
  virtual std::vector<Remark> TakeRemarks() { return {}; }  // since it was last asked
  // Whether it has an announcer for this course. The course's own game sends one otherwise (Content::LoadVoices).
  virtual bool Announces() const { return true; }
  virtual bool Talks() const { return false; }  // SoundMoment::talkedOver
  // A sound of the display's menus (Hud::TakeSounds).
  virtual void Play(i32 sound, audio::Stage& stage) { (void)sound, (void)stage; }
  // The race stands still from here on, or goes on: no steps come in between.
  virtual void Pause(bool paused, audio::Stage& stage) { (void)paused, (void)stage; }
  // The music that plays; null for none, or none to speak of.
  virtual std::shared_ptr<const SongPlaying> Playing() const { return nullptr; }
};

// What a course sounds like where it is ridden by another game's rules: its own game's part of it, its surroundings and what
// its things do (CourseLife::TakeNoises), beside what the played game's RideSounds make of the riders.
class CourseSounds {
public:
  virtual ~CourseSounds() = default;
  // After RideSounds::Begin.
  virtual void Begin(audio::Stage& stage) = 0;
  // After every step, a sixtieth of a second. Each of the players here has an ear, always in the same order: what is heard
  // of a place is as the nearest of them hears it.
  virtual void Step(std::span<const LifeNoise> noises, std::span<const CameraView> ears, audio::Stage& stage) = 0;
  virtual void Pause(bool paused, audio::Stage& stage) = 0;
  // A sound that the course's own map asks for (CourseMap::TakeSounds), also while paused.
  virtual void Play(i32, audio::Stage&) {}
};

// Which way a place is from a camera, from straight ahead to the right, in radians, for audio::Stage.
float AzimuthFrom(const CameraView& ear, Vec3 place);

}  // namespace ssx::online
