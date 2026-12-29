#pragma once

#include "ssx/net/transport.h"
#include "ssx/online/rider_wire.h"

#include <array>
#include <random>

namespace ssx::app {

// For test runs (--online-net in a ride without a party): what the riders of this machine would look like on another one, over
// such a connection, held against how they really are. Works in the time of the race, so a ride at 20 steps a frame does as well.
class WireCheck {
public:
  explicit WireCheck(net::Trouble trouble) : trouble_(trouble), random_(trouble.seed) {}
  // After each step of a race; `clock` is its time.
  void Step(size_t rider, const online::RiderState& real, double clock, const online::Ground& ground);
  void Log() const;

private:
  struct Sent {
    double arrives, clock;
    std::vector<u8> data;
  };
  enum Kind : u8 { kSnow, kAir, kRail, kTurns, kKinds };  // the last: within a quarter of a second of getting from one to another
  struct Off {
    std::vector<float> metres, jumps, degrees, limbs, sunk, shakes;  // from the real one, between one step and the next, of their board, of the bones in m around it, how much deeper an end of the board is, and of the bones between steps
    int otherwise = 0;                          // steps in which they stood as on something else
  };
  net::Trouble trouble_;
  std::mt19937 random_;
  struct Rider {
    std::vector<Sent> onItsWay;
    online::RiderTeller teller;
    online::RemoteRider seen, watched;  // as a racer sees them, and as who only watches
    std::vector<std::pair<double, online::RiderState>> was;  // the last second of the real one
    online::Vec3 before, realBefore;
    std::vector<online::Vec3> offBefore;  // each bone from the real one
    Kind last = kSnow;
    double turnedAt = -1e9;
    bool shown = false;
  };
  std::vector<Rider> riders_;
  std::array<Off, kKinds> off_;
  std::array<std::vector<float>, kKinds> bodies_, turned_;  // for who watches, from how they really were where they are shown: m, degrees
  size_t sent_ = 0, bytes_ = 0;
};

}  // namespace ssx::app
