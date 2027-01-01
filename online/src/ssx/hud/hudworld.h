#pragma once

// What stands in for the game around its race display (the copies in this folder): what they ask of a rider, of the race and of
// its settings, and what draws for them, into the online engine's quads. This file is ours.
#include "hudsounds.h"
#include "../../ea/letters.h"
#include "../ride/show.h"

#include "riding.h"
#include "outside.h"
#include "main/gametable.h"
#include "math/eamath.h"
#include "path/pathsys.h"
#include "textids.h"
#include "overlaypictures.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx1::hud {
using namespace ride;
using ea::Letters;

inline constexpr int kMaxHUDRiders = 132;   // more than race together
inline constexpr int kTextSize = 160;       // of a text; those of the player's language file are cut to less (Texts)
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

struct tHUDPlayer {
    int Rider = -1; // the player's, -1 for the others
    bool Goofy = false;
    unsigned short Name[kTextSize] = {};
};

class cHUDBoarder {
public:
    int getRaceTime() const { return FinishTime >= 0 ? FinishTime : RaceTime; }
    int estimateFinishTime() const { return getRaceTime(); }
    float getDistanceLeft() const { return DistanceLeft; }
    float getTotalPathDistance() const { return TotalPathDistance; }
    bool hasFinishedWaiting() const { return HasWaited; }
    cRiderMetrix* getScoring() { return &RiderMetrix; }
    const tRiderResult& getRaceStats() const { return Stats; }

    cRiderMetrix RiderMetrix;
    tRiderResult Stats = {}; // of the above
    int ControlState = 0;
    int SurfaceType = -1;
    float BoostPowerBar = 0.0f, Speed = 0.0f;
    bool IsRidingFakie = false, HasWaited = false;
    int RaceRanking = 0;
    int FinishTime = -1, RaceTime = 0; // hundredths of a second
    float DistanceLeft = 0.0f, TotalPathDistance = 0.0f;
    tHUDPlayer* Entry = 0;
};

struct cHUDAI {
    float EventTimer = 0.0f; // the seconds since the start, or in showoff those left; in the countdown 120 for each, below 0
    int CurrentAIState = AIS_Race;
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
class cHUDFont;
struct cHUDGame {
    cHUDBoarder* getRider(int index) { return &Riders[index]; }
    tHUDView* getView(int index) { return &Views[index]; }
    tHUDView* getCurrentView() { return &Views[0]; }
    int getHUDDetail() const { return HUD_DETAIL_HIGH; }
    cHUDAI* AI = 0;
    cHUDOverlayMan* OverlayMan = 0;
    cHUDFont* TitleFont = 0;
    cHUDFont* MenuFont = 0;
    int NumViews = 1, CurrentView = 0;
    tHUDView Views[1];
    cHUDBoarder Riders[kMaxHUDRiders]; // the first is who the display is about
};

// ---- What is raced, and how it went

struct tHUDRoster {
    int Mode = kGameModePracticeRace;
    int Track = kVenueNone;
    bool NoPoints = false; // ONLINE: a time challenge
    int Laps = 1;
    int NumPlayers = 1;
    tHUDPlayer Players[kMaxHUDRiders];
};
struct tHUDResults {
    int Places[kMaxHUDRiders] = {}; // who is in each row,
    int Ranks[kMaxHUDRiders] = {};  // and their place
    int Times[kMaxHUDRiders] = {};
    int Points[kMaxHUDRiders] = {};
    tRiderResult Stats = {}; // the player's
};
struct cHUDGameData {
    tHUDRoster* getRoster() { return &Roster; }
    tHUDResults* getResults() { return &Results; }
    tHUDRoster Roster;
    tHUDResults Results;
    bool IsMetric = false, IsNewRecord = false;
    const int* MedalPoints = 0; // for gold, silver and bronze in a showoff; 0 without medals
    unsigned short CourseName[kTextSize] = {};
};
enum { kMedalGold = 0 };

// The paths, as the marks need them (path/pathsys.h).
struct tHUDPath {
    float BaseDistanceLeft = 0.0f;
    int NumEvents = 0;
    tPathEventNode* Events = 0;
};
struct cHUDPaths {
    tHUDPath* getMainPath() { return &Main; }
    int NumTrackPaths = 0;
    std::vector<tHUDPath> TrackPaths;
    std::vector<std::vector<tPathEventNode>> Events;
    tHUDPath Main;
};

// ---- What is to be heard of it, for the game's sounds (cBXAudio)

class cHUDAudio {
public:
    void PlayPointsCount() { Heard.push_back(kHUDSound_PointsCount); }
    void PlayBoostSectionFull() { Heard.push_back(kHUDSound_BoostSection); }
    void PlayMeterPart(int part) { Heard.push_back(kHUDSound_MeterPart + part); }
    void CountdownBeep() { Heard.push_back(kHUDSound_CountdownBeep); }
    void SayTenSecondsLeft() { Heard.push_back(kHUDSound_TenSeconds); }
    void PlayMenuMove() { Heard.push_back(kHUDSound_MenuMove); }
    void PlayMenuSelect() { Heard.push_back(kHUDSound_MenuSelect); }
    void SayResultsScreen() { Heard.push_back(kHUDSound_Results); }
    std::vector<int> Heard;
};

// ---- Drawing

enum { GM_BLEND_ALPHA, GM_CLAMP_EDGE, GM_DEPTHTEST_GEQUAL, GM_DEPTHTEST_GREATER, GM_ALPHATEST_NONE, GM_ALPHATEST_GREATER };
class cHUDGraphicsMan {
public:
    void SetDrawLayer(int layer) { Layer = layer; }
    int getDrawLayer() const { return Layer; }
    void SetTexture(int id, int) { Texture = id; }
    // The display is drawn over the finished picture, always the same way.
    void SetBlendMode(int) {}
    void SetTextureClamp(int) {}
    void SetPixelTest(int, int, float) {}
    void SetDepthMask(int) {}

