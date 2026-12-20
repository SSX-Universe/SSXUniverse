// What the race display's copies ask of the rest of the game, by the game's names. This file is ours, like ../outside.h:
// ../../hud.cpp makes a cHUDWorld for each display, fills it in before each step and puts it into HUDWorld before it calls
// the copies. What they draw ends up in cGraphicsMan's list of rectangles.
#ifndef FE_HUDWORLD_H
#define FE_HUDWORLD_H

#include "outside.h"

#include "ai/ridermetrix.h"
#include "fe/radarriderinfo.h"
#include "fe/textpictline.h"

#include <vector>

namespace ssx::online::ssx3::game {

class cFont;

// 16-bit strings (ustr.h)
using ::strcpy;
static inline unsigned short* strcpy(unsigned short* dest, const unsigned short* source)
{
    for (unsigned short* d = dest; (*d = *source) != 0; d++, source++) {
    }
    return dest;
}
static inline unsigned short* strcpy(unsigned short* dest, const char* source)
{
    for (unsigned short* d = dest; (*d = static_cast<unsigned char>(*source)) != 0; d++, source++) {
    }
    return dest;
}

// (util/menu.h)
struct tRect {
    tRect() {}
    tRect(float x, float y, float w, float h) : X(x), Y(y), W(w), H(h) {}
    float X, Y, W, H;
};

// (bx/bxvertex.h)
struct tBxVertex {
    float u, v, one, pad;
    unsigned int r, g, b, a;
    t4Vector p;
};

// A picture: a part of a sheet (ui/uiengine.h).
class cTextureElement {
public:
    cTextureElement() : mSourceShape(-1), mWidth(1.0f), mHeight(1.0f), mTop(0.0f), mLeft(0.0f), mRight(1.0f), mBottom(1.0f), mHashID(0) {}
    int mSourceShape;
    float mWidth, mHeight;
    float mTop, mLeft, mRight, mBottom;
    unsigned int mHashID;
    bool Used = false; // whether anything looked for it
};

// Of the drawing only the layer and the picture matter here: the engine draws everything as the HUD wants it.
struct sDrawState {
    int getDrawLayer() const { return Layer; }
    void setDrawLayer(int layer) { Layer = layer; }
    void depthTestMode(int) {}
    void alphaTestMode(int) {}
    void alphaTestRef(int) {}
    void blendMode(int) {}
    struct {
        int m_texid[1] = { -1 };
    } m_textureState;
    int Layer = 0;
    static const sDrawState s_defaultDrawState;
};
inline const sDrawState sDrawState::s_defaultDrawState;

struct tHUDQuad {
    int Texture; // -1 for none
    float X, Y, W, H;
    float U0, V0, U1, V1;
    tARGB Colour;
    int Layer;
};

class cGraphicsMan {
public:
    static constexpr int kNothing = -2; // a texture that isn't there: nothing is drawn

    sDrawState* CurrentDrawState() { return m_pCurrentDrawState; }
    void PushDrawState() { Kept.push_back(State); }
    void PopDrawState()
    {
        State = Kept.back();
        Kept.pop_back();
    }
    void PushView() {}
    void PopView() {}
    void SetView(const t4Matrix&) {}
    void SetDrawLayer(int layer) { State.Layer = layer; }
    void SetTexture(int texture, int) { State.m_textureState.m_texid[0] = texture; }
    void SetViewportOrthographic(float x, float, float, float, float, float, bool, bool) { Shift = -x; }
    void DrawMenuStrip(int numVertices, const tBxVertex* vertices, int); // every four of them a rectangle
    void DrawString3D(const cFont& font, float x, float y, const char* text, float scaleX, float scaleY, float scaleU, float scaleV,
                      const tARGB& colour, float z);
    void DrawString3D(const cFont& font, float x, float y, const unsigned short* text, float scaleX, float scaleY, float scaleU, float scaleV,
                      const tARGB& colour, float z);
    void Add(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, const tARGB& colour);

    sDrawState State;
    sDrawState* const m_pCurrentDrawState = &State;
    std::vector<sDrawState> Kept;
    float Shift = 0.0f;
    std::vector<tHUDQuad> Quads;
};

// The pictures and writing of the overlays (ui/uiengine.h).
class cUIEngine {
public:
    struct tTextureBank {
        std::vector<cTextureElement> Elements;
        bool Missing = false; // whether something was looked for that isn't there
        cTextureElement Nothing;
        cTextureElement* getElementByHashname(unsigned int hash)
        {
            for (cTextureElement& e : Elements) {
                if (e.mHashID == hash) {
                    e.Used = true;
                    return &e;
                }
            }
            Missing = true;
            return &Nothing;
        }
    } mTextureBank;
    cTextureElement* getElement(unsigned int hash) { return mTextureBank.getElementByHashname(hash); }
};

class cUIState {
public:
    cUIState(cUIEngine* engine) : mpEngine(engine) {}
    virtual ~cUIState() {}
    virtual int handleEvent(int, void*) { return 0; }
    virtual void onCreateScreen() {}
    virtual void onUpdate() {}
    virtual void onRender2D() {}
    cUIEngine* mpEngine;
};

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
};

struct tBEOptionDB {
    int iHUDDetail = 0; // 0 for all, 1 for less, 2 for nothing
    int iLanguage = 0;
    int iUseMetricUnits = 0;
    bool bMilliseconds = false; // the port's
};

// The song that plays, by its name and who made it. Empty for none.
struct tHUDSong {
    char Name[96], Artist[96], Album[96];
};

struct tHUDLayout; // fe/ovstatehud.h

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
    tRadarMarker RadarMarkers[2] = { { 0, 0.0f }, { 2, 0.0f } };
    int TrackerShown = 0;
    tHUDPictureDB TextPictDB[10];
};
extern cHUDWorld* HUDWorld; // whose turn it is

// The port's ps2/ui.h and ps2/cheats.h
static inline float port_ui_margin() { return HUDWorld->Margin; }
static inline bool port_time_milliseconds() { return HUDWorld->Options.bMilliseconds; }
void port_time_text(int ms, char* text, size_t size);

} // namespace ssx::online::ssx3::game

#endif // FE_HUDWORLD_H
