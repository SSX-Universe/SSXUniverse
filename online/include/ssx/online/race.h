#pragma once

#include "ssx/online/route.h"

namespace ssx::online {

// What riders may do: wait at the start, ride, or come to a stop past the finish.
enum class RidePhase : u8 { Waiting, Riding, Finished };

// The laps after the one that somebody is on who has `left` metres to go (Race::Left).
i32 LapsAfter(const CourseRoute::Laps& laps, float left);

// One rider's race against the clock: from a countdown to the finish line, in steps of a fixed length.
class Race {
public:
  // `route` must outlive it.
  Race(const CourseRoute& route, double stepSeconds) : way_(route.ways), laps_(route.laps), step_(stepSeconds) {}
  void Start(Vec3 at, Vec3 direction, double countdown);
  // After Start: they are already on their way, `at` there with `left` metres to go (Left), at that time of the race.
  void GoOn(Vec3 at, Vec3 direction, double clock, float left);
  // `through`: the rider's own game has them over the line (RiderState::through). It may take a slightly other place of them, and
  // whoever is slow is stopped there just before the end of the way, so that holds if they don't get to it in the next second.
  void Step(Vec3 at, Vec3 velocity, bool through = false);
  void Stop();  // out of time before the finish: done, without a time

  RidePhase Phase() const { return finished_ ? RidePhase::Finished : time_ < 0.0 ? RidePhase::Waiting : RidePhase::Riding; }
  double Countdown() const { return time_ < 0.0 ? -time_ : 0.0; }  // seconds until the start
  double Time() const { return finished_ ? finishedAt_ : time_ > 0.0 ? time_ : 0.0; }
  double Clock() const { return time_; }                            // goes on after the finish
  bool Out() const { return out_; }
  float Left() const { return finished_ && !out_ ? 0.0f : least_; }  // metres to the finish, from the furthest they have come
  float Whole() const { return whole_; }                            // how far it is from the start to there
  float Done() const;                                               // 0 at the start to 1 at the finish

private:
  float WholeLeft() const;
  RouteFollower way_;
  CourseRoute::Laps laps_;
  i32 lapsLeft_ = 0;
  float nearest_ = 0.0f;  // to the end of the way, on this lap
  double step_;
  double time_ = 0.0, finishedAt_ = 0.0;
  double throughAt_ = -1.0;  // since when `through` is so; -1: it isn't
  float whole_ = 0.0f, least_ = 0.0f;
  u32 steps_ = 0;
  bool finished_ = false, out_ = false;
};

// The checkpoints on a way down in an event against the clock (RouteMark::Kind::Checkpoint): whoever is the first of all at
// one has its seconds for everybody. It goes by how far each has to go alone, so that every machine comes to the same.
class Checkpoints {
public:
  struct Place {
    float left = 0.0f, seconds = 0.0f;  // metres to the finish, with the laps still to go
  };
  Checkpoints() = default;
  Checkpoints(const CourseRoute& route, float whole);  // `whole`: Race::Whole
  // Somebody has `left` metres to go (Race::Left): the seconds that this brings, 0 for none.
  float Pass(float left);
  const std::vector<Place>& Places() const { return places_; }  // the first of them first

private:
  std::vector<Place> places_;
  size_t next_ = 0;
};

// How far a rider still has to go, for a picture of it: where they are said to be comes in jumps (word of another machine's
// riders a few times a second, and late; the way down measured from the next piece of it on), and this goes on at the
// rider's own speed instead, easing towards what is said.
class ShownLeft {
public:
  void Start(float left) { left_ = left; }
  void Step(float said, float speed, float seconds);
  float Left() const { return left_; }

private:
  float left_ = 0.0f;
};

}  // namespace ssx::online
