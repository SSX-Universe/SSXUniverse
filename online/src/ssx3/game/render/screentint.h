// Copied from SSX 3 (the decomp's src/render/screentint.h).
#ifndef RENDER_SCREENTINT_H
#define RENDER_SCREENTINT_H

// Inline methods have out-of-line copies in inline/screentint_396D30 (#pragma implementation).

#include "common.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

// Screen tint and lightning flashes. Only the members decompiled so far are declared.
class cScreenTint : public cVisualEffect {
public:
    // Static accessors, in member order (their out-of-line copies are in src/inline units).
    static int& Enable() { return m_Enable; }
    static int& OverrideWP() { return m_OverrideWP; }
    static int& DisplayValues() { return m_DisplayValues; }
    static float& ColourR() { return m_ColourR; }
    static float& ColourG() { return m_ColourG; }
    static float& ColourB() { return m_ColourB; }
    static float& FillR() { return m_FillR; }
    static float& FillG() { return m_FillG; }
    static float& FillB() { return m_FillB; }
    static float& XNColourR() { return m_XNColourR; } // named after the member like its siblings
    static float& XNColourG() { return m_XNColourG; } // named after the member like its siblings
    static float& XNColourB() { return m_XNColourB; } // named after the member like its siblings
    static float& XNLerp() { return m_XNLerp; } // named after the member like its siblings
    static int& LightningEnable() { return m_LightningEnable; } // PSP name
    static int& FrameId() { return m_FrameId; }
    static float& LightningChance() { return m_LightningChance; } // PSP name
    static int& LightningFadeIn() { return m_LightningFadeIn; }
    static int& LightningFadeOut() { return m_LightningFadeOut; }
    static int& LightningFadeIn2() { return m_LightningFadeIn2; }
    static int& LightningFadeIn3() { return m_LightningFadeIn3; }
    static float& LightningScale() { return m_LightningScale; }
    static float& LightningScale2() { return m_LightningScale2; }
    static float& LightningScale3() { return m_LightningScale3; }
    static float& LightningColourR() { return m_LightningColourR; }
    static float& LightningColourG() { return m_LightningColourG; }
    static float& LightningColourB() { return m_LightningColourB; }
    static float& LightningColour2R() { return m_LightningColour2R; }
    static float& LightningColour2G() { return m_LightningColour2G; }
    static float& LightningColour2B() { return m_LightningColour2B; }
    static float& LightningColour3R() { return m_LightningColour3R; }
    static float& LightningColour3G() { return m_LightningColour3G; }
    static float& LightningColour3B() { return m_LightningColour3B; }
    static int& GammaEnable() { return m_GammaEnable; } // named after the member like its siblings
    static float& GammaPower() { return m_GammaPower; } // named after the member like its siblings
    static float& GammaColourR() { return m_GammaColourR; } // named after the member like its siblings
    static float& GammaColourG() { return m_GammaColourG; } // named after the member like its siblings
    static float& GammaColourB() { return m_GammaColourB; } // named after the member like its siblings
    static float& GammaFillR() { return m_GammaFillR; } // named after the member like its siblings
    static float& GammaFillG() { return m_GammaFillG; } // named after the member like its siblings
    static float& GammaFillB() { return m_GammaFillB; } // named after the member like its siblings
    static int& OldGammaEnable() { return m_OldGammaEnable; } // named after the member like its siblings
    static float& OldGammaPower() { return m_OldGammaPower; } // named after the member like its siblings
    static float& OldGammaColourR() { return m_OldGammaColourR; } // named after the member like its siblings
    static float& OldGammaColourG() { return m_OldGammaColourG; } // named after the member like its siblings
    static float& OldGammaColourB() { return m_OldGammaColourB; } // named after the member like its siblings
    static float& OldGammaFillR() { return m_OldGammaFillR; } // named after the member like its siblings
    static float& OldGammaFillG() { return m_OldGammaFillG; } // named after the member like its siblings
    static float& OldGammaFillB() { return m_OldGammaFillB; } // named after the member like its siblings
    virtual void update(); // PSP name
    virtual void render(); // draws the lightning flash
    static void DoLightningFlash(float distance); // PSP name
    static bool PlayThunder();                  // PSP name (doubtful; see cSSXAudio::Update)
    static unsigned int Colour();
    static float LightningRedColour();
    static float LightningGreenColour();
    static float LightningBlueColour();
    static void Fill(float value);

    static int m_Enable;

    static float m_ColourR;
    static float m_ColourG;
    static float m_ColourB;
    static float m_FillR;
    static float m_FillG;
    static float m_FillB;
    static int m_OverrideWP;
    static int m_DisplayValues;
    static float m_XNColourR;
    static float m_XNColourG;
    static float m_XNColourB;
    static float m_XNLerp;
    static int m_LightningEnable;
    static int m_FrameId;
    static float m_LightningChance;
    static int m_LightningFadeIn;
    static int m_LightningFadeOut;
    static int m_LightningFadeIn2;
    static int m_LightningFadeIn3;
    static float m_LightningScale;
    static float m_LightningScale2;
    static float m_LightningScale3;
    static float m_LightningColourR;
    static float m_LightningColourG;
    static float m_LightningColourB;
    static float m_LightningColour2R;
    static float m_LightningColour2G;
    static float m_LightningColour2B;
    static float m_LightningColour3R;
    static float m_LightningColour3G;
    static float m_LightningColour3B;
    static int m_GammaEnable;
    static float m_GammaPower;
    static float m_GammaColourR;
    static float m_GammaColourG;
    static float m_GammaColourB;
    static float m_GammaFillR;
    static float m_GammaFillG;
    static float m_GammaFillB;
    static int m_OldGammaEnable;
    static float m_OldGammaPower;
    static float m_OldGammaColourR;
    static float m_OldGammaColourG;
    static float m_OldGammaColourB;
    static float m_OldGammaFillR;
    static float m_OldGammaFillG;
    static float m_OldGammaFillB;
    // The current flash (PSP names). The colour getters return m_lightningBrightness times a channel.
    static int m_lightningFrame;
    static float m_lightningBrightness;
    static float m_redColour;
    static float m_greenColour;
    static float m_blueColour;
    static int m_blendMode;
    static float m_flashDistance;
    static int m_timeTillThunder;
};

// Inline bodies (their out-of-line copies are in inline/screentint_396D30).
// The tint colour as opaque 0xAARRGGBB.
inline unsigned int cScreenTint::Colour()
{
    int r = (int)(m_ColourR * 255.0f);
    int g = (int)(m_ColourG * 255.0f);
    int b = (int)(m_ColourB * 255.0f);
    return 0xFF000000 | (r << 16) | (g << 8) | b;
}

inline float cScreenTint::LightningRedColour()
{
    return m_lightningBrightness * m_redColour;
}

inline float cScreenTint::LightningGreenColour()
{
    return m_lightningBrightness * m_greenColour;
}

inline float cScreenTint::LightningBlueColour()
{
    return m_lightningBrightness * m_blueColour;
}

// Sets the fill colour to a grey level.
inline void cScreenTint::Fill(float value)
{
    m_FillB = value;
    m_FillG = value;
    m_FillR = value;
}

} // namespace ssx::online::ssx3::game

#endif /* RENDER_SCREENTINT_H */
