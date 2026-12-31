// What the player is doing, in words, for the launcher to show (the host API's set_activity).
#include <stdio.h>

#include "common.h"
#include "bx/appman.h"
#include "main/game.h"
#include "main/gamedata.h"
#include "ps2/mod_courses.h"

#include "port_game.h"

namespace {

// By tVenue. The names are the launcher's too (games/tricky/src/events.cpp).
const char* const kCourses[] = {
    "Garibaldi", "Snowdream", "Elysium Alps", "Mesablanca", "Merqury City", "Aloha Ice Jam", "Pipedream", "Untracked",
    "Tokyo Megaplex", nullptr, nullptr, "Alaska"};

const char* mode_name(int mode)
{
    switch (mode) {
        case kGameModePracticeKnockdown: return "Knockdown";
        case kGameModePracticeFreeride: return "Freeride";
        case kGameModePracticeRace: return "Race";
        case kGameModePracticeShowoff: return "Showoff";
        case kGameModeCircuitRace: return "World Circuit race";
        case kGameModeCircuitShowoff: return "World Circuit showoff";
        case kGameModePracticeTimedRace: return "Time challenge";
        default: return nullptr;
    }
}

} // namespace

void port::tell_now_playing()
{
    static int wait = 0;
    if (wait-- > 0) return;
    wait = 60; // frames
    const int mode = gGameData.Roster.Mode, course = gGameData.Roster.Course;
    if (!cAppMan::TheAppMan || !cAppMan::TheAppMan->Game || mode == kGameModeDemo) return set_activity("In the menus");
    if (mode == kGameModeLesson) return set_activity("Learning tricks");
    const char* what = mode_name(mode);
    const char* where = course >= 0 && course < (int)(sizeof(kCourses) / sizeof(kCourses[0])) ? kCourses[course] : nullptr;
    if (port_ridden_course() >= 0) where = port_course_name(port_ridden_course());
    if (!what || !where) return set_activity(what);
    char text[96];
    snprintf(text, sizeof(text), "%s on %s", what, where);
    set_activity(text);
}
