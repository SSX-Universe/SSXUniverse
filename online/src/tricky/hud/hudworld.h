#pragma once

// What stands in for the game around its race display (the copies in this folder): what they ask of a rider, of the race and of
// its settings, and what draws for them, into the online engine's quads. This file is ours.
#include "hudsounds.h"
#include "../letters.h"
#include "../ride/show.h"

#include "riding.h"
#include "outside.h"
#include "ai/boarder.h"
#include "main/raceprogress.h"
#include "bx/math3d.h"
#include "math/eamath.h"
#include "path/pathsys.h"
#include "util/surfprop.h"
#include "textids.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace ssx::online::tricky::hud {
using namespace ride;


inline constexpr int kMaxHUDRiders = 132;   // more than race together
inline constexpr int kTextSize = 160;       // of a text on the stack; those of the player's language file are cut to less (Texts)
inline constexpr int kLongestText = 63;     // of those

struct tARGB {
    tARGB() {}
    tARGB(float a, float r, float g, float b) : A(a), R(r), G(g), B(b) {}
    float A = 1.0f, R = 1.0f, G = 1.0f, B = 1.0f;
};
struct tRect {
    int X = 0, Y = 0, W = 0, H = 0;
};

// ---- Who rides, and the race

struct tRosterEntry {
    int SlotId = -1; // the player's, -1 for the others
    bool HasAnger = false; // whether they are a computer rider, who can be angry with the player
    bool IsGoofy = false;
    unsigned short Name[kTextSize] = {};
};

class cHUDBoarder {
public:
    int getRaceTime() const { return FinishTime >= 0 ? FinishTime : RaceTime; }
    int estimateFinishTime() const { return getRaceTime(); }
    float getDistanceLeft() const { return DistanceLeft; }
    float getTotalPathDistance() const { return TotalPathDistance; }
    bool hasFinishedWaiting() const { return HasWaited; }

    cRiderMetrix RiderMetrix;
    eControlState ControlState = eControlState(0);
    int SurfaceType = -1;
    float BoostPowerBar = 0.0f, UberStateSec = 0.0f;
    t3Vector Velocity = t3Vector(0.0f, 0.0f, 0.0f);
    bool IsRidingFakie = false, HasWaited = false;
    int RaceRanking = 0;
    int FinishTime = -1, RaceTime = 0; // hundredths of a second
    float DistanceLeft = 0.0f, TotalPathDistance = 0.0f;
    tRosterEntry* Entry = 0;
};

struct cHUDAI {
    float SecondsLeft = -1.0f; // ONLINE: until the event is over for who still rides, below 0 without an end in sight
    float EventTimer = 0.0f; // the seconds since the start, or in showoff those left; in the countdown 120 for each, below 0
    tAIState CurrentAIState = AIS_PreRace;
    int NumberOfRidersAllocated = 1;
};
struct tHUDWindow {
    float X = 0.0f, Y = 0.0f, W = 640.0f, H = 480.0f;
};
struct tHUDView {
    cHUDBoarder* Boarder = 0;
    tHUDWindow Window;
};
struct cHUDOverlayMan {
    bool isGamePaused() const { return false; }
    bool isInputBlocked() const { return false; }
};
enum { HUD_DETAIL_LOW, HUD_DETAIL_MEDIUM, HUD_DETAIL_HIGH };
struct cHUDGame {
        cHUDBoarder* getRider(int index) { return &Riders[index]; }
    tHUDView* getView(int index) { return &Views[index]; }
    tHUDView* getCurrentView() { return &Views[0]; }
    cHUDAI* AI = 0;
    cHUDOverlayMan* OverlayMan = 0;
    int NumViews = 1, CurrentView = 0;
    tHUDView Views[1];
    cHUDBoarder Riders[kMaxHUDRiders]; // the first is who the display is about
};
inline int getHUDDetail(cHUDGame*) { return HUD_DETAIL_HIGH; }

// ---- What is raced, and how it went

