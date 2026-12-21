// Copied from SSX 3 (the decomp's src/worldpainter/worldpainterquery.cpp).
#include "common.h"
#include "outside.h"
#include "world/world.h"
#include "eamath.h"
#include "worldpainter/wpingamedata.h"
#include "worldpainter/worldpainterquery.h"
#include "worldpainter/worldpainterman.h"

namespace ssx::online::ssx3::game {

// tWPInGameData's base getters. The PSP debug build's body is a bxFailAssert followed by `move v0, zero`:
// an assert and a null-reference return. Retail has the assert compiled out, leaving only the return.
cWorldPainterQuery* cWorldPainterQuery::m_queryListStart = 0;

const int& tWPInGameData::Type()
{
    return *(const int*)0;
}

const int& tWPInGameData::Value()
{
    return *(const int*)0;
}

const int& tWPInGameData::MixPreset()
{
    return *(const int*)0;
}

const int& tWPInGameData::BankID()
{
    return *(const int*)0;
}

const int& tWPInGameData::SpeechID()
{
    return *(const int*)0;
}

const float& tWPInGameData::DrawDistance()
{
    return *(const float*)0;
}

const float& tWPInGameData::FogDensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::FogNear()
{
    return *(const float*)0;
}

const float& tWPInGameData::FogFar()
{
    return *(const float*)0;
}

const float& tWPInGameData::FogColourR()
{
    return *(const float*)0;
}

const float& tWPInGameData::FogColourG()
{
    return *(const float*)0;
}

const float& tWPInGameData::FogColourB()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightGlowCutoff()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightGlowCutoffScale()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightGlowCopyIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightGlowSourceIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightGlowFrameIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightGlowBlend2()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightGlowBlend3()
{
    return *(const float*)0;
}

const float& tWPInGameData::ScreenTintScaleR()
{
    return *(const float*)0;
}

const float& tWPInGameData::ScreenTintScaleG()
{
    return *(const float*)0;
}

const float& tWPInGameData::ScreenTintScaleB()
{
    return *(const float*)0;
}

const float& tWPInGameData::ScreenTintOffsetR()
{
    return *(const float*)0;
}

const float& tWPInGameData::ScreenTintOffsetG()
{
    return *(const float*)0;
}

const float& tWPInGameData::ScreenTintOffsetB()
{
    return *(const float*)0;
}

const float& tWPInGameData::SkyBoxRotation()
{
    return *(const float*)0;
}

const float& tWPInGameData::SunPitchOffset()
{
    return *(const float*)0;
}

const float& tWPInGameData::SunYawOffset()
{
    return *(const float*)0;
}

const float& tWPInGameData::SunColorR()
{
    return *(const float*)0;
}

const float& tWPInGameData::SunColorG()
{
    return *(const float*)0;
}

const float& tWPInGameData::SunColorB()
{
    return *(const float*)0;
}

const float& tWPInGameData::SunIntensity()
{
    return *(const float*)0;
}

const int& tWPInGameData::SunType()
{
    return *(const int*)0;
}

const float& tWPInGameData::LensIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::SunRadius()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowSparkleDensity()
{
    return *(const float*)0;
}

const tWPNameField& tWPInGameData::LightIrradianceName()
{
    return *(const tWPNameField*)0;
}

const tWPNameField& tWPInGameData::ShadowIrradianceName()
{
    return *(const tWPNameField*)0;
}

const tWPNameField& tWPInGameData::TunnelIrradianceName()
{
    return *(const tWPNameField*)0;
}

const tWPNameField& tWPInGameData::ObjectIrradianceName()
{
    return *(const tWPNameField*)0;
}

const float& tWPInGameData::AmbientLightIntensityOffset()
{
    return *(const float*)0;
}

const float& tWPInGameData::RimLightIntensityOffset()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::FlakeSize()
{
    return *(const float*)0;
}

const float& tWPInGameData::WindIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::WindRotation()
{
    return *(const float*)0;
}

const float& tWPInGameData::PlayerWindIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::Temperature()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFlurries()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowGravityMultiplier()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFluffItensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFluffWindIntensity()
{
    return *(const float*)0;
}

const float& tWPInGameData::LightningChance()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFlakeColourA()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFlakeColourR()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFlakeColourG()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFlakeColourB()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFluffColourA()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFluffColourR()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFluffColourG()
{
    return *(const float*)0;
}

const float& tWPInGameData::SnowFluffColourB()
{
    return *(const float*)0;
}

const int& tWPInGameData::Level()
{
    return *(const int*)0;
}

const float& tWPInGameData::PointRate()
{
    return *(const float*)0;
}

tWPInGameData_MusicTrigger::tWPInGameData_MusicTrigger()
{
    m_wpTravelDistance = -99999.0f;
    m_Type = m_lastType = -1;
    m_Value = m_lastValue = -1;
}

tWPInGameData_Mix::tWPInGameData_Mix()
{
    m_wpTravelDistance = -99999.0f;
    m_MixPreset = m_lastMixPreset = -1;
}

tWPInGameData_Ambience::tWPInGameData_Ambience()
{
    m_wpTravelDistance = -99999.0f;
    m_BankID = m_lastBankID = -1;
}

tWPInGameData_Speech::tWPInGameData_Speech()
{
    m_wpTravelDistance = -99999.0f;
    m_SpeechID = m_lastSpeechID = -1;
}

tWPInGameData_Camera::tWPInGameData_Camera()
{
    m_wpTravelDistance = -99999.0f;
    m_DrawDistance = m_lastDrawDistance = 30000.0f;
}

tWPInGameData_Fog::tWPInGameData_Fog()
{
    m_wpTravelDistance = -99999.0f;
    m_FogDensity = m_lastFogDensity = 0.0f;
    m_FogNear = m_lastFogNear = 3000.0f;
    m_FogFar = m_lastFogFar = 30000.0f;
    m_FogColourR = m_lastFogColourR = 0.43f;
    m_FogColourG = m_lastFogColourG = 0.55f;
    m_FogColourB = m_lastFogColourB = 0.71f;
}

tWPInGameData_LightGlow::tWPInGameData_LightGlow()
{
    m_wpTravelDistance = -99999.0f;
    m_LightGlowCutoff = m_lastLightGlowCutoff = 1.0f;
    m_LightGlowCutoffScale = m_lastLightGlowCutoffScale = 1.0f;
    m_LightGlowCopyIntensity = m_lastLightGlowCopyIntensity = 1.0f;
    m_LightGlowSourceIntensity = m_lastLightGlowSourceIntensity = 1.0f;
    m_LightGlowFrameIntensity = m_lastLightGlowFrameIntensity = 1.0f;
    m_LightGlowBlend2 = m_lastLightGlowBlend2 = 0.0f;
    m_LightGlowBlend3 = m_lastLightGlowBlend3 = 0.0f;
}

tWPInGameData_ScreenTint::tWPInGameData_ScreenTint()
{
    m_wpTravelDistance = -99999.0f;
    m_ScreenTintScaleR = m_lastScreenTintScaleR = 1.0f;
    m_ScreenTintScaleG = m_lastScreenTintScaleG = 1.0f;
    m_ScreenTintScaleB = m_lastScreenTintScaleB = 1.0f;
    m_ScreenTintOffsetR = m_lastScreenTintOffsetR = 0.0f;
    m_ScreenTintOffsetG = m_lastScreenTintOffsetG = 0.0f;
    m_ScreenTintOffsetB = m_lastScreenTintOffsetB = 0.0f;
}

tWPInGameData_SkyBox::tWPInGameData_SkyBox()
{
    m_wpTravelDistance = -99999.0f;
    m_SkyBoxRotation = m_lastSkyBoxRotation = 0.0f;
}

tWPInGameData_Sun::tWPInGameData_Sun()
{
    m_wpTravelDistance = -99999.0f;
    m_SunPitchOffset = m_lastSunPitchOffset = 0.0f;
    m_SunYawOffset = m_lastSunYawOffset = 0.0f;
    m_SunColorR = m_lastSunColorR = 1.0f;
    m_SunColorG = m_lastSunColorG = 1.0f;
    m_SunColorB = m_lastSunColorB = 1.0f;
    m_SunIntensity = m_lastSunIntensity = 1.0f;
    m_SunType = m_lastSunType = 0;
    m_LensIntensity = m_lastLensIntensity = 1.0f;
    m_SunRadius = m_lastSunRadius = 1.0f;
}

tWPInGameData_Surface::tWPInGameData_Surface()
{
    m_wpTravelDistance = -99999.0f;
    m_SnowSparkleDensity = m_lastSnowSparkleDensity = 1.0f;
}

tWPInGameData_Lighting::tWPInGameData_Lighting()
{
    m_wpTravelDistance = -99999.0f;
    {
        tWPNameField name = kNullNameField;
        m_LightIrradianceName = m_lastLightIrradianceName = name;
    }
    {
        tWPNameField name = kNullNameField;
        m_ShadowIrradianceName = m_lastShadowIrradianceName = name;
    }
    {
        tWPNameField name = kNullNameField;
        m_TunnelIrradianceName = m_lastTunnelIrradianceName = name;
    }
    {
        tWPNameField name = kNullNameField;
        m_ObjectIrradianceName = m_lastObjectIrradianceName = name;
    }
    m_AmbientLightIntensityOffset = m_lastAmbientLightIntensityOffset = 1.0f;
    m_RimLightIntensityOffset = m_lastRimLightIntensityOffset = 0.75f;
}

tWPInGameData_Weather::tWPInGameData_Weather()
{
    m_wpTravelDistance = -99999.0f;
    m_SnowIntensity = m_lastSnowIntensity = 0.0f;
    m_FlakeSize = m_lastFlakeSize = 6.0f;
    m_WindIntensity = m_lastWindIntensity = 0.0f;
    m_WindRotation = m_lastWindRotation = 0.0f;
    m_PlayerWindIntensity = m_lastPlayerWindIntensity = 0.0f;
    m_Temperature = m_lastTemperature = 10.0f;
    m_SnowFlurries = m_lastSnowFlurries = 1.0f;
    m_SnowGravityMultiplier = m_lastSnowGravityMultiplier = 1.0f;
    m_SnowFluffItensity = m_lastSnowFluffItensity = 0.0f;
    m_SnowFluffWindIntensity = m_lastSnowFluffWindIntensity = 0.0f;
    m_LightningChance = m_lastLightningChance = 0.0f;
    m_SnowFlakeColourA = m_lastSnowFlakeColourA = 1.0f;
    m_SnowFlakeColourR = m_lastSnowFlakeColourR = 1.0f;
    m_SnowFlakeColourG = m_lastSnowFlakeColourG = 1.0f;
    m_SnowFlakeColourB = m_lastSnowFlakeColourB = 1.0f;
    m_SnowFluffColourA = m_lastSnowFluffColourA = 0.06f;
    m_SnowFluffColourR = m_lastSnowFluffColourR = 1.0f;
    m_SnowFluffColourG = m_lastSnowFluffColourG = 1.0f;
    m_SnowFluffColourB = m_lastSnowFluffColourB = 1.0f;
}

tWPInGameData_Danger::tWPInGameData_Danger()
{
    m_wpTravelDistance = -99999.0f;
    m_Level = m_lastLevel = 0;
    m_PointRate = m_lastPointRate = 0.0f;
}

void tWPInGameData_MusicTrigger::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_MusicTrigger* other = static_cast<const tWPData_MusicTrigger*>(data);
    m_Type = t * other->m_Type + inverse * m_Type;
    m_lastType = other->m_Type;
    m_Value = t * other->m_Value + inverse * m_Value;
    m_lastValue = other->m_Value;
    debugBlend();
}

