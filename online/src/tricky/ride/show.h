#pragma once

// What SSX Tricky's style of play tells its own race display about a rider (ui/hudoverlay.cpp and ui/overlayman.cpp ask a
// cBoarder for it). This file is ours.
#include "ai/boarder.h"
#include "ai/riderscore.h"
#include "ai/trickname.h"
#include "ssx/online/style.h"

#include <array>
#include <memory>
#include <vector>

namespace ssx::online::tricky {

// What the display marks on the way down (cHUDOverlay::findTrackMarkers), as it goes through the paths for it.
struct PathMarks {
  struct Mark {
    int type = 0;     // PE_Checkpoint or PE_Lap
    float at = 0.0f;  // cm along its path
  };
  struct Path {
    float left = 0.0f;  // cm to the finish where it begins
    std::vector<Mark> marks;
  };
  std::vector<Path> paths;
  float length = 0.0f;  // of the main path, cm
  int laps = 1;
};

struct RideShow final : online::RideDetails {
  const char* GameId() const override { return "tricky"; }
  ride::cRiderMetrix score;              // whose rider isn't to be asked for
  int control = 0, surface = 0;          // eControlState, eSurfaceType
  bool fakie = false, goofy = false;
  float boost = 0.0f, uberLeft = 0.0f;   // of the meter; seconds
  float left = 0.0f, whole = 0.0f;       // cm to the finish, and from the start
  bool waited = false;                   // whether they have stood behind the finish for as long as the game waits for
  int venue = -1;                        // tVenue; -1 on another game's course
  std::shared_ptr<const PathMarks> marks;
  // How angry each rider was with the first player before the race and is now, 0 to 100; by their number in the race.
  struct Anger {
    int before = 0, now = 0;
  };
  std::vector<Anger> angers;

  // What only the game's sound system asks of a rider (racesound/soundworld.h), in cm and seconds.
  struct Sounding {
    int rider = 0, speaker = 0, rank = 0;     // of their entry in the roster
    int motion = 0, wipeoutSurface = -1;      // eMotionState, eSurfaceType
    ride::t3Vector slip = ride::t3Vector(1.0f, 0.0f, 0.0f);
    float dig = 0.0f, lean = 0.0f, landSpeed = 0.0f, pathHeading = 0.0f, sinceTouch = 0.0f;
    float airTotal = 0.0f, airNow = 0.0f, airLeft = 0.0f, airApex = 0.0f;
    int ranking = 1, finishTime = -1;
    bool pissedOff = false;
    int pissedAt = -1;
    std::array<ride::tOpponentInfo, ride::kMaxRiders> slots = {};  // by the riders' numbers in the race
  };
  Sounding sounding;
  // What the step asked it to play, of everybody; only with the first rider, whose machine this is.
  std::vector<ride::tHeard> heard;
  std::vector<ride::tTrickNameDef> tricks;
};

}  // namespace ssx::online::tricky