struct tHUDOptions {
    struct {
        bool UseMph = true;
        int Language = 0;
    } Settings;
};
struct tHUDRoster {
    int getCourse() const { return Course; }
    int getMode() const { return Mode; }
    int Mode = kGameModePracticeRace;
    int Course = kVenueNone;
    int TimeToBeat = 0; // ONLINE: 0 for none
    bool NoPoints = false; // ONLINE: a time challenge with others, which has the rest of a race
    bool HasLaps = false;
    int Count = 1;
    tRosterEntry Entries[kMaxHUDRiders];
};
struct tHUDRecord {
    int AngerBefore[1] = {}, AngerAfter[1] = {};
};
struct tHUDResults {
    int Order[kMaxHUDRiders] = {};
    int FinishTimes[kMaxHUDRiders] = {};
    int Points[kMaxHUDRiders] = {};
    tHUDRecord Records[kMaxHUDRiders];
    tRiderStats Stats = {}; // the player's
};
enum { kLanguageEnglish = 0, kLanguageGerman = 1, kLanguageFrench = 2 };
struct cHUDGameData {
    tHUDRoster* getRoster() { return &Roster; }
    tHUDResults* getResults() { return &Results; }
    tHUDRoster Roster;
    tHUDResults Results;
    tHUDOptions Options;
    const int* MedalPoints = 0; // for gold, silver and bronze in a showoff; 0 without medals
    unsigned short CourseName[kTextSize] = {};
};
inline int getRaceMedal(int place) { return place <= kMedalBronze ? place : kMedalNone; }

// The paths, as the marks need them (path/pathsys.h).
struct tHUDPath {
    float BaseDistanceLeft = 0.0f;
    int NumEvents = 0;
    tPathEventNode* Events = 0;
};
struct cHUDPaths {
    int getNumTrackPaths() const { return static_cast<int>(TrackPaths.size()); }
    tHUDPath* getMainPath() { return &Main; }
    std::vector<tHUDPath> TrackPaths;
    std::vector<std::vector<tPathEventNode>> Events;
    tHUDPath Main;
};

// ---- What is to be heard of it, for the game's sounds (cBXAudio)

class cHUDAudio {
public:
    void PlayPointsCount() { Heard.push_back(kHUDSound_PointsCount); }
    void CountdownBeep() { Heard.push_back(kHUDSound_CountdownBeep); }
    void SayTenSeconds() { Heard.push_back(kHUDSound_TenSeconds); }
    void PlayMenuMove() { Heard.push_back(kHUDSound_MenuMove); }
    void PlayMenuSelect() { Heard.push_back(kHUDSound_MenuSelect); }
    void PlayMenuBack() { Heard.push_back(kHUDSound_MenuBack); }
    void SayResultsScreen() { Heard.push_back(kHUDSound_Results); }
    std::vector<int> Heard;
};
inline void SayTenSecondsLeft(cHUDAudio* audio, cHUDBoarder*) { audio->SayTenSeconds(); }

// ---- Drawing

enum { GM_BLEND_ALPHA, GM_CLAMP_EDGE, GM_DEPTHTEST_GEQUAL, GM_DEPTHTEST_GREATER, GM_DEPTHTEST_ALWAYS, GM_ALPHATEST_NONE, GM_ALPHATEST_GREATER };
class cGraphicsMan {
public:
    void SetDrawLayer(int layer) { Layer = layer; }
    int GetDrawLayer() const { return Layer; }
    void SetTexture(int id, int) { Texture = id; }
    // The display is drawn over the finished picture, always the same way.
    void SetBlendMode(int) {}
    void SetTextureClamp(int, int) {}
    void SetPixelTest(int, int, float) {}
    void SetDepthMask(int) {}
    float GetScreenWidth() const { return 640.0f; }
    float GetScreenHeight() const { return 480.0f; }

    int Layer = 0, Texture = -1;
    std::vector<online::HudQuad> Quads;
    std::optional<online::HudButton> Button = {}; // that what is drawn now shows (drawPictureSized)
};