void tWPInGameData_Mix::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Mix* other = static_cast<const tWPData_Mix*>(data);
    m_MixPreset = t * other->m_MixPreset + inverse * m_MixPreset;
    m_lastMixPreset = other->m_MixPreset;
    debugBlend();
}

void tWPInGameData_Ambience::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Ambience* other = static_cast<const tWPData_Ambience*>(data);
    m_BankID = t * other->m_BankID + inverse * m_BankID;
    m_lastBankID = other->m_BankID;
    debugBlend();
}

void tWPInGameData_Speech::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Speech* other = static_cast<const tWPData_Speech*>(data);
    m_SpeechID = t * other->m_SpeechID + inverse * m_SpeechID;
    m_lastSpeechID = other->m_SpeechID;
    debugBlend();
}

void tWPInGameData_Camera::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Camera* other = static_cast<const tWPData_Camera*>(data);
    m_DrawDistance = t * other->m_DrawDistance + inverse * m_DrawDistance;
    m_lastDrawDistance = other->m_DrawDistance;
    debugBlend();
}

void tWPInGameData_Fog::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Fog* other = static_cast<const tWPData_Fog*>(data);
    m_FogDensity = t * other->m_FogDensity + inverse * m_FogDensity;
    m_lastFogDensity = other->m_FogDensity;
    m_FogNear = t * other->m_FogNear + inverse * m_FogNear;
    m_lastFogNear = other->m_FogNear;
    m_FogFar = t * other->m_FogFar + inverse * m_FogFar;
    m_lastFogFar = other->m_FogFar;
    m_FogColourR = t * other->m_FogColourR + inverse * m_FogColourR;
    m_lastFogColourR = other->m_FogColourR;
    m_FogColourG = t * other->m_FogColourG + inverse * m_FogColourG;
    m_lastFogColourG = other->m_FogColourG;
    m_FogColourB = t * other->m_FogColourB + inverse * m_FogColourB;
    m_lastFogColourB = other->m_FogColourB;
    debugBlend();
}

