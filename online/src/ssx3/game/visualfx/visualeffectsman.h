// Copied from SSX 3 (the decomp's src/visualfx/visualeffectsman.h).
#ifndef VISUALFX_VISUALEFFECTSMAN_H
#define VISUALFX_VISUALEFFECTSMAN_H

#include "common.h"
#include "render/graphicsman.h"

namespace ssx::online::ssx3::game {

class cRenderToggles;
class cVisualEffectsTest;
class cLightGlow;
class cPlants;
class cDepthFog;
class cHeightFog;
class cDetailSystem;
class cScreenTint;
class cShadow;
class cSnowSurface;
class cBoardTrail;
class cFlags;
class cPowerUpFXToggles;
class cSnowfallToggles;
class cSplashToggles;
class cTube;
class cPathArrow;

// Owns the visual effect objects (PSP names and layout). The vtable pointer follows the members.
class cVisualEffectsMan {
public:
    cVisualEffectsMan();
    static cVisualEffectsMan* construct(); // the platform's manager
    virtual ~cVisualEffectsMan();
    // Called by cVisualEffectsObjNode's update and render.
    virtual void update() = 0;
    virtual void render() = 0;
    // Copies the render state settings into the effect statics and the graphics manager.
    void commonUpdate(eRenderStateQueryId id);

    /* 0x00 */ cRenderToggles* m_RenderToggles;
    /* 0x04 */ cVisualEffectsTest* m_VisualEffectsTest;
    /* 0x08 */ cLightGlow* m_LightGlow;
    /* 0x0C */ cPlants* m_Plants;
    /* 0x10 */ cDepthFog* m_DepthFog;
    /* 0x14 */ cHeightFog* m_HeightFog;
    /* 0x18 */ cDetailSystem* m_DetailSystem;
    /* 0x1C */ cScreenTint* m_ScreenTint;
    /* 0x20 */ cShadow* m_Shadow;
    /* 0x24 */ cSnowSurface* m_SnowSurface;
    /* 0x28 */ cBoardTrail* m_BoardTrail;
    /* 0x2C */ cFlags* m_Flags;
    /* 0x30 */ cPowerUpFXToggles* m_PowerUpFXToggles;
    /* 0x34 */ cSnowfallToggles* m_SnowfallToggles;
    /* 0x38 */ cSplashToggles* m_SplashToggles;
    /* 0x3C */ cTube* m_Tube;
    /* 0x40 */ cPathArrow* m_PathArrow;
    /* 0x44 */ // vtable pointer
};

// The PS2 implementation. Size 0x48.
class cPS2VisualEffectsMan : public cVisualEffectsMan {
public:
    cPS2VisualEffectsMan();
    virtual ~cPS2VisualEffectsMan();
    virtual void update();
    virtual void render();
};

// Set by the constructor (PSP name).
extern cVisualEffectsMan* gVisualEffectsMan;

// Inline bodies (their out-of-line copies are in inline/visualeffectsman_2F8310).
inline cVisualEffectsMan::~cVisualEffectsMan()
{
}

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_VISUALEFFECTSMAN_H */
