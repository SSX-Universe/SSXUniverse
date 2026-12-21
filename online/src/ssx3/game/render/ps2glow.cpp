// Copied from SSX 3 (the decomp's src/render/ps2glow.cpp).
#include "common.h"
#include "render/ps2graphicsman.h"
#include "outside.h"
#include "eamath.h"
#include "render/bxps2tex.h"
#include "render/depthfog.h"
#include "visualfx/lightglow.h"

namespace ssx::online::ssx3::game {

// The inputs BuildDepthFogTable last built each view's table from; it returns early when none has changed.
extern int gGlowFogTableBuilt[2];   // 1 once the view's table has been built
extern int gGlowNearIndex[2];   // near index
extern int gGlowFarIndex[2];   // far index
extern int gGlowFogColour[2];   // fog colour (red, green, blue bytes)
extern int gGlowFogExponent[2];   // exponent
extern float gGlowFogDensity[2]; // density

void cPS2GraphicsMan::CopyFogSettings(int index)
{
    tDepthFogState* state = &DepthFogStates[index];
    state->NearPlane = cDepthFog::NearPlane();
    state->FarPlane = cDepthFog::FarPlane();
    state->Exponent = cDepthFog::Exponent();
    state->Density = cDepthFog::Density();
    state->Colour = cDepthFog::Colour();
}

extern char gDepthFogTables[]; // the depth fog tables, 1KB per view

void cPS2GraphicsMan::CopyGlowSettings(int index)
{
    tLightGlowState* state = &LightGlowStates[index];
    state->MinIntensity = cLightGlow::PS2MinIntensity();
    state->ModIntensity = cLightGlow::PS2ModIntensity();
    state->CopyIntensity = cLightGlow::PS2CopyIntensity();
    state->FrameSrcScale = cLightGlow::PS2FrameSrcScale();
    state->FrameDstScale = cLightGlow::PS2FrameDstScale();
    state->IntensityTex2 = cLightGlow::PS2IntensityTex2();
    state->IntensityTex3 = cLightGlow::PS2IntensityTex3();
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int gGlowFogTableBuilt[2] = {0, 0};
int cLightGlow::m_Enable = 1;
int cLightGlow::m_OverrideWP = 0;
int cLightGlow::m_PS2CaptureSize = 8;
float cLightGlow::m_PS2MinIntensity = 1.0f;
float cLightGlow::m_PS2ModIntensity = 1.0f;
float cLightGlow::m_PS2CopyIntensity = 1.0f;
float cLightGlow::m_PS2FrameSrcScale = 1.0f;
float cLightGlow::m_PS2FrameDstScale = 1.0f;
float cLightGlow::m_PS2IntensityTex0 = 0.0f;
float cLightGlow::m_PS2IntensityTex1 = 0.0f;
float cLightGlow::m_PS2IntensityTex2 = 0.0f;
float cLightGlow::m_PS2IntensityTex3 = 0.0f;
float cLightGlow::m_PS2JitterTex = 2.0f;
int cLightGlow::m_PS2ShowTextures = 0;
float cLightGlow::m_Size = 1.0f;
float cLightGlow::m_Cutoff = 0.0f;
float cLightGlow::m_ColourPower = 1.0f;
float cLightGlow::m_ColourScale = 0.0f;
float cLightGlow::m_ColourAmbient = 0.0f;
float cLightGlow::m_SizePower = 1.0f;
float cLightGlow::m_SizeScale = 0.0f;
float cLightGlow::m_SizeAmbient = 0.0f;
float cLightGlow::m_FadeRate = 0.0f;
int cLightGlow::m_ClearAlpha = 255;
float cLightGlow::m_IntensityR = 0.299f;
float cLightGlow::m_IntensityG = 0.587f;
float cLightGlow::m_IntensityB = 0.114f;
float cLightGlow::m_IntensityA = 0.0f;
float cLightGlow::m_IntensityScale = 0.3333f;

} // namespace ssx::online::ssx3::game