void tWPInGameData_LightGlow::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_LightGlow* other = static_cast<const tWPData_LightGlow*>(data);
    m_LightGlowCutoff = t * other->m_LightGlowCutoff + inverse * m_LightGlowCutoff;
    m_lastLightGlowCutoff = other->m_LightGlowCutoff;
    m_LightGlowCutoffScale = t * other->m_LightGlowCutoffScale + inverse * m_LightGlowCutoffScale;
    m_lastLightGlowCutoffScale = other->m_LightGlowCutoffScale;
    m_LightGlowCopyIntensity = t * other->m_LightGlowCopyIntensity + inverse * m_LightGlowCopyIntensity;
    m_lastLightGlowCopyIntensity = other->m_LightGlowCopyIntensity;
    m_LightGlowSourceIntensity = t * other->m_LightGlowSourceIntensity + inverse * m_LightGlowSourceIntensity;
    m_lastLightGlowSourceIntensity = other->m_LightGlowSourceIntensity;
    m_LightGlowFrameIntensity = t * other->m_LightGlowFrameIntensity + inverse * m_LightGlowFrameIntensity;
    m_lastLightGlowFrameIntensity = other->m_LightGlowFrameIntensity;
    m_LightGlowBlend2 = t * other->m_LightGlowBlend2 + inverse * m_LightGlowBlend2;
    m_lastLightGlowBlend2 = other->m_LightGlowBlend2;
    m_LightGlowBlend3 = t * other->m_LightGlowBlend3 + inverse * m_LightGlowBlend3;
    m_lastLightGlowBlend3 = other->m_LightGlowBlend3;
    debugBlend();
}

void tWPInGameData_ScreenTint::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_ScreenTint* other = static_cast<const tWPData_ScreenTint*>(data);
    m_ScreenTintScaleR = t * other->m_ScreenTintScaleR + inverse * m_ScreenTintScaleR;
    m_lastScreenTintScaleR = other->m_ScreenTintScaleR;
    m_ScreenTintScaleG = t * other->m_ScreenTintScaleG + inverse * m_ScreenTintScaleG;
    m_lastScreenTintScaleG = other->m_ScreenTintScaleG;
    m_ScreenTintScaleB = t * other->m_ScreenTintScaleB + inverse * m_ScreenTintScaleB;
    m_lastScreenTintScaleB = other->m_ScreenTintScaleB;
    m_ScreenTintOffsetR = t * other->m_ScreenTintOffsetR + inverse * m_ScreenTintOffsetR;
    m_lastScreenTintOffsetR = other->m_ScreenTintOffsetR;
    m_ScreenTintOffsetG = t * other->m_ScreenTintOffsetG + inverse * m_ScreenTintOffsetG;
    m_lastScreenTintOffsetG = other->m_ScreenTintOffsetG;
    m_ScreenTintOffsetB = t * other->m_ScreenTintOffsetB + inverse * m_ScreenTintOffsetB;
    m_lastScreenTintOffsetB = other->m_ScreenTintOffsetB;
    debugBlend();
}

void tWPInGameData_SkyBox::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_SkyBox* other = static_cast<const tWPData_SkyBox*>(data);
    m_SkyBoxRotation = t * other->m_SkyBoxRotation + inverse * m_SkyBoxRotation;
    m_lastSkyBoxRotation = other->m_SkyBoxRotation;
    debugBlend();
}

void tWPInGameData_Sun::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Sun* other = static_cast<const tWPData_Sun*>(data);
    m_SunPitchOffset = t * other->m_SunPitchOffset + inverse * m_SunPitchOffset;
    m_lastSunPitchOffset = other->m_SunPitchOffset;
    m_SunYawOffset = t * other->m_SunYawOffset + inverse * m_SunYawOffset;
    m_lastSunYawOffset = other->m_SunYawOffset;
    m_SunColorR = t * other->m_SunColorR + inverse * m_SunColorR;
    m_lastSunColorR = other->m_SunColorR;
    m_SunColorG = t * other->m_SunColorG + inverse * m_SunColorG;
    m_lastSunColorG = other->m_SunColorG;
    m_SunColorB = t * other->m_SunColorB + inverse * m_SunColorB;
    m_lastSunColorB = other->m_SunColorB;
    m_SunIntensity = t * other->m_SunIntensity + inverse * m_SunIntensity;
    m_lastSunIntensity = other->m_SunIntensity;
    m_SunType = t * other->m_SunType + inverse * m_SunType;
    m_lastSunType = other->m_SunType;
    m_LensIntensity = t * other->m_LensIntensity + inverse * m_LensIntensity;
    m_lastLensIntensity = other->m_LensIntensity;
    m_SunRadius = t * other->m_SunRadius + inverse * m_SunRadius;
    m_lastSunRadius = other->m_SunRadius;
    debugBlend();
}

