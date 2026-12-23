// Copied from SSX 3 (the decomp's src/render/powerupfxtoggles.h).
#ifndef RENDER_POWERUPFXTOGGLES_H
#define RENDER_POWERUPFXTOGGLES_H

#include "common.h"
#include "render/visualeffect.h"

namespace ssx::online::ssx3::game {

// Debug-menu settings of the power-up effects (PSP names).
class cPowerUpFXToggles : public cVisualEffect {
public:
    static int& EnableSpeedBoostFX() { return m_EnableSpeedBoostFX; }
    static int& EnableSpeedBoostStreamers() { return m_EnableSpeedBoostStreamers; }
    static int& SuperUberStateTest() { return m_SuperUberStateTest; }
    static int& TestOrangeRibbon() { return m_TestOrangeRibbon; }
    static int& TestRedRibbon() { return m_TestRedRibbon; }
    static int& TestSpeedBoostRibbon() { return m_TestSpeedBoostRibbon; }
    static int& TestTrickBoost() { return m_TestTrickBoost; }
    static int& UberStateTest() { return m_UberStateTest; }
    static int m_EnableSpeedBoostStreamers;
    static int m_EnableSpeedBoostScreenBlur;
    static float m_SpeedBoostScreenBlurMaxPercent;
    static float m_SpeedBoostScreenBlurIncreaseRate;
    static float m_SpeedBoostScreenBlurDecreaseRate;
    static float m_SpeedBoostMinSpeed;
    static float m_SpeedBoostMaxSpeed;
    static int m_MinSpeedBoostTimeBeforeBlur;
    static int m_TestTrickBoost;
    static int m_EnableSpeedBoostFX;
    static int m_UberStateTest;
    static int m_SuperUberStateTest;
    static int m_TestSpeedBoostRibbon;
    static int m_TestRedRibbon;
    static int m_TestOrangeRibbon;
};

} // namespace ssx::online::ssx3::game

#endif /* RENDER_POWERUPFXTOGGLES_H */
