#pragma once

#include "ssx/audio/stage.h"
#include "ssx/online/race.h"
#include "ssx/online/song.h"
#include "ssx/online/style.h"

#include <memory>
#include <span>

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
};

// What a race sounds like in the game that is played: its effects, voices and music, with recordings from the player's
// install. The engine only gives it a stage to play them on, and knows nothing of what makes a sound, when, or how loud.
// What only this game knows about a rider comes in their RideDetails. The stage has to outlive it.
class RideSounds {
public:
  virtual ~RideSounds() = default;
  // A race is about to begin, or begins again: what still plays from the last one is its own to stop.
  virtual void Begin(audio::Stage& stage) = 0;
  virtual void Step(const SoundMoment& now, audio::Stage& stage) = 0;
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
  // After every step, a sixtieth of a second.
  virtual void Step(std::span<const LifeNoise> noises, const CameraView& ear, audio::Stage& stage) = 0;
  virtual void Pause(bool paused, audio::Stage& stage) = 0;
};

// Which way a place is from a camera, from straight ahead to the right, in radians, for audio::Stage.
float AzimuthFrom(const CameraView& ear, Vec3 place);

}  // namespace ssx::online