void tWPInGameData_Surface::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Surface* other = static_cast<const tWPData_Surface*>(data);
    m_SnowSparkleDensity = t * other->m_SnowSparkleDensity + inverse * m_SnowSparkleDensity;
    m_lastSnowSparkleDensity = other->m_SnowSparkleDensity;
    debugBlend();
}

void tWPInGameData_Lighting::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Lighting* other = static_cast<const tWPData_Lighting*>(data);
    m_LightIrradianceName = other->m_LightIrradianceName;
    m_ShadowIrradianceName = other->m_ShadowIrradianceName;
    m_TunnelIrradianceName = other->m_TunnelIrradianceName;
    m_ObjectIrradianceName = other->m_ObjectIrradianceName;
    m_AmbientLightIntensityOffset = t * other->m_AmbientLightIntensityOffset + inverse * m_AmbientLightIntensityOffset;
    m_lastAmbientLightIntensityOffset = other->m_AmbientLightIntensityOffset;
    m_RimLightIntensityOffset = t * other->m_RimLightIntensityOffset + inverse * m_RimLightIntensityOffset;
    m_lastRimLightIntensityOffset = other->m_RimLightIntensityOffset;
    debugBlend();
}

void tWPInGameData_Weather::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Weather* other = static_cast<const tWPData_Weather*>(data);
    m_SnowIntensity = t * other->m_SnowIntensity + inverse * m_SnowIntensity;
    m_lastSnowIntensity = other->m_SnowIntensity;
    m_FlakeSize = t * other->m_FlakeSize + inverse * m_FlakeSize;
    m_lastFlakeSize = other->m_FlakeSize;
    m_WindIntensity = t * other->m_WindIntensity + inverse * m_WindIntensity;
    m_lastWindIntensity = other->m_WindIntensity;
    m_WindRotation = t * other->m_WindRotation + inverse * m_WindRotation;
    m_lastWindRotation = other->m_WindRotation;
    m_PlayerWindIntensity = t * other->m_PlayerWindIntensity + inverse * m_PlayerWindIntensity;
    m_lastPlayerWindIntensity = other->m_PlayerWindIntensity;
    m_Temperature = t * other->m_Temperature + inverse * m_Temperature;
    m_lastTemperature = other->m_Temperature;
    m_SnowFlurries = t * other->m_SnowFlurries + inverse * m_SnowFlurries;
    m_lastSnowFlurries = other->m_SnowFlurries;
    m_SnowGravityMultiplier = t * other->m_SnowGravityMultiplier + inverse * m_SnowGravityMultiplier;
    m_lastSnowGravityMultiplier = other->m_SnowGravityMultiplier;
    m_SnowFluffItensity = t * other->m_SnowFluffItensity + inverse * m_SnowFluffItensity;
    m_lastSnowFluffItensity = other->m_SnowFluffItensity;
    m_SnowFluffWindIntensity = t * other->m_SnowFluffWindIntensity + inverse * m_SnowFluffWindIntensity;
    m_lastSnowFluffWindIntensity = other->m_SnowFluffWindIntensity;
    m_LightningChance = t * other->m_LightningChance + inverse * m_LightningChance;
    m_lastLightningChance = other->m_LightningChance;
    m_SnowFlakeColourA = t * other->m_SnowFlakeColourA + inverse * m_SnowFlakeColourA;
    m_lastSnowFlakeColourA = other->m_SnowFlakeColourA;
    m_SnowFlakeColourR = t * other->m_SnowFlakeColourR + inverse * m_SnowFlakeColourR;
    m_lastSnowFlakeColourR = other->m_SnowFlakeColourR;
    m_SnowFlakeColourG = t * other->m_SnowFlakeColourG + inverse * m_SnowFlakeColourG;
    m_lastSnowFlakeColourG = other->m_SnowFlakeColourG;
    m_SnowFlakeColourB = t * other->m_SnowFlakeColourB + inverse * m_SnowFlakeColourB;
    m_lastSnowFlakeColourB = other->m_SnowFlakeColourB;
    m_SnowFluffColourA = t * other->m_SnowFluffColourA + inverse * m_SnowFluffColourA;
    m_lastSnowFluffColourA = other->m_SnowFluffColourA;
    m_SnowFluffColourR = t * other->m_SnowFluffColourR + inverse * m_SnowFluffColourR;
    m_lastSnowFluffColourR = other->m_SnowFluffColourR;
    m_SnowFluffColourG = t * other->m_SnowFluffColourG + inverse * m_SnowFluffColourG;
    m_lastSnowFluffColourG = other->m_SnowFluffColourG;
    m_SnowFluffColourB = t * other->m_SnowFluffColourB + inverse * m_SnowFluffColourB;
    m_lastSnowFluffColourB = other->m_SnowFluffColourB;
    debugBlend();
}

void tWPInGameData_Danger::blend(const tWPData* data, float t)
{
    debugBlend();
    t *= t;
    float inverse = 1.0f - t;
    const tWPData_Danger* other = static_cast<const tWPData_Danger*>(data);
    m_Level = t * other->m_Level + inverse * m_Level;
    m_lastLevel = other->m_Level;
    m_PointRate = t * other->m_PointRate + inverse * m_PointRate;
    m_lastPointRate = other->m_PointRate;
    debugBlend();
}

void tWPInGameData_MusicTrigger::debugBlend()
{
}

void tWPInGameData_Ambience::debugBlend()
{
}

void tWPInGameData_Camera::debugBlend()
{
}

void tWPInGameData_Danger::debugBlend()
{
}

void tWPInGameData_Fog::debugBlend()
{
}

void tWPInGameData_LightGlow::debugBlend()
{
}

void tWPInGameData_Lighting::debugBlend()
{
}

void tWPInGameData_Mix::debugBlend()
{
}

void tWPInGameData_ScreenTint::debugBlend()
{
}

