// Copied from SSX 3 (the decomp's src/visualfx/visualeffectsman.cpp).
#include "common.h"
#include "visualfx/visualeffectsman.h"
#include "outside.h"
#include "visualfx/lightglow.h"
#include "render/graphicsman.h"
#include "render/depthfog.h"
#include "render/screentint.h"

namespace ssx::online::ssx3::game {

// The PSP build calls the cGraphicsMan setters here; the PS2 build stores into the arrays directly.
cVisualEffectsMan::cVisualEffectsMan()
{
    m_RenderToggles = 0;
    m_VisualEffectsTest = 0;
    m_LightGlow = 0;
    m_Plants = 0;
    m_DepthFog = 0;
    m_HeightFog = 0;
    m_DetailSystem = 0;
    m_ScreenTint = 0;
    m_Shadow = 0;
    m_SnowSurface = 0;
    m_BoardTrail = 0;
    m_Flags = 0;
    m_PowerUpFXToggles = 0;
    m_SnowfallToggles = 0;
    m_SplashToggles = 0;
    m_Tube = 0;
    m_PathArrow = 0;
    gVisualEffectsMan = this;
    // ONLINE: cBoardTrail::Texture() = 0x37; comes with the board trails (TODO(drawing)).
    cLightGlow::Texture() = 0x30;

    cGraphicsMan* gm = GrMan;
    gm->m_SpecularTextureId[eRSCamera0] = 0x2E;
    gm->m_PatchSpecularTextureId[eRSCamera0] = 0x31;
    gm->m_RimTextureId[eRSCamera0] = 0x2F;
    gm->m_SnowSparkleTextureId[eRSCamera0] = 0x44;
    gm->m_isInNIS[eRSCamera0] = 0;
    gm->m_isInNIS[eRSCamera1] = 0;
    gm->m_SnowSparkleDensity[eRSCamera0] = 0.0f;
    gm->m_SnowSparkleDensity[eRSCamera1] = 0.0f;
    gm->m_DrawDistance[eRSCamera0] = 0.0f;
    gm->m_DrawDistance[eRSCamera1] = 0.0f;
    gm->m_FogDensity[eRSCamera0] = 0.0f;
    gm->m_FogDensity[eRSCamera1] = 0.0f;
    gm->m_FogColourR[eRSCamera0] = 0.0f;
    gm->m_FogColourR[eRSCamera1] = 0.0f;
    gm->m_FogColourG[eRSCamera0] = 0.0f;
    gm->m_FogColourG[eRSCamera1] = 0.0f;
    gm->m_FogColourB[eRSCamera0] = 0.0f;
    gm->m_FogColourB[eRSCamera1] = 0.0f;
    gm->m_FogNear[eRSCamera0] = 0.0f;
    gm->m_FogNear[eRSCamera1] = 0.0f;
    gm->m_FogFar[eRSCamera0] = 0.0f;
    gm->m_FogFar[eRSCamera1] = 0.0f;
    gm->m_ScreenTintScaleR[eRSCamera0] = 0.0f;
    gm->m_ScreenTintScaleR[eRSCamera1] = 0.0f;
    gm->m_ScreenTintScaleG[eRSCamera0] = 0.0f;
    gm->m_ScreenTintScaleG[eRSCamera1] = 0.0f;
    gm->m_ScreenTintScaleB[eRSCamera0] = 0.0f;
    gm->m_ScreenTintScaleB[eRSCamera1] = 0.0f;
    gm->m_ScreenTintOffsetR[eRSCamera0] = 0.0f;
    gm->m_ScreenTintOffsetR[eRSCamera1] = 0.0f;
    gm->m_ScreenTintOffsetG[eRSCamera0] = 0.0f;
    gm->m_ScreenTintOffsetG[eRSCamera1] = 0.0f;
    gm->m_ScreenTintOffsetB[eRSCamera0] = 0.0f;
    gm->m_ScreenTintOffsetB[eRSCamera1] = 0.0f;
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int cLightGlow::m_Texture = 0;

} // namespace ssx::online::ssx3::game
