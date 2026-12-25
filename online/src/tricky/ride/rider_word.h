#pragma once

// What a machine says of a rider it moves to the others in a party, beyond RiderState: what there is to hear of them, what others'
// riding needs to know, and what their race display shows. In the game's own terms and units (cm). This file is ours.
#include <array>
#include <string>
#include <vector>

namespace ssx::online::tricky {

struct RiderWord {
  // What others ride by.
  int motion = 0;  // eMotionState
  bool finished = false, waits = false, punches = false;  // waits: behind the finish, where nothing moves them

  // What they throw up and trail goes by: the trick boost at their hands, how hard they boost (0 not at all, to 3), a spin, and
  // which way they brake (-1, 0 or 1).
  bool trickBoost = false, spins = false;
  int boosts = 0, brakes = 0;

  // How their board is on the snow, and what they were heard doing in this step (tHeard).
  int surface = 0, wipeoutSurface = -1;  // eSurfaceType
  float slip = 0.0f, dig = 0.0f, lean = 0.0f, landSpeed = 0.0f, sinceTouch = 0.0f;  // slip: which way, rad
  struct Call {
    int what = 0, number = 0;
    float amount = 0.0f;
    bool operator==(const Call&) const = default;
  };
  std::vector<Call> calls;

  // What the display shows; only said while somebody may watch.
  struct Display {
    float boost = 0.0f, uberLeft = 0.0f;
    bool fakie = false;
    int ubers = 0;
    struct Event {  // tRiderScoreEvent
      int type = 0, value = 0, base = 0;
      float lasts = 0.0f, since = 0.0f;
    };
    std::array<Event, 12> events;
    std::string trick;
  };
  Display display;
  bool shows = false;  // `display` holds something
};

}  // namespace ssx::online::tricky