// The renderer of rectangles (render/2drender.h).
class c2DRender {
public:
    void setColour(const tARGB& colour) { Colour = colour; }
    void setColour(float a, float r, float g, float b) { Colour = tARGB(a, r, g, b); }
    void scaleAlpha(float scale) { Colour.A *= scale; }
    void drawRect(float x, float y, float w, float h);
    void drawTexturedRect(float x, float y, float w, float h, float top, float left, float right, float bottom);
    void drawRotRect(float, float, float, float, float, float, float, float) {} // none of these pictures lies on its side
    tARGB Colour;
    float Depth = 0.0f;
    bool StretchEdges = false; // the port's port_ui_stretch_edges
};

class cFont {
public:
    explicit cFont(const Letters& letters) : Glyphs(&letters), MaxCharHeight(static_cast<int>(letters.Height())) {}
    void text(float x, float y, const unsigned short* str, float scale);
    void textShadowed(float scale, float x, float y, const char* str);
    void textShadowed(float scale, float x, float y, const unsigned short* str);
    void textCentred(float scale, float x, float y, const char* str);
    void textCentred(float scale, float x, float y, const unsigned short* str);
    void textRight(float scale, float x, float y, const char* str);
    void textRight(float scale, float x, float y, const unsigned short* str);
    int textExtent(const char* str, tRect* rect, float scale) const;
    int textExtent(const unsigned short* str, tRect* rect, float scale) const;
    const Letters* Glyphs;
    int MaxCharHeight;
    float ShiftX = 0.0f;
};

} // namespace ssx::online::tricky::hud

#include "overlaypictures.h"
#include "overlayrecord.h"
#include "drawlayers.h"

namespace ssx::online::tricky::hud {

enum { HUD_TEXTURE_MAP1, HUD_TEXTURE_MAP4, HUD_TEXTURE_HUD1, kNumHUDTextures };
inline constexpr int kNumHUDPictures = 139;
void placeOverlayPictures(tOverlayPicture* pictures);
void setOverlayPictures(tOverlayPicture* pictures, const int* textureIds);

// ---- Everything of one display

struct cHUDAppMan {
    cHUDAppMan(const Letters& title, const Letters& menu) : Title(title), Menu(menu)
    {
        Race.AI = &AI;
        Race.OverlayMan = &Overlays;
        Race.Views[0].Boarder = &Race.Riders[0];
        for (int i = 0; i < kMaxHUDRiders; i++) {
            Race.Riders[i].Entry = &GameData.Roster.Entries[i];
        }
    }
    cHUDAppMan(const cHUDAppMan&) = delete;
    void operator=(const cHUDAppMan&) = delete;
    void enter() { TheAppMan = this; }

    cHUDGame Race;
    cHUDAI AI;
    cHUDOverlayMan Overlays;
    cGraphicsMan Graphics;
    c2DRender Shapes;
    cFont Title, Menu;
    cHUDGameData GameData;
    cHUDPaths Paths;
    cHUDAudio Audio;
    tOverlayPicture Pictures[kNumHUDPictures];
    std::vector<std::vector<unsigned short>> Texts; // by their number, each with its end

    float TimerTick = 0.0f;
    float Margin = 0.0f; // how much further than 640 the picture reaches on each side
    unsigned Pressed = 0; // of the pad's buttons

    cHUDGame* Game = &Race;
    cGraphicsMan* GraphicsMan = &Graphics;
    cFont* TitleFont = &Title;
    cFont* MenuFont = &Menu;
    int Language = kLanguageEnglish;

