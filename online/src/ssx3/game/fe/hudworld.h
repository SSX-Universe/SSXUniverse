// What the race display's copies ask of the rest of the game, by the game's names. This file is ours, like ../outside.h:
// ../../hud.cpp makes a cHUDWorld for each display, fills it in before each step and puts it into HUDWorld before it calls
// the copies. What they draw ends up in cGraphicsMan's list of rectangles.
#ifndef FE_HUDWORLD_H
#define FE_HUDWORLD_H

#include "outside.h"

#include "ai/ridermetrix.h"
#include "fe/hudgraphics.h"
#include "fe/radarriderinfo.h"
#include "fe/textpictline.h"
#include "ui/uiengine.h"
#include "ui/uistate.h"

#include <vector>

namespace ssx::online::ssx3::game {

// The rider as the display sees them: what it reads of a cRider and its cRiderMetrix, as a picture of the moment.
class cHUDMetrix {
public:
    static constexpr int kMostFX = 96;
    cHUDFX* getHUDfx(int id) { return &HUDfx[id]; }
    int getNumHUDfx() const { return kMostFX; }
    bool hasActiveHUDfx(eHUDFXID id) const
    {
        for (const cHUDFX& fx : HUDfx) {
            if (fx.ID == id) {
                return true;
            }
        }
        return false;
    }
    cHUDFX HUDfx[kMostFX];
};

class cHUDRider {
public:
    cHUDMetrix* getMetrix() { return &Metrix; }
    const t4Vector& getVelocity() const { return Velocity; }
    int getAIIndex() const { return 0; }
    int getViewIndex() const { return 0; }
    bool isHuman() const { return true; }
    bool isPastFinishLine() const { return Finished; }
    bool getDidNotFinish() const { return false; }

    cHUDMetrix Metrix;
    t4Vector Velocity;
    int RaceRanking = 0;
    bool IsRidingFakie = false, IsGoofyStance = false, Finished = false;
};

class cHUDRace {
public:
    cHUDRider* getRider(int index) { return Riders[index]; }
    tAIState getAIState() const { return State; }
    int getEventTimerTick() const { return EventTimerTick; }
    int getCountdownTicksLeft() const { return CountdownTicksLeft; }
    bool isRaceFinished() const { return State == AIS_EndRace; }

