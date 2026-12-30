#pragma once

#include "ssx/core/math.h"
#include "ssx/host/game_session.h"
#include "ssx/render/canvas.h"

#include <array>
#include <span>
#include <string>
#include <vector>

namespace ssx::app {

// The full view of F3: how even the pictures come, what each one's time goes on, in the launcher and, where a game times itself,
// in the game, and what was drawn. A developer readout like the frame-rate counter, so not localised.
class FrameDebug {
public:
  // A picture is done: what its time went on, by name. Other `names` than before start it all afresh.
  void Picture(std::span<const char* const> names, std::span<const double> seconds);
  // What the running game says of its last frame (host::GameSession::TakeTimings).
  void Game(std::span<const host::GameSession::Timing> timings);
  void Clear();

  // Below `top`, on the left, as far down as there is room. `facts` are lines to show under the times.
  void Draw(render::Canvas& canvas, render::FontId font, float scale, float top, float height, std::span<const std::string> facts) const;

private:
  // Sums over half a second and what they came to in the last one, so that the numbers can be read.
  struct Row {
    std::string name;
    double sum = 0.0, most = 0.0, times = 0.0;                // ms, ms, a number
    double shownUsual = 0.0, shownMost = 0.0, shownTimes = 0.0;  // the times: a frame's
    bool inside = false;
  };
  static void Note(std::vector<Row>& rows, const std::string& name, double ms, double times, bool inside);
  static void Settle(std::vector<Row>& rows, int frames);

  std::vector<Row> parts_, game_;
  int frames_ = 0, gameFrames_ = 0;
  double span_ = 0.0;  // seconds since the numbers last changed
  const char* const* names_ = nullptr;

  static constexpr size_t kHistory = 300;
  std::array<float, kHistory> history_{};  // how long the latest pictures took, in ms, going round
  size_t next_ = 0, kept_ = 0;
  double usual_ = 0.0, slowest_ = 0.0, slow_ = 0.0;  // of those, ms; `slow_`: the slowest hundredth of them
};

}  // namespace ssx::app
