// Copied from SSX 3 (the decomp's src/visualfx/lightglow.h).
#ifndef VISUALFX_LIGHTGLOW_H
#define VISUALFX_LIGHTGLOW_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

// The light glow effect. Only the members used by decompiled code are declared.
class cLightGlow : public cVisualEffect {
public:
    static int& OverrideWP() { return m_OverrideWP; }
    static float& PS2CopyIntensity() { return m_PS2CopyIntensity; }
    static float& PS2FrameDstScale() { return m_PS2FrameDstScale; }
    static float& PS2FrameSrcScale() { return m_PS2FrameSrcScale; }
    static float& PS2IntensityTex2() { return m_PS2IntensityTex2; }
    static float& PS2IntensityTex3() { return m_PS2IntensityTex3; }
    static float& PS2MinIntensity() { return m_PS2MinIntensity; }
    static float& PS2ModIntensity() { return m_PS2ModIntensity; }
    static int& Enable() { return m_Enable; }
    static int& Texture() { return m_Texture; } // PSP name
    static int m_Texture;
    static int m_Enable;
    static int m_OverrideWP;
    static int m_PS2CaptureSize;
    static float m_PS2MinIntensity;
    static float m_PS2ModIntensity;
    static float m_PS2CopyIntensity;
    static float m_PS2FrameSrcScale;
    static float m_PS2FrameDstScale;
    static float m_PS2IntensityTex0;
    static float m_PS2IntensityTex1;
    static float m_PS2IntensityTex2;
    static float m_PS2IntensityTex3;
    static float m_PS2JitterTex;
    static int m_PS2ShowTextures;
    static float m_Size;
    static float m_Cutoff;
    static float m_ColourPower;
    static float m_ColourScale;
    static float m_ColourAmbient;
    static float m_SizePower;
    static float m_SizeScale;
    static float m_SizeAmbient;
    static float m_FadeRate;
    static int m_ClearAlpha;
    static float m_IntensityR;
    static float m_IntensityG;
    static float m_IntensityB;
    static float m_IntensityA;
    static float m_IntensityScale;
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_LIGHTGLOW_H */