void tWPInGameData_SkyBox::debugBlend()
{
}

void tWPInGameData_Speech::debugBlend()
{
}

void tWPInGameData_Sun::debugBlend()
{
}

void tWPInGameData_Surface::debugBlend()
{
}

void tWPInGameData_Weather::debugBlend()
{
}

bool tWPInGameData_MusicTrigger::isEqual(const tWPData* data)
{
    const tWPData_MusicTrigger* other = static_cast<const tWPData_MusicTrigger*>(data);
    if (m_Type != other->m_Type) {
        return false;
    }
    return m_Value == other->m_Value;
}

bool tWPInGameData_Mix::isEqual(const tWPData* data)
{
    const tWPData_Mix* other = static_cast<const tWPData_Mix*>(data);
    return m_MixPreset == other->m_MixPreset;
}

bool tWPInGameData_Ambience::isEqual(const tWPData* data)
{
    const tWPData_Ambience* other = static_cast<const tWPData_Ambience*>(data);
    return m_BankID == other->m_BankID;
}

bool tWPInGameData_Speech::isEqual(const tWPData* data)
{
    const tWPData_Speech* other = static_cast<const tWPData_Speech*>(data);
    return m_SpeechID == other->m_SpeechID;
}

bool tWPInGameData_Camera::isEqual(const tWPData* data)
{
    const tWPData_Camera* other = static_cast<const tWPData_Camera*>(data);
    if (m_DrawDistance != other->m_DrawDistance) {
        return false;
    }
    return true;
}

bool tWPInGameData_Fog::isEqual(const tWPData* data)
{
    const tWPData_Fog* other = static_cast<const tWPData_Fog*>(data);
    if (m_FogDensity != other->m_FogDensity) {
        return false;
    }
    if (m_FogNear != other->m_FogNear) {
        return false;
    }
    if (m_FogFar != other->m_FogFar) {
        return false;
    }
    if (m_FogColourR != other->m_FogColourR) {
        return false;
    }
    if (m_FogColourG != other->m_FogColourG) {
        return false;
    }
    if (m_FogColourB != other->m_FogColourB) {
        return false;
    }
    return true;
}

bool tWPInGameData_LightGlow::isEqual(const tWPData* data)
{
    const tWPData_LightGlow* other = static_cast<const tWPData_LightGlow*>(data);
    if (m_LightGlowCutoff != other->m_LightGlowCutoff) {
        return false;
    }
    if (m_LightGlowCutoffScale != other->m_LightGlowCutoffScale) {
        return false;
    }
    if (m_LightGlowCopyIntensity != other->m_LightGlowCopyIntensity) {
        return false;
    }
    if (m_LightGlowSourceIntensity != other->m_LightGlowSourceIntensity) {
        return false;
    }
    if (m_LightGlowFrameIntensity != other->m_LightGlowFrameIntensity) {
        return false;
    }
    if (m_LightGlowBlend2 != other->m_LightGlowBlend2) {
        return false;
    }
    if (m_LightGlowBlend3 != other->m_LightGlowBlend3) {
        return false;
    }
    return true;
}

bool tWPInGameData_ScreenTint::isEqual(const tWPData* data)
{
    const tWPData_ScreenTint* other = static_cast<const tWPData_ScreenTint*>(data);
    if (m_ScreenTintScaleR != other->m_ScreenTintScaleR) {
        return false;
    }
    if (m_ScreenTintScaleG != other->m_ScreenTintScaleG) {
        return false;
    }
    if (m_ScreenTintScaleB != other->m_ScreenTintScaleB) {
        return false;
    }
    if (m_ScreenTintOffsetR != other->m_ScreenTintOffsetR) {
        return false;
    }
    if (m_ScreenTintOffsetG != other->m_ScreenTintOffsetG) {
        return false;
    }
    if (m_ScreenTintOffsetB != other->m_ScreenTintOffsetB) {
        return false;
    }
    return true;
}

bool tWPInGameData_SkyBox::isEqual(const tWPData* data)
{
    const tWPData_SkyBox* other = static_cast<const tWPData_SkyBox*>(data);
    if (m_SkyBoxRotation != other->m_SkyBoxRotation) {
        return false;
    }
    return true;
}

bool tWPInGameData_Sun::isEqual(const tWPData* data)
{
    const tWPData_Sun* other = static_cast<const tWPData_Sun*>(data);
    if (m_SunPitchOffset != other->m_SunPitchOffset) {
        return false;
    }
    if (m_SunYawOffset != other->m_SunYawOffset) {
        return false;
    }
    if (m_SunColorR != other->m_SunColorR) {
        return false;
    }
    if (m_SunColorG != other->m_SunColorG) {
        return false;
    }
    if (m_SunColorB != other->m_SunColorB) {
        return false;
    }
    if (m_SunIntensity != other->m_SunIntensity) {
        return false;
    }
    if (m_SunType != other->m_SunType) {
        return false;
    }
    if (m_LensIntensity != other->m_LensIntensity) {
        return false;
    }
    if (m_SunRadius != other->m_SunRadius) {
        return false;
    }
    return true;
}

bool tWPInGameData_Surface::isEqual(const tWPData* data)
{
    const tWPData_Surface* other = static_cast<const tWPData_Surface*>(data);
    if (m_SnowSparkleDensity != other->m_SnowSparkleDensity) {
        return false;
    }
    return true;
}

bool tWPInGameData_Lighting::isEqual(const tWPData* data)
{
    const tWPData_Lighting* other = static_cast<const tWPData_Lighting*>(data);
    if (m_LightIrradianceName != other->m_LightIrradianceName) {
        return false;
    }
    if (m_ShadowIrradianceName != other->m_ShadowIrradianceName) {
        return false;
    }
    if (m_TunnelIrradianceName != other->m_TunnelIrradianceName) {
        return false;
    }
    if (m_ObjectIrradianceName != other->m_ObjectIrradianceName) {
        return false;
    }
    if (m_AmbientLightIntensityOffset != other->m_AmbientLightIntensityOffset) {
        return false;
    }
    if (m_RimLightIntensityOffset != other->m_RimLightIntensityOffset) {
        return false;
    }
    return true;
}

