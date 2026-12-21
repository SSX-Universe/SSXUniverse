// Copied from SSX 3 (the decomp's src/visualfx/visualeffectsman.cpp).
#include "common.h"
#include "visualfx/visualeffectsman.h"
#include "outside.h"
#include "visualfx/lightglow.h"
#include "render/graphicsman.h"
#include "render/depthfog.h"
#include "render/screentint.h"
#include "visualfx/renderstateman.h"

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

void cVisualEffectsMan::commonUpdate(eRenderStateQueryId id)
{
    cGraphicsMan* gm = GrMan;

    if (!cDepthFog::m_OverrideWP) {
        cDepthFog::m_Density = cRenderStateMan::FogDensity(id);
        cDepthFog::m_Exponent = 1;
        cDepthFog::m_NearPlane = cRenderStateMan::FogNear(id);
        cDepthFog::m_FarPlane = cRenderStateMan::FogFar(id);
        cDepthFog::m_Colour = cRenderStateMan::fogColour(id);
    }

    if (!cScreenTint::m_OverrideWP) {
        cScreenTint::m_ColourR = cRenderStateMan::ScreenTintScaleR(id);
        cScreenTint::m_ColourG = cRenderStateMan::ScreenTintScaleG(id);
        cScreenTint::m_ColourB = cRenderStateMan::ScreenTintScaleB(id);
        cScreenTint::m_FillR = cRenderStateMan::ScreenTintOffsetR(id);
        cScreenTint::m_FillG = cRenderStateMan::ScreenTintOffsetG(id);
        cScreenTint::m_FillB = cRenderStateMan::ScreenTintOffsetB(id);
        cScreenTint::LightningChance() = cRenderStateMan::LightningChance(id);
        cScreenTint::LightningEnable() = SSXApp->getGame()->getReplay()->isRecordingOrGamePlayback();
    }

    if (!cLightGlow::m_OverrideWP) {
        cLightGlow::m_PS2MinIntensity = cRenderStateMan::LightGlowCutoff(id);
        cLightGlow::m_PS2ModIntensity = cRenderStateMan::LightGlowCutoffScale(id);
        cLightGlow::m_PS2CopyIntensity = cRenderStateMan::LightGlowCopyIntensity(id);
        cLightGlow::m_PS2FrameSrcScale = cRenderStateMan::LightGlowSourceIntensity(id);
        cLightGlow::m_PS2FrameDstScale = cRenderStateMan::LightGlowFrameIntensity(id);
        cLightGlow::m_PS2IntensityTex2 = cRenderStateMan::LightGlowBlend2(id);
        cLightGlow::m_PS2IntensityTex3 = cRenderStateMan::LightGlowBlend3(id);
    }

    gm->m_isInNIS[id] = cRenderStateMan::m_inNIS;
    gm->m_SnowSparkleDensity[id] = cRenderStateMan::SnowSparkleDensity(id);
    gm->m_DrawDistance[id] = cRenderStateMan::DrawDistance(id);
    gm->m_FogDensity[id] = cRenderStateMan::FogDensity(id);
    gm->m_FogColourR[id] = cRenderStateMan::FogColourR(id);
    gm->m_FogColourG[id] = cRenderStateMan::FogColourG(id);
    gm->m_FogColourB[id] = cRenderStateMan::FogColourB(id);
    gm->m_FogNear[id] = cRenderStateMan::FogNear(id);
    gm->m_FogFar[id] = cRenderStateMan::FogFar(id);
    gm->m_ScreenTintScaleR[id] = cRenderStateMan::ScreenTintScaleR(id);
    gm->m_ScreenTintScaleG[id] = cRenderStateMan::ScreenTintScaleG(id);
    gm->m_ScreenTintScaleB[id] = cRenderStateMan::ScreenTintScaleB(id);
    gm->m_ScreenTintOffsetR[id] = cRenderStateMan::ScreenTintOffsetR(id);
    gm->m_ScreenTintOffsetG[id] = cRenderStateMan::ScreenTintOffsetG(id);
    gm->m_ScreenTintOffsetB[id] = cRenderStateMan::ScreenTintOffsetB(id);
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int cLightGlow::m_Texture = 0;

} // namespace ssx::online::ssx3::game