    static thread_local cHUDAppMan* TheAppMan; // a loading screen is up while the race display is being read
};

// The copies' names for these.
#define cAppMan cHUDAppMan
#define cBoarder cHUDBoarder
#define cAI cHUDAI
#define tGameView tHUDView
#define cEventPath tHUDPath
#undef gGameData
#undef gPaths
#undef gpBXAudio
#define gShapeRenderer (cAppMan::TheAppMan->Shapes)
#define gGameData (cAppMan::TheAppMan->GameData)
#define gPaths (cAppMan::TheAppMan->Paths)
#define gpBXAudio (&cAppMan::TheAppMan->Audio)

inline float port_ui_margin() { return cAppMan::TheAppMan->Margin; }
inline int port_ui_stretch_edges(int on)
{
    const int was = gShapeRenderer.StretchEdges;
    gShapeRenderer.StretchEdges = on != 0;
    return was;
}

const unsigned short* appText(int id);

// ---- util/bxustr.h

int getShowoffMedal(int points, const int* goals); // main/raceprogress.cpp, of the goals that are told

int textLength(const unsigned short* string);
unsigned short* copyText(unsigned short* dest, const unsigned short* src);
unsigned short* widenText(unsigned short* dest, const char* src);
char* narrowText(char* dest, const unsigned short* src);
void appendText(unsigned short* dest, const unsigned short* src);
void formatText(unsigned short* dest, const unsigned short* format, ...);
void usprintf(unsigned short* dest, const char* format, ...);
// Knows %d, %02d, %c, %s with a text of 16-bit letters, and %%; writes no more than kTextSize.
void USTR_vsprintf(unsigned short* dest, const unsigned short* format, va_list args);

// ---- ui/overlayman.h

enum { kDidNotFinishTime = 50000, kLongestShownTime = 359999 };
enum { PAD_UP = 1, PAD_DOWN = 2, PAD_X = 4, PAD_TRIANGLE = 8, PAD_CIRCLE = 16, PAD_SELECT = 32 };
enum { WRAPPED_CENTRE_SHORT = 0x1, WRAPPED_UP_TO_Y = 0x2 };                                  // ui/menudrawing.h
enum { MENU_UP_TO_X = 0x1, MENU_UP_TO_Y = 0x2, MENU_CENTRED_X = 0x4, MENU_CENTRED_Y = 0x8 }; // ui/menudrawing.h
enum { TEXT_LEFT = 0, TEXT_CENTRE = 1, TEXT_RIGHT = 2 };
#define COLOUR_WHITE tARGB(1.0f, 1.0f, 1.0f, 1.0f)
#define COLOUR_BLACK tARGB(1.0f, 0.0f, 0.0f, 0.0f)
#define COLOUR_YELLOW tARGB(1.0f, 0.953f, 0.729f, 0.106f)

#define COLOUR_RED tARGB(1.0f, 1.0f, 0.0f, 0.0f)
#define COLOUR_GREEN tARGB(1.0f, 0.0f, 1.0f, 0.0f)

class cScreenOverlay {
public:
    cScreenOverlay() : MenuFont(cAppMan::TheAppMan->MenuFont), TitleFont(cAppMan::TheAppMan->TitleFont) {}
    virtual ~cScreenOverlay() {}
    virtual void renderBack() {}
    virtual void renderFront() {}
    virtual void updateOverlay() {}
    virtual void onShow(int) {}
    void drawPicture(int index, float x, float y, int flags, float scaleX, float scaleY) { drawPictureScaled(getOverlayPicture(index), x, y, flags, scaleX, scaleY); }
    tOverlayPicture* getOverlayPicture(int index) { return &cAppMan::TheAppMan->Pictures[index]; }
    void playMoveSound() { gpBXAudio->PlayMenuMove(); }
    void playBackSound() { gpBXAudio->PlayMenuBack(); }
    void playConfirmSound() { gpBXAudio->PlayMenuSelect(); }
    int getPressed(int) { return cAppMan::TheAppMan->Pressed; }

    cFont* MenuFont;
    cFont* TitleFont;
};
void formatRaceTime(int time, unsigned short* out);
void formatSignedTime(int time, unsigned short* out);
void drawWrappedText(const char* text, float x, float y, float width, float scale, const tARGB& colour, int flags);
float drawNumber(cScreenOverlay* overlay, int value, int flags, float x, float y, float scale, float drop);

} // namespace ssx::online::tricky::hud
