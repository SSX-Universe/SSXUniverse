// Copied from SSX 3 (the decomp's src/render/snowfalltoggles.h).
#ifndef RENDER_SNOWFALLTOGGLES_H
#define RENDER_SNOWFALLTOGGLES_H

#include "common.h"
#include "argb.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

// The snowfall's debug settings (PSP names).
class cSnowfallToggles : public cVisualEffect {
public:
    virtual ~cSnowfallToggles() {} // PSP name; out-of-line copy in inline/snowfalltoggles_2F8138
    static int& EnableTest() { return m_EnableTest; }
    static tARGB& SnowFlakeColour() { return m_SnowFlakeColour; }
    static tARGB& SnowFluffColour() { return m_SnowFluffColour; }
    static float& SnowFluffItensity() { return m_SnowFluffItensity; }
    static float& SnowFluffWindIntensity() { return m_SnowFluffWindIntensity; }
    static float& SnowGravityMultiplier() { return m_SnowGravityMultiplier; }
    static int& TestAdditive() { return m_TestAdditive; }
    static float& TestFlakeSize() { return m_TestFlakeSize; }
    static float& TestSnowFlurries() { return m_TestSnowFlurries; }
    static float& TestSnowIntensity() { return m_TestSnowIntensity; }
    static float& TestWindIntensity() { return m_TestWindIntensity; }
    static float& TestWindRotation() { return m_TestWindRotation; }
    static int m_EnableTest;
    static float m_TestSnowIntensity;
    static float m_TestWindIntensity;
    static float m_TestFlakeSize;
    static float m_TestWindRotation;
    static float m_TestSnowFlurries;
    static float m_SnowGravityMultiplier;
    static float m_SnowFluffItensity;
    static float m_SnowFluffWindIntensity;
    static tARGB m_SnowFlakeColour;
    static tARGB m_SnowFluffColour;
    static int m_TestAdditive;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_SNOWFALLTOGGLES_H */
