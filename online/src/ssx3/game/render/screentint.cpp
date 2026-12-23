// Copied from SSX 3 (the decomp's src/render/screentint.cpp).
#include "common.h"
#include "bx/bxvertex.h"
#include "render/graphicsman.h"
#include "outside.h"
#include "render/screentint.h"
#include "visualfx/fxworld.h" // ONLINE: the effects' random numbers, never the ride's
#include "bx/bxutil.h"

namespace ssx::online::ssx3::game {

int cScreenTint::m_Enable = 1;
int cScreenTint::m_OverrideWP = 0;
int cScreenTint::m_DisplayValues = 1;
float cScreenTint::m_ColourR = 1.0f;
float cScreenTint::m_ColourG = 1.0f;
float cScreenTint::m_ColourB = 1.0f;
float cScreenTint::m_FillR = 0.0f;
float cScreenTint::m_FillG = 0.0f;
float cScreenTint::m_FillB = 0.0f;
float cScreenTint::m_XNColourR = 1.0f;
float cScreenTint::m_XNColourG = 1.0f;
float cScreenTint::m_XNColourB = 1.0f;
float cScreenTint::m_XNLerp = 0.0f;
int cScreenTint::m_LightningEnable = 1;
int cScreenTint::m_FrameId = -1;
float cScreenTint::m_LightningChance = 0.0f;
int cScreenTint::m_LightningFadeIn = 2;
int cScreenTint::m_LightningFadeOut = 2;
int cScreenTint::m_LightningFadeIn2 = 2;
int cScreenTint::m_LightningFadeIn3 = 7;
float cScreenTint::m_LightningScale = 0.4f;
float cScreenTint::m_LightningScale2 = 1.0f;
float cScreenTint::m_LightningScale3 = 0.5f;
float cScreenTint::m_LightningColourR = 1.584f;
float cScreenTint::m_LightningColourG = 1.905f;
float cScreenTint::m_LightningColourB = 1.998f;
float cScreenTint::m_LightningColour2R = 0.3333f;
float cScreenTint::m_LightningColour2G = 0.43f;
float cScreenTint::m_LightningColour2B = 1.99f;
float cScreenTint::m_LightningColour3R = 0.75f;
float cScreenTint::m_LightningColour3G = 0.75f;
float cScreenTint::m_LightningColour3B = 2.0f;
int cScreenTint::m_GammaEnable = 1;
float cScreenTint::m_GammaPower = 1.0f;
float cScreenTint::m_GammaColourR = 1.0f;
float cScreenTint::m_GammaColourG = 1.0f;
float cScreenTint::m_GammaColourB = 1.0f;
float cScreenTint::m_GammaFillR = 0.0f;
float cScreenTint::m_GammaFillG = 0.0f;
float cScreenTint::m_GammaFillB = 0.0f;
int cScreenTint::m_OldGammaEnable = 1;
float cScreenTint::m_OldGammaPower = 0.0f;
float cScreenTint::m_OldGammaColourR = 0.0f;
float cScreenTint::m_OldGammaColourG = 0.0f;
float cScreenTint::m_OldGammaColourB = 0.0f;
float cScreenTint::m_OldGammaFillR = 0.0f;
float cScreenTint::m_OldGammaFillG = 0.0f;
float cScreenTint::m_OldGammaFillB = 0.0f;
int cScreenTint::m_lightningFrame = -1;
float cScreenTint::m_lightningBrightness = 0.0f;
float cScreenTint::m_redColour = 0.0f;
float cScreenTint::m_greenColour = 0.0f;
float cScreenTint::m_blueColour = 0.0f;
int cScreenTint::m_blendMode = 0;
float cScreenTint::m_flashDistance = 0.0f;
int cScreenTint::m_timeTillThunder = -1;

// Starts a lightning flash at random, and steps the current one: fade in, hold, second colour, fade out.
void cScreenTint::update()
{
    if (!tickFrame60()) { // PORT: flashes and thunder are counted in 60ths of a second
        return;
    }
    if (m_LightningEnable) {
        if (m_timeTillThunder > 0) {
            m_timeTillThunder--;
        }
        int frame = m_lightningFrame;
        if (frame < 0) {
            if (FXRand(1.0f) < m_LightningChance * m_LightningChance) {
                DoLightningFlash(FXRand(0.02f, 2.0f) * 100000.0f);
            }
            return;
        }
        if (m_FrameId < 0 || m_FrameId > m_LightningFadeIn + m_LightningFadeOut + m_LightningFadeIn2 + m_LightningFadeIn3) {
            m_lightningFrame = frame + 1;
        } else {
            m_lightningFrame = m_FrameId;
        }
        if (m_lightningFrame <= m_LightningFadeIn) {
            m_lightningBrightness = (float)m_lightningFrame / (float)m_LightningFadeIn * m_LightningScale;
            m_redColour = m_LightningColourR;
            m_greenColour = m_LightningColourG;
            m_blueColour = m_LightningColourB;
            m_blendMode = 5;
        } else if (m_lightningFrame <= m_LightningFadeIn + m_LightningFadeOut) {
            m_lightningBrightness = m_LightningScale;
            m_redColour = m_LightningColourR;
            m_greenColour = m_LightningColourG;
            m_blueColour = m_LightningColourB;
            m_blendMode = 5;
        } else if (m_lightningFrame <= m_LightningFadeIn + m_LightningFadeOut + m_LightningFadeIn2) {
            m_lightningBrightness = m_LightningScale2;
            m_redColour = m_LightningColour2R;
            m_greenColour = m_LightningColour2G;
            m_blueColour = m_LightningColour2B;
            m_blendMode = 5;
        } else if (m_lightningFrame <= m_LightningFadeIn + m_LightningFadeOut + m_LightningFadeIn2 + m_LightningFadeIn3) {
            m_lightningBrightness =
                (1.0f - ((float)m_lightningFrame - (float)m_LightningFadeIn - (float)m_LightningFadeOut - (float)m_LightningFadeIn2) / (float)m_LightningFadeIn3) *
                m_LightningScale3;
            m_redColour = m_LightningColour3R;
            m_greenColour = m_LightningColour3G;
            m_blueColour = m_LightningColour3B;
            m_blendMode = 5;
        } else {
            m_lightningFrame = -1;
            m_lightningBrightness = 0.0f;
            m_redColour = m_ColourR;
            m_greenColour = m_ColourG;
            m_blueColour = m_ColourB;
            m_blendMode = 5;
        }
    }
}

// Starts a lightning flash at the given distance; the thunder follows after a delay that grows with it.
void cScreenTint::DoLightningFlash(float distance)
{
    if (m_LightningEnable) {
        m_lightningFrame = 0;
        m_lightningBrightness = 0.0f;
        m_flashDistance = distance;
        m_timeTillThunder = (int)(distance * 0.0018072289f); // 0.6 / 332
    }
}

// True once per lightning: a thunder clap is queued when lightning is on and none is pending.
bool cScreenTint::PlayThunder()
{
    if (m_LightningEnable && m_timeTillThunder == 0) {
        m_timeTillThunder = -1;
        return true;
    }
    return false;
}

// Draws the lightning flash as a quad over the view (the left or right half of the screen with two views).
void cScreenTint::render()
{
    bool lightning = false;
    if (m_LightningEnable && m_lightningBrightness != 0.0f) {
        lightning = true;
    }
    if (lightning) {
        cGraphicsMan* graphics = GrMan;
        graphics->PushDrawState();
        graphics->PushViewport();
        graphics->PushView();
        graphics->IdentityView();
        float width;
        float left;
        if (graphics->mNumViews == 1) {
            width = 640.0f;
            left = 0.0f;
        } else {
            width = 320.0f;
            left = 0.0f;
            if (graphics->mViewIndex != 0) {
                left = width;
            }
        }
        graphics->SetViewportOrthographic(left, 0.0f, width, 480.0f, 0.0f, 1.0f, false, false);
        graphics->SetDrawState(sDrawState::s_defaultDrawState);
        graphics->CurrentDrawState()->setDrawLayer(5);
        graphics->CurrentDrawState()->depthMaskMode(1);
        graphics->CurrentDrawState()->depthTestMode(2);
        graphics->CurrentDrawState()->alphaTestMode(0);
        graphics->CurrentDrawState()->alphaTestRef(20);
        graphics->CurrentDrawState()->blendMode(m_blendMode);
        graphics->SetTexture(-1, 0);

        // PORT: out to the sides of a picture wider than the screen.
        const float x0 = left - (left == 0.0f ? port_ui_margin() : 0.0f);
        const float x1 = left + width + (left + width == 640.0f ? port_ui_margin() : 0.0f);
        tBxVertex verts[4];
        verts[0].p = t4Vector(x0, 0.0f, 0.0f, 1.0f);
        verts[1].p = t4Vector(x1, 0.0f, 0.0f, 1.0f);
        verts[2].p = t4Vector(x0, 480.0f, 0.0f, 1.0f);
        verts[3].p = t4Vector(x1, 480.0f, 0.0f, 1.0f);
        if (lightning) {
            int red = static_cast<int>(LightningRedColour() * 255.0f);
            int green = static_cast<int>(LightningGreenColour() * 255.0f);
            int blue = static_cast<int>(LightningBlueColour() * 255.0f);
            int alpha = static_cast<int>(m_lightningBrightness * 255.0f);
            for (int i = 0; i < 4; i++) {
                verts[i].r = red;
                verts[i].g = green;
                verts[i].b = blue;
                verts[i].a = alpha;
                verts[i].one = 1.0f;
            }
            graphics->DrawMenuStrip(4, verts, 0);
        }
        graphics->PopView();
        graphics->PopViewport();
        graphics->PopDrawState();
    }
}

} // namespace ssx::online::ssx3::game
