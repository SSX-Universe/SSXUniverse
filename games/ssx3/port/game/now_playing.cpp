// What the player is doing, in words, for the launcher to show (the host API's set_activity).
#include <stdio.h>

#include "be/be.h"
#include "be/beintnewrace.h"
#include "be/belibrary.h"
#include "bx/appman.h"
#include "main/game.h"
#include "main/ssxapp.h"

#include "port_game.h"

namespace {

// By eBELocationID. The names are the launcher's too (games/ssx3/src/events.cpp).
const char* const kCourses[] = {
    "Snow Jam", "Metro-City", "Ruthless Ridge", "Intimidator", "Gravitude", "R&B", "Style Mile", "Kick Doubt",
    "Crow's Nest", "Launch Time", "Much-2-Much", "The Junction", "Schizophrenia", "Perpendiculous", "Happiness",
    "Ruthless", "The Throne"};

const char* event_name(int event)
{
    switch (event) {
        case kGAMEEVENT_RACE: return "Race";
        case kGAMEEVENT_SLOPESTYLE: return "Slopestyle";
        case kGAMEEVENT_SUPERPIPE: return "Super Pipe";
        case kGAMEEVENT_BIGAIR: return "Big Air";
        case kGAMEEVENT_RIVALTIME:
        case kGAMEEVENT_RIVALPOINTS: return "Rival challenge";
        case kGAMEEVENT_FREERIDE: return "Freeride";
        case kGAMEEVENT_MISSION: return "Challenge";
        default: return nullptr;
    }
}

// The events down a whole peak, or all of them.
const char* peak_event(int event)
{
    switch (event) {
        case kGAMEEVENT_TIME_PEAK1: return "Peak 1 Race";
        case kGAMEEVENT_TIME_PEAK2: return "Peak 2 Race";
        case kGAMEEVENT_TIME_PEAK3: return "All Peak Race";
        case kGAMEEVENT_POINTS_PEAK1: return "Peak 1 Jam";
        case kGAMEEVENT_POINTS_PEAK2: return "Peak 2 Jam";
        case kGAMEEVENT_POINTS_PEAK3: return "All Peak Jam";
        default: return nullptr;
    }
}

} // namespace

void port::tell_now_playing()
{
    static int wait = 0;
    if (wait-- > 0) return;
    wait = 60; // frames
    cBENewRaceInterface* race = SSXApp && SSXApp->Game && cBE::getBE()
                                    ? static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace)) : nullptr;
    if (!race) return set_activity("In the menus");
    const char* career = race->getGamePath() == kGAMEPATH_WORLDCIRCUIT ? "Conquer the Mountain: " : "";
    char text[128];
    if (const char* peak = peak_event(race->getGameEvent())) {
        snprintf(text, sizeof(text), "%s%s", career, peak);
        return set_activity(text);
    }
    const char* what = event_name(race->getGameEvent());
    if (!what) return set_activity(nullptr);
    const int location = race->getLocationID();
    const char* where = location >= 0 && location < (int)(sizeof(kCourses) / sizeof(kCourses[0])) ? kCourses[location] : nullptr;
    snprintf(text, sizeof(text), "%s%s%s%s", career, what, where ? " on " : "", where ? where : "");
    set_activity(text);
}
