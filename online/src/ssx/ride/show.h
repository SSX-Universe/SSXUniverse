#pragma once

// What SSX (2000)'s style of play tells its own race display about a rider (ui/hudoverlay.cpp and ui/overlayman.cpp ask a
// cBoarder for it). This file is ours.
#include "ai/boarder.h"
#include "ai/riderscore.h"
#include "ai/trickname.h"
#include "ssx/online/style.h"

#include <array>
#include <memory>
#include <vector>

namespace ssx::online::ssx1 {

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
  const char* GameId() const override { return "ssx"; }
  ride::cRiderMetrix score;              // whose rider isn't to be asked for
  int control = 0, surface = 0;          // eControlState, eSurfaceType
  bool fakie = false, goofy = false;
  float boost = 0.0f;                    // of the meter
  float left = 0.0f, whole = 0.0f;       // cm to the finish, and from the start
  bool waited = false;                   // whether they have stood behind the finish for as long as the game waits for
  int venue = -1;                        // tVenue; -1 on another game's course
  std::shared_ptr<const PathMarks> marks;
  // What only the game's sound system asks of a rider (racesound/soundworld.h), in cm and seconds.
  struct Sounding {
    int rider = 0, speaker = 0;               // of their entry in the roster
    int motion = 0;                           // eMotionState
    ride::t3Vector slip = ride::t3Vector(1.0f, 0.0f, 0.0f);
    float dig = 0.0f, lean = 0.0f, landSpeed = 0.0f, pathHeading = 0.0f, sinceTouch = 0.0f;
    float airTotal = 0.0f, airNow = 0.0f, airLeft = 0.0f, airApex = 0.0f;
    int ranking = 1, finishTime = -1;
    std::array<ride::tOpponentInfo, ride::kMaxRiders> slots = {};  // by the riders' numbers in the race
  };
  Sounding sounding;
  // What the step asked it to play, of everybody; only with the first rider, whose machine this is.
  std::vector<ride::tHeard> heard;
  std::vector<ride::tTrickNameDef> tricks;
};

}  // namespace ssx::online::ssx1