    cHUDRider Rider, Other;
    cHUDRider* Riders[PORT_MAX_RIDERS] = {}; // the first is Rider, the rest are Other: only where they are is shown
    int NumberOfRidersAllocated = 1;
    tAIState State = AIS_PreRace;
    int EventTimerTick = 0, CountdownTicksLeft = 0;
    int TimeMs = 0; // the rider's, which is exact here
    bool ByPoints = false; // whether the event is won by points
    bool NoPoints = false; // a time challenge, where points are nothing to ride for
    int Points = 0; // the rider's
    int EndOfRaceTimer = 0; // ticks left for those still riding, once somebody has finished
    int TimeLimitTicks = 0; // how long the event lasts; 0 for no limit
    char Knocks[32] = {}; // of a knockdown, in place of the time at the finish; empty otherwise
};

struct tBEOptionDB {
    int iHUDDetail = 0; // 0 for all, 1 for less, 2 for nothing
    int iLanguage = 0;
    int iUseMetricUnits = 0;
};

// The song that plays, by its name and who made it. Empty for none.
struct tHUDSong {
    char Name[96], Artist[96], Album[96];
};

struct tHUDLayout; // fe/ovstatehud.h
struct tHUDMap;    // fe/ovstatemap.h
struct tHUDLoad;   // main/gameloadstate.h

// How everybody did, for the screens after the finish (fe/ovstateeventresults.h).
struct tHUDResults {
    struct tRow {
        int Rank = 1;
        unsigned short Name[64] = {};
        int TimeMs = -1;                // below zero without one
        int Points = 0;
        char Knocks[16] = {};           // in a knockdown: hits and falls
        bool Me = false, Here = true;   // and whether they are still in the race
    } Rows[6];
    int NumRows = 0;
    unsigned short Track[96] = {};
    unsigned short Status[200] = {};    // what is to be waited for; empty for nothing
    int MyPlace = 1, MyTimeMs = 0, MyPoints = 0;
    int PeakEvent = -1; // which of the six down a whole peak (getPeakEventName, from kGAMEEVENT_TIME_PEAK1)
    bool Knockdown = false;
    bool ByPoints = false; // an event ranked by points (Slopestyle), not by time
    bool MyOut = false; // didn't finish in time
    bool NewRecord = false, Party = false, AllDone = false;
    bool OffersAgain = false, CanAgain = false; // whether this player decides to race again, and can now
    bool operator==(const tHUDResults& other) const;
};

// One of the three best of a slopestyle event (cOVStateHUD1P's places).
struct tHUDPlace {
    int Points = 0;
    char Short[4] = {}; // the first three letters of their name
    bool Me = false;
};

struct cHUDWorld {
    cUIEngine UI;
    cFont* FEFont = 0;
    cFont* HUDFont = 0;
    int GlowTexture = cGraphicsMan::kNothing;
    const tHUDLayout* Layout = 0;
    cGraphicsMan Graphics;
    cHUDRace Race;
    tBEOptionDB Options;
    tHUDSong Song = {};
    float Margin = 0.0f; // the width beside the 640x480 screen on either side, in its units
    // The tracker's (fe/hudradar.cpp)
    tHUDIcon RadarIcons[11];
    tRadarRiderInfo RadarRiderInfo[PORT_MAX_RIDERS];
    tRadarCourse RadarHeader = {};
    std::vector<tRadarMarker> RadarMarkers = { { 0, 0.0f }, { 2, 0.0f } }; // the start, the finish, then the checkpoints
    int TrackerShown = 0;
    tHUDPictureDB TextPictDB[10];
    tHUDResults Results;
    tHUDPlace Places[3];
    int NumPlaces = 0;
    tHUDMap* Map = 0; // where the player can go on a whole mountain (fe/ovstatemap.h), for the maps alone
    tHUDLoad* Load = 0; // what is being loaded (main/gameloadstate.h), for the loading screen alone
    int Chosen = 0;              // what was picked of kOverlayOptionLabelNames; 0 for nothing
    std::vector<int> MenuSounds; // to be heard (eMenuSoundType)
    // For the drops on the camera (visualfx/splashfx.h): where it is, in the game's units, whether it is indoors, and their
    // effect textures.
    t4Vector Eye = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    bool Indoors = false;
    int DropTexture = cGraphicsMan::kNothing, CrystalTexture = cGraphicsMan::kNothing;
};
extern thread_local cHUDWorld* HUDWorld; // whose turn it is, on each thread: a loading screen is up while the race display is being read

// The port's ps2/ui.h and ps2/cheats.h
// The race display's margin is its own, not the course picture's that common.h declares, so it has another name.
static inline float hud_ui_margin() { return HUDWorld->Margin; }
#define port_ui_margin hud_ui_margin
enum ePortUIAnchor {
    kPortUIAnchorNone = 0,
    kPortUIAnchorLeft = 1,    // moves out to the picture's left edge
    kPortUIAnchorRight = 2,   // and to the right edge
    kPortUIAnchorStretch = 3, // vector shapes: the left half's corners go left and the right half's right; icons: both sides
    kPortUIAnchorSpread = 4,  // moves as if the screen were as wide as the picture, keeping its size
    kPortUIAnchorEdges = 5,   // vector shapes: corners past a side of the screen go to that side of the picture
    kPortUIAnchorInside = 6,  // stays, and isn't drawn while beside the screen: the game parks it there to hide it
};

static inline int portUIAnchorOfFlags(int baseFlags) { return (baseFlags >> 10) & 7; }

// How far an element at x (on the screen) moves when drawn.
static inline float portUIAnchorOffset(int anchor, float x)
{
    switch (anchor) {
    case kPortUIAnchorLeft:
        return -port_ui_margin();
    case kPortUIAnchorRight:
        return port_ui_margin();
    case kPortUIAnchorSpread:
        return (x - 320.0f) * port_ui_margin() / 320.0f;
    default:
        return 0.0f;
    }
}

// Whether an element from x to x + width is parked beside the screen.
static inline bool portUIAnchorHides(int anchor, float x, float width)
{
    return anchor == kPortUIAnchorInside && (x >= 640.0f || x + width <= 0.0f);
}

// How far a shape's corner at x moves.
static inline float portUICornerOffset(int anchor, float x)
{
    if (anchor == kPortUIAnchorStretch) {
        return x < 320.0f ? -port_ui_margin() : port_ui_margin();
    }
    if (anchor == kPortUIAnchorEdges) {
        return x <= 4.0f ? -port_ui_margin() : x >= 636.0f ? port_ui_margin() : 0.0f;
    }
    return 0.0f;
}

static inline bool port_time_milliseconds() { return false; }
void port_time_text(int ms, char* text, size_t size);

} // namespace ssx::online::ssx3::game

#endif // FE_HUDWORLD_H
