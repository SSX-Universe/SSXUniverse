#pragma once

#include "ssx/core/log.h"
#include "ssx/platform/time.h"

#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <utility>

namespace ssx::app {

// Where the time of an SSX Online race's frames goes, for the log: every few seconds the usual frame, and the longest.
class FrameTimes {
public:
  enum Part : size_t { Race, Waiting, Preparing, Drawing, Limit, Rest, Count };
  static constexpr std::array<const char*, Count> kNames{"The race", "Waiting for the graphics card", "Preparing the picture", "Drawing it", "Waiting for the frame rate", "Everything else"};
  const std::array<double, Count>& Last() const { return ended_; }  // the last picture's, in seconds

  // What has passed since the last call was spent on `part`.
  void Spent(Part part) {
    const double now = platform::NowSeconds();
    if (last_ > 0.0) frame_[part] += now - last_;
    last_ = now;
  }
  // Not in a race: what passes now isn't a frame's.
  void Pause() {
    last_ = since_ = 0.0;
    said_ = 0;
    frame_ = {};
  }
  void EndFrame() {
    constexpr double kEvery = 5.0;  // seconds
    Spent(Rest);
    ++frames_;
    for (size_t i = 0; i < Count; ++i) all_[i] += frame_[i];
    if (Sum(frame_) > Sum(longest_)) longest_ = frame_;
    // Those that are felt, one by one, as testers see them mostly as a race begins.
    since_ += Sum(frame_);
    constexpr double kFelt = 0.03;  // seconds
    constexpr int kMostSaid = 6;    // every few seconds
    if (Sum(frame_) > kFelt && ++said_ <= kMostSaid) log::Debug("SSX Online: a slow picture {:.1f} s after it came up: {}", since_, Text(frame_));
    ended_ = std::exchange(frame_, {});
    const double seconds = Sum(all_);
    if (seconds < kEvery) return;
    for (double& t : all_) t /= frames_;
    log::Debug("SSX Online: {:.0f} frames a second; one takes {}; the longest {}", frames_ / seconds, Text(all_), Text(longest_));
    all_ = longest_ = {};
    frames_ = 0;
    said_ = 0;
  }

private:
  using Times = std::array<double, Count>;
  static double Sum(const Times& t) {
    double sum = 0.0;
    for (const double part : t) sum += part;
    return sum;
  }
  static std::string Text(const Times& t) {
    return std::format("{:.2f} ms (race {:.2f}, waiting for the graphics card {:.2f}, preparing {:.2f}, drawing {:.2f}, for the frame rate {:.2f}, rest {:.2f})", Sum(t) * 1000.0,
                       t[Race] * 1000.0, t[Waiting] * 1000.0, t[Preparing] * 1000.0, t[Drawing] * 1000.0, t[Limit] * 1000.0, t[Rest] * 1000.0);
  }

  double last_ = 0.0, since_ = 0.0;  // since the last pause
  int said_ = 0;
  Times frame_{}, ended_{}, all_{}, longest_{};
  double frames_ = 0.0;
};

// Which part of the launcher held a running game's picture up, for the log: each one that takes much longer than the rest
// do. What the game itself was slow at it says in its own words.
// Says in the log when something the menus wait for takes long enough to be seen as a hitch. Put one around it.
class MenuStep {
public:
  explicit MenuStep(const char* what) : what_(what) {}
  MenuStep(const MenuStep&) = delete;
  MenuStep& operator=(const MenuStep&) = delete;
  ~MenuStep() {
    if (const double took = platform::NowSeconds() - began_; took > 0.012) log::Debug("Menu: {} took {:.1f} ms", what_, took * 1000.0);
  }

private:
  const char* what_;
  double began_ = platform::NowSeconds();
};

class SlowPictures {
public:
  enum Part : size_t { Events, Shaking, Game, Display, Playing, Overlay, Sending, Limit, Rest, Count };
  static constexpr std::array<const char*, Count> kNames{"Keys and the menu", "Controllers", "Waiting for the game", "Waiting for the graphics card", "Drawing the game's picture",
                                                         "What is over it", "Sending it off", "Waiting for the frame rate", "Everything else"};
  const std::array<double, Count>& Last() const { return ended_; }  // the last picture's, in seconds

  void Spent(Part part) {
    const double now = platform::NowSeconds();
    if (last_ > 0.0) frame_[part] += now - last_;
    last_ = now;
  }
  void EndFrame() {
    Spent(Rest);
    double sum = 0.0;
    for (const double t : frame_) sum += t;
    const double own = sum - frame_[Game] - frame_[Limit];
    if (own > 0.008 && own > 4.0 * usual_ && last_ - said_ > 0.5) {
      said_ = last_;
      log::Debug("A picture took {:.1f} ms: events {:.1f}, shaking {:.1f}, game {:.1f}, display {:.1f}, playing {:.1f}, overlay {:.1f}, sending {:.1f}, rest {:.1f}", sum * 1000.0,
                 frame_[Events] * 1000.0, frame_[Shaking] * 1000.0, frame_[Game] * 1000.0, frame_[Display] * 1000.0, frame_[Playing] * 1000.0, frame_[Overlay] * 1000.0,
                 frame_[Sending] * 1000.0, frame_[Rest] * 1000.0);
    }
    usual_ += (own - usual_) * 0.05;
    ended_ = std::exchange(frame_, {});
  }

private:
  double last_ = 0.0, usual_ = 0.0, said_ = 0.0;  // seconds
  std::array<double, Count> frame_{}, ended_{};
};

}  // namespace ssx::app
