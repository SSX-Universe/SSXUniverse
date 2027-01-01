#pragma once

#include "ssx/launcher/join_screen.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/theme.h"

#include <string>
#include <vector>

namespace ssx::launcher {

// The SSX Online race that is on, for whoever wants to see how everybody is doing: beside the in-game menu, and over the
// race while a button is held.
struct RaceInfo {
  std::string gameId, courseId;         // whose rules, and the course's content id
  std::string game, map;                // for the player; found by the ids above where they are left empty (LauncherApp)
  std::string event;                    // the kind of event
  std::vector<std::string> more;        // what else is special about it, such as modifiers
  std::string pointsName = "Points";    // what is above everybody's
  std::string pointsName2 = {};         // and above a second number, if the event goes by two
  bool ranked = true;                   // someone is ahead of somebody else, unlike in a freeride
  struct Rider {
    std::string name, characterId;
    std::string character;              // for the player, found by the id as well
    std::string points, points2, result;  // points2: below pointsName2; the time at the finish, or how far it is to there
    bool mine = false;                  // at this machine
    bool gone = false;                  // left, or out of time
    bool online = false;                // in a party: their connection is shown, as in its lobby
    PartyPlayer::Signal signal = PartyPlayer::Signal::Good;
    int ping = -1;
  };
  std::vector<Rider> riders;            // the first one first
};

// Which of so many riders a list with that much room has: the first one, and those around `mine`.
std::vector<size_t> RaceRows(size_t riders, size_t mine, size_t room);

// Draws it from the top of `area` down, in units of `s` pixels, and returns where it ends. Everything gets smaller where there are
// too many riders for it, and texts where they are too long. Of far too many it has some (RaceRows).
float DrawRaceInfo(render::Canvas& canvas, const ui::Theme& theme, const RaceInfo& race, const Rect& area, float s);

}  // namespace ssx::launcher
