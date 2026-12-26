#pragma once

#include "ssx/core/log.h"
#include "ssx/platform/time.h"

#include <array>
#include <cstddef>
#include <format>
#include <string>

namespace ssx::app {

// Where the time of an SSX Online race's frames goes, for the log: every few seconds the usual frame, and the longest.
class FrameTimes {
public:
  enum Part : size_t { Race, Waiting, Preparing, Drawing, Rest, Count };

  // What has passed since the last call was spent on `part`.
  void Spent(Part part) {
    const double now = platform::NowSeconds();
    if (last_ > 0.0) frame_[part] += now - last_;
    last_ = now;
  }
  // Not in a race: what passes now isn't a frame's.
  void Pause() {
    last_ = 0.0;
    frame_ = {};
  }
  void EndFrame() {
    constexpr double kEvery = 5.0;  // seconds
    Spent(Rest);
    ++frames_;
    for (size_t i = 0; i < Count; ++i) all_[i] += frame_[i];
    if (Sum(frame_) > Sum(longest_)) longest_ = frame_;
    frame_ = {};
    const double seconds = Sum(all_);
    if (seconds < kEvery) return;
    for (double& t : all_) t /= frames_;
    log::Debug("SSX Online: {:.0f} frames a second; one takes {}; the longest {}", frames_ / seconds, Text(all_), Text(longest_));
    all_ = longest_ = {};
    frames_ = 0;
  }

private:
  using Times = std::array<double, Count>;
  static double Sum(const Times& t) {
    double sum = 0.0;
    for (const double part : t) sum += part;
    return sum;
  }
  static std::string Text(const Times& t) {
    return std::format("{:.2f} ms (race {:.2f}, waiting for the graphics card {:.2f}, preparing {:.2f}, drawing {:.2f}, rest {:.2f})", Sum(t) * 1000.0,
                       t[Race] * 1000.0, t[Waiting] * 1000.0, t[Preparing] * 1000.0, t[Drawing] * 1000.0, t[Rest] * 1000.0);
  }

  double last_ = 0.0;
  Times frame_{}, all_{}, longest_{};
  double frames_ = 0.0;
};

}  // namespace ssx::app
