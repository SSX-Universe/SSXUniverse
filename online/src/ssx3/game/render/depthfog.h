// Copied from SSX 3 (the decomp's src/render/depthfog.h).
#ifndef RENDER_DEPTHFOG_H
#define RENDER_DEPTHFOG_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "render/visualeffect.h"
#include "argb.h"

namespace ssx::online::ssx3::game {

// The depth fog. Only the settings used by decompiled code are declared (PSP names).
class cDepthFog : public cVisualEffect {
public:
    static tARGB& Colour() { return m_Colour; }
    static float& Density() { return m_Density; }
    static int& Exponent() { return m_Exponent; }
    static float& FarPlane() { return m_FarPlane; }
    static float& NearPlane() { return m_NearPlane; }
    static int& OverrideWP() { return m_OverrideWP; }
    static int& Enable() { return m_Enable; }
    static int m_Enable;
    static int m_OverrideWP;
    static float m_NearPlane;
    static float m_FarPlane;
    static int m_Exponent;
    static float m_Density;
    static float m_XBoxDensityScale;
    static tARGB m_Colour;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_DEPTHFOG_H */