    int Layer = 0, Texture = -1;
    std::vector<online::HudQuad> Quads;
    std::optional<online::HudButton> Button = {}; // that what is drawn now shows (drawPicture)
};

// The renderer of rectangles (render/2drender.h).
class c2DRender {
public:
    void setColour(const tARGB& colour) { Colour = colour; }
    void setColour(float a, float r, float g, float b) { Colour = tARGB(a, r, g, b); }
    void drawRect(float x, float y, float w, float h);
    void drawLine(float x1, float y1, float x2, float y2);
    void drawTexturedRect(float x, float y, float w, float h, float top, float left, float right, float bottom);
    void drawRotatedTexturedRect(float, float, float, float, float, float, float, float) {} // none of these pictures lies on its side
    tARGB Colour;
};

class cHUDFont {
public:
    explicit cHUDFont(const Letters& letters) : Glyphs(&letters), MaxCharHeight(static_cast<int>(letters.Height())) {}
    void text(float x, float y, const unsigned short* str, float scale);
    void textShadowed(float scale, float x, float y, const char* str);
    void textShadowed(float scale, float x, float y, const unsigned short* str);
    void textShadowed(float x, float y, const unsigned short* str) { textShadowed(1.0f, x, y, str); }
    int textExtent(const char* str, tRect* rect, float scale) const;
    int textExtent(const unsigned short* str, tRect* rect, float scale) const;
    const Letters* Glyphs;
    int MaxCharHeight;
};

// A picture's record (descriptive name).
struct tOverlayPicture {
    int Id = 0; // its tOverlayPictureId; descriptive name
    int TextureId = -1; // the texture; descriptive name
    float Width = 0.0f; // width and height; descriptive name
    float Height = 0.0f; // descriptive name
    float TexTop = 0.0f; // the texture coordinates: top, left, right, bottom; descriptive name
    float TexLeft = 0.0f; // descriptive name
    float TexRight = 0.0f; // descriptive name
    float TexBottom = 0.0f; // descriptive name
};
// A digit of a number drawn out of pictures (descriptive name).
struct tDigitShape {
    int Picture = 0;
    float Width = 0.0f;
    float Height = 0.0f;
};
void setupPictures(int numb, int num2, int blay, int tlay, int trak, int bost, int wrm1, int wrm2, int wrm3);

// ---- Everything of one display

struct cHUDAppMan {
    cHUDAppMan(const Letters& title, const Letters& menu) : Title(title), Menu(menu)
    {
        Race.AI = &AI;
        Race.OverlayMan = &Overlays;
        Race.TitleFont = &Title;
        Race.MenuFont = &Menu;
        Race.Views[0].Boarder = &Race.Riders[0];
        for (int i = 0; i < kMaxHUDRiders; i++) {
            Race.Riders[i].Entry = &GameData.Roster.Players[i];
        }
    }
    cHUDAppMan(const cHUDAppMan&) = delete;
    void operator=(const cHUDAppMan&) = delete;
    void enter() { TheAppMan = this; }
    cHUDGame* getGame() { return &Race; }