bool tWPInGameData_Weather::isEqual(const tWPData* data)
{
    const tWPData_Weather* other = static_cast<const tWPData_Weather*>(data);
    if (m_SnowIntensity != other->m_SnowIntensity) {
        return false;
    }
    if (m_FlakeSize != other->m_FlakeSize) {
        return false;
    }
    if (m_WindIntensity != other->m_WindIntensity) {
        return false;
    }
    if (m_WindRotation != other->m_WindRotation) {
        return false;
    }
    if (m_PlayerWindIntensity != other->m_PlayerWindIntensity) {
        return false;
    }
    if (m_Temperature != other->m_Temperature) {
        return false;
    }
    if (m_SnowFlurries != other->m_SnowFlurries) {
        return false;
    }
    if (m_SnowGravityMultiplier != other->m_SnowGravityMultiplier) {
        return false;
    }
    if (m_SnowFluffItensity != other->m_SnowFluffItensity) {
        return false;
    }
    if (m_SnowFluffWindIntensity != other->m_SnowFluffWindIntensity) {
        return false;
    }
    if (m_LightningChance != other->m_LightningChance) {
        return false;
    }
    if (m_SnowFlakeColourA != other->m_SnowFlakeColourA) {
        return false;
    }
    if (m_SnowFlakeColourR != other->m_SnowFlakeColourR) {
        return false;
    }
    if (m_SnowFlakeColourG != other->m_SnowFlakeColourG) {
        return false;
    }
    if (m_SnowFlakeColourB != other->m_SnowFlakeColourB) {
        return false;
    }
    if (m_SnowFluffColourA != other->m_SnowFluffColourA) {
        return false;
    }
    if (m_SnowFluffColourR != other->m_SnowFluffColourR) {
        return false;
    }
    if (m_SnowFluffColourG != other->m_SnowFluffColourG) {
        return false;
    }
    if (m_SnowFluffColourB != other->m_SnowFluffColourB) {
        return false;
    }
    return true;
}

bool tWPInGameData_Danger::isEqual(const tWPData* data)
{
    const tWPData_Danger* other = static_cast<const tWPData_Danger*>(data);
    if (m_Level != other->m_Level) {
        return false;
    }
    if (m_PointRate != other->m_PointRate) {
        return false;
    }
    return true;
}

