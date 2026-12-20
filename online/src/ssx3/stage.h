#pragma once

// What SSX 3's own code (game/, copied from it) rides on: for each rider, the parts of the game it asks for (a cSSXApp), with
// the online engine's course, its way down and the player's controller behind them.
//
// The copies reach all of it through one pointer, so Enter has to be called before anything of theirs is, and they can only
// be used by one thread at a time.
#include "animations.h"
#include "ssx/online/ground.h"
#include "ssx/online/route.h"
#include "ssx/online/style.h"

#include "common.h"
#include "outside.h"
#include "ai/player.h"
#include "animation/animmodel.h"
#include "camera/camera.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::online::ssx3 {

inline constexpr float kMetres = 0.01f;  // in one of the game's units, a centimetre

inline game::t4Vector Four(online::Vec3 v, float w = 0.0f) { return {v.x, v.y, v.z, w}; }
inline online::Vec3 Three(const game::t4Vector& v) { return {v.x, v.y, v.z}; }

class Stage {
public:
  // `controls` is the install's INPUT.MAP, or empty for controls like it. A rider that isn't `filmed` has no camera.
  Stage(const online::Ground& ground, const online::CourseRoute& route, std::shared_ptr<const RiderMoves> moves, const std::string& controls, online::Vec3 start,
        online::Vec3 direction, bool filmed = true);
  ~Stage();
  Stage(const Stage&) = delete;
  Stage& operator=(const Stage&) = delete;

  void Enter() const;
  void Step(const online::RideInput& input);

  game::cPlayer& Rider() const { return *rider_; }
  game::cCamera* Camera() const { return camera_.get(); }
  game::cSSXApp& App() const { return *app_; }

private:
  struct Set;
  void Follow();
  void StartOnTheCourse();
  std::unique_ptr<Set> set_;
  game::cSSXApp* app_;
  std::shared_ptr<const RiderMoves> moves_;
  std::unique_ptr<game::cPlayer> rider_;
  std::unique_ptr<game::cCamera> camera_;
  std::vector<std::vector<game::tMdfBone>> bones_;  // what the model is made of, which it keeps to
  std::vector<std::vector<int>> shapes_;
  online::Vec3 start_, direction_;
  bool began_ = false;
};

}  // namespace ssx::online::ssx3
