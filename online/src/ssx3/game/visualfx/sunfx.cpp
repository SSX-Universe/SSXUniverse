// Copied from SSX 3 (the decomp's src/visualfx/sunfx.cpp).
#include "common.h"
#include "eamath.h"
#include "visualfx/lensfx.h"
#include "visualfx/renderstateman.h"
#include "render/graphicsman.h"
#include "confman/cmrender.h"

namespace ssx::online::ssx3::game {

// PORT: the next sprites fade by how much of the rectangle the depth buffer leaves in view (port/game/graphics_man.cpp).
void portSetVisibility(const tRect* rect, float z);

// The flare colours (PSP names; set up by the static initialiser func_002F6B88).
extern tARGB kLens0Colour;
extern tARGB kLens1Colour;
extern tARGB kLens2Colour;
extern tARGB kLens3Colour;
extern tARGB kLens4Colour;
extern tARGB kLens5Colour;
extern tARGB kLens6Colour;
extern tARGB kLens7Colour;
extern tARGB kLens8Colour;

cSunHalo::cSunHalo()
{
    mfOcclude = 0.0f;
    mbRequestZSample = 0;
    mbOnScreen = 0;
    InitLens();
}

// Sets up the nine flares.
void cSunHalo::InitLens()
{
    mNumLens = 0;

    mSunLens[0].mType = 1;
    mSunLens[0].mPosition = 1.3f;
    mSunLens[0].mScale = 0.04f;
    mSunLens[0].mColor = kLens0Colour;
    mNumLens++;

    mSunLens[1].mType = 3;
    mSunLens[1].mPosition = cfm_sav::Render_Halo_SUN_LENS1_kLens1Position;
    mSunLens[1].mScale = cfm_sav::Render_Halo_SUN_LENS1_kLens1Scale;
    mSunLens[1].mColor = kLens1Colour;
    mNumLens++;

    mSunLens[2].mType = 0;
    mSunLens[2].mPosition = 0.5f;
    mSunLens[2].mScale = 0.2f;
    mSunLens[2].mColor = kLens2Colour;
    mNumLens++;

    mSunLens[3].mType = 2;
    mSunLens[3].mPosition = cfm_sav::Render_Halo_SUN_LENS3_kLens3Position;
    mSunLens[3].mScale = cfm_sav::Render_Halo_SUN_LENS3_kLens3Scale;
    mSunLens[3].mColor = kLens3Colour;
    mNumLens++;

    mSunLens[4].mType = 0;
    mSunLens[4].mPosition = 0.0f;
    mSunLens[4].mScale = 0.04f;
    mSunLens[4].mColor = kLens4Colour;
    mNumLens++;

    mSunLens[5].mType = 0;
    mSunLens[5].mPosition = cfm_sav::Render_Halo_SUN_LENS5_kLens5Position;
    mSunLens[5].mScale = cfm_sav::Render_Halo_SUN_LENS5_kLens5Scale;
    mSunLens[5].mColor = kLens5Colour;
    mNumLens++;

    mSunLens[6].mType = 1;
    mSunLens[6].mPosition = cfm_sav::Render_Halo_SUN_LENS6_kLens6Position;
    mSunLens[6].mScale = cfm_sav::Render_Halo_SUN_LENS6_kLens6Scale;
    mSunLens[6].mColor = kLens6Colour;
    mNumLens++;

    mSunLens[7].mType = 3;
    mSunLens[7].mPosition = cfm_sav::Render_Halo_SUN_LENS7_kLens7Position;
    mSunLens[7].mScale = cfm_sav::Render_Halo_SUN_LENS7_kLens7Scale;
    mSunLens[7].mColor = kLens7Colour;
    mNumLens++;

    mSunLens[8].mType = 1;
    mSunLens[8].mPosition = cfm_sav::Render_Halo_SUN_LENS8_kLens8Position;
    mSunLens[8].mScale = cfm_sav::Render_Halo_SUN_LENS8_kLens8Scale;
    mSunLens[8].mColor = kLens8Colour;
    mNumLens++;
}

// Draws the flares along the line from the screen centre through the sun, each from one quarter of the flare
// texture, faded by the occlusion and the lens intensity.
void cSunHalo::RenderLens(tViewInfo& viewInfo)
{
    t2Vector center(cGraphicsMan::TheGraphicsMan->GetScreenWidth() * 0.5f,
                    cGraphicsMan::TheGraphicsMan->GetScreenHeight() * 0.5f);
    t2Vector screen(mScreenPosition);
    t2Vector dir = screen - center;
    cGraphicsMan::TheGraphicsMan->SetTexture(cGraphicsMan::TheGraphicsMan->getEffectTexMap(45), 0);
    for (int i = 0; i < mNumLens; i++) {
        t2Vector pos = center + dir * mSunLens[i].mPosition;
        tARGB colour(mSunLens[i].mColor);
        colour.A *= mfOcclude * cRenderStateMan::LensIntensity(eRSCamera0);
        t2Vector uv0;
        t2Vector uv1;
        switch (mSunLens[i].mType) {
        case 0:
            uv0 = t2Vector(0.0f, 0.0f);
            uv1 = t2Vector(0.5f, 0.5f);
            break;
        case 1:
            uv0 = t2Vector(0.5f, 0.0f);
            uv1 = t2Vector(1.0f, 0.5f);
            break;
        case 2:
            uv0 = t2Vector(0.0f, 0.5f);
            uv1 = t2Vector(0.5f, 1.0f);
            break;
        case 3:
            uv0 = t2Vector(0.5f, 0.5f);
            uv1 = t2Vector(1.0f, 1.0f);
            break;
        default:
            uv0 = t2Vector(0.0f, 0.0f);
            uv1 = t2Vector(0.5f, 1.0f);
            break;
        }
        t2Vector size(mSunLens[i].mScale * 300.0f, mSunLens[i].mScale * 300.0f);
        cGraphicsMan::TheGraphicsMan->DrawSprite(t4Vector(pos, 0.0f, 1.0f), size, uv0, uv1, colour);
    }
}

// Draws the sun sprite in the view's sun colour, faded by the occlusion, in screen space, then its flares.
void cSunHalo::Render(tViewInfo& viewInfo, int view)
{
    if (!mbOnScreen) {
        return;
    }
    eRenderStateQueryId id = view == 0 ? eRSCamera0 : eRSCamera1;
    mfOcclude = 1.0f; // PORT: the renderer fades the sun and its flares by what it samples as it draws
    tARGB colour;
    colour = tARGB(1.0f, cRenderStateMan::SunColorR(id), cRenderStateMan::SunColorG(id),
                   cRenderStateMan::SunColorB(id));
    colour.A *= mfOcclude * cRenderStateMan::SunIntensity(id);
    float radius = cRenderStateMan::SunRadius(id);
    int type = cRenderStateMan::SunType(id);
    if (radius == 1.0f) {
        radius = 320.0f;
    }
    if (colour.A <= 0.0f) {
        return;
    }
    cGraphicsMan* graphics = GrMan;
    graphics->PushDrawState();
    graphics->SetDefaultDrawState();
    graphics->PushViewport();
    graphics->SetViewportOrthographic(viewInfo.mViewRect.X, viewInfo.mViewRect.Y, viewInfo.mViewRect.W,
                                      viewInfo.mViewRect.H, 0.0f, 1.0f, true, false);
    graphics->PushView();
    graphics->SetView(t4Matrix::Identity);
    graphics->SetDepthMask(1);
    graphics->SetPixelTest(2, 0, 0x14);
    graphics->SetAlphaSort(0, 0);
    graphics->SetBlendMode(7);
    graphics->SetDrawLayer(8);
    graphics->SetTexture(graphics->getEffectTexMap(type + 51), 0);
    portSetVisibility(&mZRect, mZDist);
    t4Vector position(mScreenPosition.x, mScreenPosition.y, 0.0f, 1.0f);
    graphics->DrawSprite(position, t2Vector(radius, radius), t2Vector(0.0f, 0.0f), t2Vector(1.0f, 1.0f), colour);
    RenderLens(viewInfo);
    portSetVisibility(0, 0.0f);
    graphics->PopDrawState();
    graphics->PopView();
    graphics->PopViewport();
}

// Places the sun far along the view's sun direction from the camera and projects it: off screen, the halo is
// hidden; on screen, it asks for a Z buffer sample around the sun's screen position.
void cSunHalo::Process(tViewInfo& viewInfo, int view)
{
    cGraphicsMan* graphics = GrMan;
    if (cRenderStateMan::SunType(eRSCamera0) == -1) {
        mbOnScreen = 0;
        mbRequestZSample = 0;
        return;
    }
    float distance = viewInfo.mZFar - 500.0f;
    eRenderStateQueryId id = view == 0 ? eRSCamera0 : eRSCamera1;
    float yaw = deg2rad(cRenderStateMan::SunYawOffset(id));
    float pitch = deg2rad(cRenderStateMan::SunPitchOffset(id));
    float sinYaw;
    float cosYaw;
    float sinPitch;
    float cosPitch;
    if (yaw == 0.0f && pitch == 0.0f) {
        EA::Math::fSinCos(deg2rad(107.0f), sinYaw, cosYaw);
        EA::Math::fSinCos(deg2rad(16.0f), sinPitch, cosPitch);
    } else {
        EA::Math::fSinCos(yaw, sinYaw, cosYaw);
        EA::Math::fSinCos(pitch, sinPitch, cosPitch);
    }
    const t4Matrix& m = viewInfo.mViewMat;
    t4Vector camPos;
    {
        // Transform the negated view offset back to world space.
        camPos = -m.getOffset();
        t4Vector result = camPos;
        result.x = camPos.x * m.Matrix.M[0][0] + camPos.y * m.Matrix.M[0][1] + camPos.z * m.Matrix.M[0][2]
            + camPos.w * m.Matrix.M[0][3];
        result.y = camPos.x * m.Matrix.M[1][0] + camPos.y * m.Matrix.M[1][1] + camPos.z * m.Matrix.M[1][2]
            + camPos.w * m.Matrix.M[1][3];
        result.z = camPos.x * m.Matrix.M[2][0] + camPos.y * m.Matrix.M[2][1] + camPos.z * m.Matrix.M[2][2]
            + camPos.w * m.Matrix.M[2][3];
        result.w = camPos.x * m.Matrix.M[3][0] + camPos.y * m.Matrix.M[3][1] + camPos.z * m.Matrix.M[3][2]
            + camPos.w * m.Matrix.M[3][3];
        camPos = result;
    }
    camPos.w = 1.0f;
    t4Vector sunPos(cosYaw * cosPitch, sinYaw * cosPitch, sinPitch, 0.0f);
    sunPos *= distance;
    sunPos += camPos;
    if (graphics->GetOutCode(sunPos)) {
        mbOnScreen = 0;
        mbRequestZSample = 0;
        mfOcclude = 0.0f;
        return;
    }
    mbOnScreen = 1;
    mbRequestZSample = 1;
    mScreenPosition = graphics->GetScreenCoord(sunPos);
    mZRect.X = mScreenPosition.x - 8.0f;
    mZRect.Y = mScreenPosition.y - 8.0f;
    mZRect.W = 16.0f;
    mZRect.H = 16.0f;
    mZSRect = mZRect;
    mZSRect.X = bracket(0.0f, mZSRect.X, viewInfo.mViewRect.X + viewInfo.mViewRect.W - 16.0f);
    mZSRect.Y = bracket(0.0f, mZSRect.Y, viewInfo.mViewRect.X + viewInfo.mViewRect.H - 16.0f); // retail adds X here
    mZDist = mScreenPosition.z;
}

} // namespace ssx::online::ssx3::game