void tWPInGameData_MusicTrigger::setDefaults()
{
    m_Type = -1;
    m_Value = -1;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Mix::setDefaults()
{
    m_MixPreset = -1;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Ambience::setDefaults()
{
    m_BankID = -1;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Speech::setDefaults()
{
    m_SpeechID = -1;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Camera::setDefaults()
{
    m_DrawDistance = 30000.0f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Fog::setDefaults()
{
    m_FogDensity = 0.0f;
    m_FogNear = 3000.0f;
    m_FogFar = 30000.0f;
    m_FogColourR = 0.43f;
    m_FogColourG = 0.55f;
    m_FogColourB = 0.71f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_LightGlow::setDefaults()
{
    m_LightGlowCutoff = 1.0f;
    m_LightGlowCutoffScale = 1.0f;
    m_LightGlowCopyIntensity = 1.0f;
    m_LightGlowSourceIntensity = 1.0f;
    m_LightGlowFrameIntensity = 1.0f;
    m_LightGlowBlend2 = 0.0f;
    m_LightGlowBlend3 = 0.0f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_ScreenTint::setDefaults()
{
    m_ScreenTintScaleR = 1.0f;
    m_ScreenTintScaleG = 1.0f;
    m_ScreenTintScaleB = 1.0f;
    m_ScreenTintOffsetR = 0.0f;
    m_ScreenTintOffsetG = 0.0f;
    m_ScreenTintOffsetB = 0.0f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_SkyBox::setDefaults()
{
    m_SkyBoxRotation = 0.0f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Sun::setDefaults()
{
    m_SunPitchOffset = 0.0f;
    m_SunYawOffset = 0.0f;
    m_SunColorR = 1.0f;
    m_SunColorG = 1.0f;
    m_SunColorB = 1.0f;
    m_SunIntensity = 1.0f;
    m_SunType = 0;
    m_LensIntensity = 1.0f;
    m_SunRadius = 1.0f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Surface::setDefaults()
{
    m_SnowSparkleDensity = 1.0f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Lighting::setDefaults()
{
    m_LightIrradianceName = kNullNameField;
    m_ShadowIrradianceName = kNullNameField;
    m_TunnelIrradianceName = kNullNameField;
    m_ObjectIrradianceName = kNullNameField;
    m_AmbientLightIntensityOffset = 1.0f;
    m_RimLightIntensityOffset = 0.75f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Weather::setDefaults()
{
    m_SnowIntensity = 0.0f;
    m_FlakeSize = 6.0f;
    m_WindIntensity = 0.0f;
    m_WindRotation = 0.0f;
    m_PlayerWindIntensity = 0.0f;
    m_Temperature = 10.0f;
    m_SnowFlurries = 1.0f;
    m_SnowGravityMultiplier = 1.0f;
    m_SnowFluffItensity = 0.0f;
    m_SnowFluffWindIntensity = 0.0f;
    m_LightningChance = 0.0f;
    m_SnowFlakeColourA = 1.0f;
    m_SnowFlakeColourR = 1.0f;
    m_SnowFlakeColourG = 1.0f;
    m_SnowFlakeColourB = 1.0f;
    m_SnowFluffColourA = 0.06f;
    m_SnowFluffColourR = 1.0f;
    m_SnowFluffColourG = 1.0f;
    m_SnowFluffColourB = 1.0f;
    m_wpTravelDistance = 0.0f;
}

void tWPInGameData_Danger::setDefaults()
{
    m_Level = 0;
    m_PointRate = 0.0f;
    m_wpTravelDistance = 0.0f;
}

// Marks every query as having no result yet.
void cWorldPainterQuery::reset()
{
    for (cWorldPainterQuery* query = m_queryListStart; query; query = query->m_next) {
        query->m_data->m_wpTravelDistance = -99999.0f;
    }
}

void cWorldPainterMan::reset()
{
    cWorldPainterQuery::reset();
}

// Creates the result block for the queried layer and puts the query on the list.
cWorldPainterQuery::cWorldPainterQuery(tWorldPainterRegionType regionType)
{
    m_regionType.m_layer = regionType.m_layer;
    m_regionType.m_id = regionType.m_id;
    // 0xFF800000 (the bit pattern of -infinity) converted as an integer value: 4286578688.0f.
    m_x = 0xFF800000u;
    m_y = 0xFF800000u;
    switch (m_regionType.m_id) {
    case 0:
        m_data = new tWPInGameData_MusicTrigger;
        break;
    case 1:
        m_data = new tWPInGameData_Mix;
        break;
    case 2:
        m_data = new tWPInGameData_Ambience;
        break;
    case 3:
        m_data = new tWPInGameData_Speech;
        break;
    case 4:
        m_data = new tWPInGameData_Camera;
        break;
    case 5:
        m_data = new tWPInGameData_Fog;
        break;
    case 6:
        m_data = new tWPInGameData_LightGlow;
        break;
    case 7:
        m_data = new tWPInGameData_ScreenTint;
        break;
    case 8:
        m_data = new tWPInGameData_SkyBox;
        break;
    case 9:
        m_data = new tWPInGameData_Sun;
        break;
    case 10:
        m_data = new tWPInGameData_Surface;
        break;
    case 11:
        m_data = new tWPInGameData_Lighting;
        break;
    case 12:
        m_data = new tWPInGameData_Weather;
        break;
    case 13:
        m_data = new tWPInGameData_Danger;
        break;
    }
    m_next = m_queryListStart;
    m_queryListStart = this;
}

// Frees the result and takes the query out of the list.
cWorldPainterQuery::~cWorldPainterQuery()
{
    delete m_data;
    cWorldPainterQuery* query = m_queryListStart;
    if (query == this) {
        m_queryListStart = m_next;
    } else {
        while (query->m_next != this) {
            query = query->m_next;
        }
        if (query) {
            query->m_next = m_next;
        }
    }
}

// Moves the query to a position and returns its values there: they are blended towards the painted region's data
// by the distance travelled since the last query, and set to the defaults where nothing is painted.
tWPInGameData* cWorldPainterQuery::queryPosition(float x, float y, float travelDistance)
{
    cWorldPainterMan* man = SSXApp->getGame()->getWorld()->m_pWorldPainterMan;
    bool first = m_data->m_wpTravelDistance == -99999.0f;
    if (!first) {
        float dx = m_x - x;
        float dy = m_y - y;
        m_data->m_wpTravelDistance += EA::Math::fSqrt(dx * dx + dy * dy);
    }
    unsigned int section = cWorldPainterMan::getCurrSection();
    m_x = x;
    m_y = y;
    while (man->hasLayerData(section)) {
        cWorldPainterLayer* layer = man->getWPSection(section)->getWPLayer(m_regionType.m_layer);
        if (!layer) {
            if (first) {
                m_data->setDefaults();
            }
            break;
        }
        tWPRegion* region = lookupRegion(layer, m_x, m_y);
        if (!region) {
            break;
        }
        if (region->m_iRegionType == m_regionType.m_id) {
            if (m_data->isEqual(region->getData())) {
                m_data->m_wpTravelDistance = 0.0f;
            }
            if (first) {
                m_data->blend(region->getData(), -1.0f);
                m_data->m_wpTravelDistance = 0.0f;
            } else if (travelDistance == -99999.0f) {
                travelDistance = 0.0f;
                if (travelDistance <= region->getData()->m_blendData && region->getData()->m_blendData <= m_data->m_wpTravelDistance) {
                    m_data->blend(region->getData(), 1.0f);
                    m_data->m_wpTravelDistance = travelDistance;
                } else {
                    m_data->blend(region->getData(), -region->getData()->m_blendData);
                }
            } else {
                m_data->blend(region->getData(), travelDistance);
            }
        }
        return m_data;
    }
    m_data->setDefaults();
    return m_data;
}

tWPRegion* cWorldPainterQuery::lookupRegion(cWorldPainterLayer* layer, float x, float y)
{
    int index = layer->getQuadTreeContents(x, y);
    if (index == -1) {
        return 0;
    }
    return layer->getRegion(index);
}

cWorldPainterQuery* cWorldPainterMan::getQuery(const tWorldPainterRegionType& regionType)
{
    return new cWorldPainterQuery(regionType);
}

void tWPInGameData::blend(int& value, const int& target, float blend)
{
    if (blend == 1.0f) {
        value = target;
    } else {
        value = value * (1.0f - blend) + target * blend;
    }
}

void tWPInGameData::blend(float& value, const float& target, float blend)
{
    if (blend == 1.0f) {
        value = target;
    } else {
        value = value * (1.0f - blend) + target * blend;
    }
}

// A compiled-out debug print: it only spills its arguments and returns the format (as func_002718A8 does).
const char* func_002C0B30(const char* format, ...)
{
    return format;
}

// The static initialiser, which GCC builds from cfm_sav.h's statics. Its symbol gets this name through
// config/static_inits.txt (scripts/rename_static_init.py).

// Empty (PSP name; retail's tWPInGameData vtable uses it).
void tWPInGameData::debugBlend() {}

const int& tWPInGameData_MusicTrigger::Type()
{
    return m_Type;
}

const int& tWPInGameData_MusicTrigger::Value()
{
    return m_Value;
}

const int& tWPInGameData_Mix::MixPreset()
{
    return m_MixPreset;
}

const int& tWPInGameData_Ambience::BankID()
{
    return m_BankID;
}

const int& tWPInGameData_Speech::SpeechID()
{
    return m_SpeechID;
}

const float& tWPInGameData_Camera::DrawDistance()
{
    return m_DrawDistance;
}

const float& tWPInGameData_Fog::FogDensity()
{
    return m_FogDensity;
}

const float& tWPInGameData_Fog::FogNear()
{
    return m_FogNear;
}

const float& tWPInGameData_Fog::FogFar()
{
    return m_FogFar;
}

const float& tWPInGameData_Fog::FogColourR()
{
    return m_FogColourR;
}

const float& tWPInGameData_Fog::FogColourG()
{
    return m_FogColourG;
}

const float& tWPInGameData_Fog::FogColourB()
{
    return m_FogColourB;
}

const float& tWPInGameData_LightGlow::LightGlowCutoff()
{
    return m_LightGlowCutoff;
}

const float& tWPInGameData_LightGlow::LightGlowCutoffScale()
{
    return m_LightGlowCutoffScale;
}

const float& tWPInGameData_LightGlow::LightGlowCopyIntensity()
{
    return m_LightGlowCopyIntensity;
}

const float& tWPInGameData_LightGlow::LightGlowSourceIntensity()
{
    return m_LightGlowSourceIntensity;
}

const float& tWPInGameData_LightGlow::LightGlowFrameIntensity()
{
    return m_LightGlowFrameIntensity;
}

const float& tWPInGameData_LightGlow::LightGlowBlend2()
{
    return m_LightGlowBlend2;
}

const float& tWPInGameData_LightGlow::LightGlowBlend3()
{
    return m_LightGlowBlend3;
}

const float& tWPInGameData_ScreenTint::ScreenTintScaleR()
{
    return m_ScreenTintScaleR;
}

const float& tWPInGameData_ScreenTint::ScreenTintScaleG()
{
    return m_ScreenTintScaleG;
}

const float& tWPInGameData_ScreenTint::ScreenTintScaleB()
{
    return m_ScreenTintScaleB;
}

const float& tWPInGameData_ScreenTint::ScreenTintOffsetR()
{
    return m_ScreenTintOffsetR;
}

const float& tWPInGameData_ScreenTint::ScreenTintOffsetG()
{
    return m_ScreenTintOffsetG;
}

const float& tWPInGameData_ScreenTint::ScreenTintOffsetB()
{
    return m_ScreenTintOffsetB;
}

const float& tWPInGameData_SkyBox::SkyBoxRotation()
{
    return m_SkyBoxRotation;
}

const float& tWPInGameData_Sun::SunPitchOffset()
{
    return m_SunPitchOffset;
}

const float& tWPInGameData_Sun::SunYawOffset()
{
    return m_SunYawOffset;
}

const float& tWPInGameData_Sun::SunColorR()
{
    return m_SunColorR;
}

const float& tWPInGameData_Sun::SunColorG()
{
    return m_SunColorG;
}

const float& tWPInGameData_Sun::SunColorB()
{
    return m_SunColorB;
}

const float& tWPInGameData_Sun::SunIntensity()
{
    return m_SunIntensity;
}

const int& tWPInGameData_Sun::SunType()
{
    return m_SunType;
}

const float& tWPInGameData_Sun::LensIntensity()
{
    return m_LensIntensity;
}

const float& tWPInGameData_Sun::SunRadius()
{
    return m_SunRadius;
}

const float& tWPInGameData_Surface::SnowSparkleDensity()
{
    return m_SnowSparkleDensity;
}

const tWPNameField& tWPInGameData_Lighting::LightIrradianceName()
{
    return m_LightIrradianceName;
}

const tWPNameField& tWPInGameData_Lighting::ShadowIrradianceName()
{
    return m_ShadowIrradianceName;
}

const tWPNameField& tWPInGameData_Lighting::TunnelIrradianceName()
{
    return m_TunnelIrradianceName;
}

const tWPNameField& tWPInGameData_Lighting::ObjectIrradianceName()
{
    return m_ObjectIrradianceName;
}

const float& tWPInGameData_Lighting::AmbientLightIntensityOffset()
{
    return m_AmbientLightIntensityOffset;
}

const float& tWPInGameData_Lighting::RimLightIntensityOffset()
{
    return m_RimLightIntensityOffset;
}

const float& tWPInGameData_Weather::SnowIntensity()
{
    return m_SnowIntensity;
}

const float& tWPInGameData_Weather::FlakeSize()
{
    return m_FlakeSize;
}

const float& tWPInGameData_Weather::WindIntensity()
{
    return m_WindIntensity;
}

const float& tWPInGameData_Weather::WindRotation()
{
    return m_WindRotation;
}

const float& tWPInGameData_Weather::PlayerWindIntensity()
{
    return m_PlayerWindIntensity;
}

const float& tWPInGameData_Weather::Temperature()
{
    return m_Temperature;
}

const float& tWPInGameData_Weather::SnowFlurries()
{
    return m_SnowFlurries;
}

const float& tWPInGameData_Weather::SnowGravityMultiplier()
{
    return m_SnowGravityMultiplier;
}

const float& tWPInGameData_Weather::SnowFluffItensity()
{
    return m_SnowFluffItensity;
}

const float& tWPInGameData_Weather::SnowFluffWindIntensity()
{
    return m_SnowFluffWindIntensity;
}

const float& tWPInGameData_Weather::LightningChance()
{
    return m_LightningChance;
}

const float& tWPInGameData_Weather::SnowFlakeColourA()
{
    return m_SnowFlakeColourA;
}

const float& tWPInGameData_Weather::SnowFlakeColourR()
{
    return m_SnowFlakeColourR;
}

const float& tWPInGameData_Weather::SnowFlakeColourG()
{
    return m_SnowFlakeColourG;
}

const float& tWPInGameData_Weather::SnowFlakeColourB()
{
    return m_SnowFlakeColourB;
}

const float& tWPInGameData_Weather::SnowFluffColourA()
{
    return m_SnowFluffColourA;
}

const float& tWPInGameData_Weather::SnowFluffColourR()
{
    return m_SnowFluffColourR;
}

const float& tWPInGameData_Weather::SnowFluffColourG()
{
    return m_SnowFluffColourG;
}

const float& tWPInGameData_Weather::SnowFluffColourB()
{
    return m_SnowFluffColourB;
}

const int& tWPInGameData_Danger::Level()
{
    return m_Level;
}

const float& tWPInGameData_Danger::PointRate()
{
    return m_PointRate;
}

} // namespace ssx::online::ssx3::game
