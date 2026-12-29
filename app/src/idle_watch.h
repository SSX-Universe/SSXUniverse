#pragma once

#include "ssx/platform/event.h"

#include <algorithm>
#include <cmath>

namespace ssx::app {

// How long nobody has touched any of the controls, so that who has gone away doesn't keep the official server sending: they leave
// the party there, after a warning that any press takes back, and the list of rooms isn't asked for any more.
class IdleWatch {
 public:
  static constexpr double kLeaves = 600.0;  // seconds
  static constexpr double kWarns = 60.0;    // the last of them, or half where a test has it shorter

  explicit IdleWatch(double leaves = kLeaves) : leaves_(leaves), warns_(std::min(kWarns, leaves * 0.5)) {}

  // Of every event. True if it only answered the warning, and has to press nothing behind it.
  bool OnEvent(const platform::Event& e, double now) {
    using enum platform::EventType;
    switch (e.type) {
      case GamepadAxisMotion:
        if (std::abs(e.axisValue) < kRest) return false;  // a worn stick is never quite still
        break;
      case MouseMove:
        Touch(now);
        return false;
      case KeyDown: case TextInput: case MouseButtonDown: case MouseWheel: case GamepadButtonDown: case TouchDown: break;
      default: return false;  // what is let go is always heard, or it would stay held
    }
    const bool warned = warned_;
    Touch(now);
    if (warned) deafUntil_ = now + kDeaf;
    return now < deafUntil_;
  }
  void Touch(double now) { since_ = now, warned_ = false; }

  // Once a frame. `counts`: not while they can only wait. `mayGo`: they are where they are made to leave; elsewhere the time still
  // counts, but whoever comes there gets the whole warning.
  void Update(double now, bool counts, bool mayGo) {
    if (!counts) since_ += now - last_;
    last_ = now;
    if (!mayGo) warned_ = false;
    else if (!warned_ && now - since_ >= leaves_ - warns_) warned_ = true, since_ = now - (leaves_ - warns_);
  }
  bool Warned() const { return warned_; }
  double Left() const { return std::max(0.0, leaves_ - (last_ - since_)); }  // seconds
  bool Leaves() const { return warned_ && Left() <= 0.0; }
  bool Away() const { return last_ - since_ >= leaves_; }

 private:
  static constexpr float kRest = 0.3f;
  static constexpr double kDeaf = 0.4;  // a held key or stick goes on saying so
  double leaves_, warns_;
  double since_ = 0.0, last_ = 0.0, deafUntil_ = -1.0;
  bool warned_ = false;
};

}  // namespace ssx::app