    cHUDGame Race;
    cHUDAI AI;
    cHUDOverlayMan Overlays;
    cHUDGraphicsMan Graphics;
    c2DRender Shapes;
    cHUDFont Title, Menu;
    cHUDGameData GameData;
    cHUDPaths Paths;
    cHUDAudio Audio;
    cRandom Random; // for the backdrop
    tOverlayPicture Pictures[kNumOverlayPictures];
    tDigitShape Digits[10], AltDigits[10];
    std::vector<std::vector<unsigned short>> Texts; // by their number, each with its end

    float Margin = 0.0f; // how much further than 640 the picture reaches on each side
    unsigned Pressed = 0; // of the pad's buttons

    static thread_local cHUDAppMan* TheAppMan; // a loading screen is up while the race display is being read
};

// The copies' names for these.
#define cAppMan cHUDAppMan
#define cBoarder cHUDBoarder
#define cAI cHUDAI
#define cGame cHUDGame
#define cFont cHUDFont
#define tGameView tHUDView
#define cEventPath tHUDPath
#define tRaceRoster tHUDRoster
#define tRaceResults tHUDResults
#undef gGameData
#undef gPaths
#undef gpBXAudio
#undef gApplication
#undef gGraphicsMan
#define gApplication (*cAppMan::TheAppMan)
#define gShapeRenderer (cAppMan::TheAppMan->Shapes)
#define gGraphicsMan (cAppMan::TheAppMan->Graphics)
#define gGameData (cAppMan::TheAppMan->GameData)
#define gPaths (cAppMan::TheAppMan->Paths)
#define gpBXAudio (&cAppMan::TheAppMan->Audio)

inline float port_ui_margin() { return cAppMan::TheAppMan->Margin; }
inline unsigned int BXrand() { return cAppMan::TheAppMan->Random.random(); }
const unsigned short* appText(int id);
int getShowoffMedal(int points, const int* goals); // main/raceprogress.cpp, of the goals that are told

// ---- util/bxustr.h

int textLength(const unsigned short* string);
unsigned short* copyText(unsigned short* dest, const unsigned short* src);
unsigned short* widenText(unsigned short* dest, const char* src);
void appendText(unsigned short* dest, const unsigned short* src);
void formatText(unsigned short* dest, const unsigned short* format, ...);
void usprintf(unsigned short* dest, const char* format, ...); // USTR_asciisprintf
// Knows %d, %02d, %c, %s with a text of 16-bit letters, and %%; writes no more than kTextSize.
void USTR_vsprintf(unsigned short* dest, const unsigned short* format, va_list args);

// ---- ui/overlayman.h

enum { kDidNotFinishTime = 50000, kLongestShownTime = 359999 };
enum { PAD_UP = 1, PAD_DOWN = 2, PAD_X = 4 };
enum { WRAPPED_CENTRE_SHORT = 0x1, WRAPPED_UP_TO_Y = 0x2, WRAPPED_MENU_FONT = 0x4 };
#define COLOUR_WHITE tARGB(1.0f, 1.0f, 1.0f, 1.0f)
#define COLOUR_YELLOW tARGB(1.0f, 1.0f, 0.8235294f, 0.0f)

inline const tARGB kWhite = COLOUR_WHITE, kYellow = COLOUR_YELLOW;

class cScreenOverlay {
public:
    virtual ~cScreenOverlay() {}
    virtual void renderBack() {}
    virtual void renderFront() {}
    virtual void updateOverlay() {}
    virtual void onShow(int) {}
    void playMoveSound() { gpBXAudio->PlayMenuMove(); }
    void playConfirmSound() { gpBXAudio->PlayMenuSelect(); }
    int getPressed(int) { return cAppMan::TheAppMan->Pressed; }
};
inline tOverlayPicture* getOverlayPicture(cScreenOverlay*, int index) { return &cAppMan::TheAppMan->Pictures[index]; }
void formatTime(int time, unsigned short* out);
void drawWrappedText(const char* text, float x, float y, float width, float scale, const tARGB& colour, int flags);
void drawNumber(cScreenOverlay* overlay, int font, int value, int flags, float x, float y, float width, float height, float drop);
void drawPicture(cScreenOverlay* overlay, int picture, float x, float y, int flags, float width, float height);
struct tPopLine;
void drawPopLines(cScreenOverlay* overlay, tPopLine* lines, int flags, float x, float y);

} // namespace ssx::online::ssx1::hud
