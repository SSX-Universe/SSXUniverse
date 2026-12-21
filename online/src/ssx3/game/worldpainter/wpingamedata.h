// Copied from SSX 3 (the decomp's src/worldpainter/wpingamedata.h).
#ifndef WORLDPAINTER_WPINGAMEDATA_H
#define WORLDPAINTER_WPINGAMEDATA_H

#include "common.h"
#include "visualfx/renderstateman.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;

// A world painter data block as saved in the world file; each in-game data class compares itself with its own kind
// (PSP layouts).
struct tWPData {
    /* 0x0 */ float m_blendData;
};

struct tWPData_MusicTrigger : public tWPData {
    /* 0x4 */ int m_Type;
    /* 0x8 */ int m_Value;
};

struct tWPData_Mix : public tWPData {
    /* 0x4 */ int m_MixPreset;
};

struct tWPData_Ambience : public tWPData {
    /* 0x4 */ int m_BankID;
};

struct tWPData_Speech : public tWPData {
    /* 0x4 */ int m_SpeechID;
};

struct tWPData_Camera : public tWPData {
    /* 0x4 */ float m_DrawDistance;
};

struct tWPData_Fog : public tWPData {
    /* 0x4 */ float m_FogDensity;
    /* 0x8 */ float m_FogNear;
    /* 0xC */ float m_FogFar;
    /* 0x10 */ float m_FogColourR;
    /* 0x14 */ float m_FogColourG;
    /* 0x18 */ float m_FogColourB;
};

struct tWPData_LightGlow : public tWPData {
    /* 0x4 */ float m_LightGlowCutoff;
    /* 0x8 */ float m_LightGlowCutoffScale;
    /* 0xC */ float m_LightGlowCopyIntensity;
    /* 0x10 */ float m_LightGlowSourceIntensity;
    /* 0x14 */ float m_LightGlowFrameIntensity;
    /* 0x18 */ float m_LightGlowBlend2;
    /* 0x1C */ float m_LightGlowBlend3;
};

struct tWPData_ScreenTint : public tWPData {
    /* 0x4 */ float m_ScreenTintScaleR;
    /* 0x8 */ float m_ScreenTintScaleG;
    /* 0xC */ float m_ScreenTintScaleB;
    /* 0x10 */ float m_ScreenTintOffsetR;
    /* 0x14 */ float m_ScreenTintOffsetG;
    /* 0x18 */ float m_ScreenTintOffsetB;
};

struct tWPData_SkyBox : public tWPData {
    /* 0x4 */ float m_SkyBoxRotation;
};

struct tWPData_Sun : public tWPData {
    /* 0x4 */ float m_SunPitchOffset;
    /* 0x8 */ float m_SunYawOffset;
    /* 0xC */ float m_SunColorR;
    /* 0x10 */ float m_SunColorG;
    /* 0x14 */ float m_SunColorB;
    /* 0x18 */ float m_SunIntensity;
    /* 0x1C */ int m_SunType;
    /* 0x20 */ float m_LensIntensity;
    /* 0x24 */ float m_SunRadius;
};

struct tWPData_Surface : public tWPData {
    /* 0x4 */ float m_SnowSparkleDensity;
};

struct tWPData_Lighting : public tWPData {
    /* 0x4 */ tWPNameField m_LightIrradianceName;
    /* 0xC */ tWPNameField m_ShadowIrradianceName;
    /* 0x14 */ tWPNameField m_TunnelIrradianceName;
    /* 0x1C */ tWPNameField m_ObjectIrradianceName;
    /* 0x24 */ float m_AmbientLightIntensityOffset;
    /* 0x28 */ float m_RimLightIntensityOffset;
};

struct tWPData_Weather : public tWPData {
    /* 0x4 */ float m_SnowIntensity;
    /* 0x8 */ float m_FlakeSize;
    /* 0xC */ float m_WindIntensity;
    /* 0x10 */ float m_WindRotation;
    /* 0x14 */ float m_PlayerWindIntensity;
    /* 0x18 */ float m_Temperature;
    /* 0x1C */ float m_SnowFlurries;
    /* 0x20 */ float m_SnowGravityMultiplier;
    /* 0x24 */ float m_SnowFluffItensity;
    /* 0x28 */ float m_SnowFluffWindIntensity;
    /* 0x2C */ float m_LightningChance;
    /* 0x30 */ float m_SnowFlakeColourA;
    /* 0x34 */ float m_SnowFlakeColourR;
    /* 0x38 */ float m_SnowFlakeColourG;
    /* 0x3C */ float m_SnowFlakeColourB;
    /* 0x40 */ float m_SnowFluffColourA;
    /* 0x44 */ float m_SnowFluffColourR;
    /* 0x48 */ float m_SnowFluffColourG;
    /* 0x4C */ float m_SnowFluffColourB;
};

struct tWPData_Danger : public tWPData {
    /* 0x4 */ int m_Level;
    /* 0x8 */ float m_PointRate;
};

// The in-game values of one kind of world painter layer. Each value is followed by its last value (PSP layouts;
// the getters are in the PSP declaration order).

class tWPInGameData_MusicTrigger : public tWPInGameData {
public:
    tWPInGameData_MusicTrigger();
    virtual const int& Type();
    virtual const int& Value();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ int m_Type;
    /* 0x0C */ int m_lastType;
    /* 0x10 */ int m_Value;
    /* 0x14 */ int m_lastValue;
};

class tWPInGameData_Mix : public tWPInGameData {
public:
    tWPInGameData_Mix();
    virtual const int& MixPreset();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ int m_MixPreset;
    /* 0x0C */ int m_lastMixPreset;
};

class tWPInGameData_Ambience : public tWPInGameData {
public:
    tWPInGameData_Ambience();
    virtual const int& BankID();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ int m_BankID;
    /* 0x0C */ int m_lastBankID;
};

class tWPInGameData_Speech : public tWPInGameData {
public:
    tWPInGameData_Speech();
    virtual const int& SpeechID();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ int m_SpeechID;
    /* 0x0C */ int m_lastSpeechID;
};

class tWPInGameData_Camera : public tWPInGameData {
public:
    tWPInGameData_Camera();
    virtual const float& DrawDistance();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_DrawDistance;
    /* 0x0C */ float m_lastDrawDistance;
};

class tWPInGameData_Fog : public tWPInGameData {
public:
    tWPInGameData_Fog();
    virtual const float& FogDensity();
    virtual const float& FogNear();
    virtual const float& FogFar();
    virtual const float& FogColourR();
    virtual const float& FogColourG();
    virtual const float& FogColourB();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_FogDensity;
    /* 0x0C */ float m_lastFogDensity;
    /* 0x10 */ float m_FogNear;
    /* 0x14 */ float m_lastFogNear;
    /* 0x18 */ float m_FogFar;
    /* 0x1C */ float m_lastFogFar;
    /* 0x20 */ float m_FogColourR;
    /* 0x24 */ float m_lastFogColourR;
    /* 0x28 */ float m_FogColourG;
    /* 0x2C */ float m_lastFogColourG;
    /* 0x30 */ float m_FogColourB;
    /* 0x34 */ float m_lastFogColourB;
};

class tWPInGameData_LightGlow : public tWPInGameData {
public:
    tWPInGameData_LightGlow();
    virtual const float& LightGlowCutoff();
    virtual const float& LightGlowCutoffScale();
    virtual const float& LightGlowCopyIntensity();
    virtual const float& LightGlowSourceIntensity();
    virtual const float& LightGlowFrameIntensity();
    virtual const float& LightGlowBlend2();
    virtual const float& LightGlowBlend3();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_LightGlowCutoff;
    /* 0x0C */ float m_lastLightGlowCutoff;
    /* 0x10 */ float m_LightGlowCutoffScale;
    /* 0x14 */ float m_lastLightGlowCutoffScale;
    /* 0x18 */ float m_LightGlowCopyIntensity;
    /* 0x1C */ float m_lastLightGlowCopyIntensity;
    /* 0x20 */ float m_LightGlowSourceIntensity;
    /* 0x24 */ float m_lastLightGlowSourceIntensity;
    /* 0x28 */ float m_LightGlowFrameIntensity;
    /* 0x2C */ float m_lastLightGlowFrameIntensity;
    /* 0x30 */ float m_LightGlowBlend2;
    /* 0x34 */ float m_lastLightGlowBlend2;
    /* 0x38 */ float m_LightGlowBlend3;
    /* 0x3C */ float m_lastLightGlowBlend3;
};

class tWPInGameData_ScreenTint : public tWPInGameData {
public:
    tWPInGameData_ScreenTint();
    virtual const float& ScreenTintScaleR();
    virtual const float& ScreenTintScaleG();
    virtual const float& ScreenTintScaleB();
    virtual const float& ScreenTintOffsetR();
    virtual const float& ScreenTintOffsetG();
    virtual const float& ScreenTintOffsetB();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_ScreenTintScaleR;
    /* 0x0C */ float m_lastScreenTintScaleR;
    /* 0x10 */ float m_ScreenTintScaleG;
    /* 0x14 */ float m_lastScreenTintScaleG;
    /* 0x18 */ float m_ScreenTintScaleB;
    /* 0x1C */ float m_lastScreenTintScaleB;
    /* 0x20 */ float m_ScreenTintOffsetR;
    /* 0x24 */ float m_lastScreenTintOffsetR;
    /* 0x28 */ float m_ScreenTintOffsetG;
    /* 0x2C */ float m_lastScreenTintOffsetG;
    /* 0x30 */ float m_ScreenTintOffsetB;
    /* 0x34 */ float m_lastScreenTintOffsetB;
};

class tWPInGameData_SkyBox : public tWPInGameData {
public:
    tWPInGameData_SkyBox();
    virtual const float& SkyBoxRotation();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_SkyBoxRotation;
    /* 0x0C */ float m_lastSkyBoxRotation;
};

class tWPInGameData_Sun : public tWPInGameData {
public:
    tWPInGameData_Sun();
    virtual const float& SunPitchOffset();
    virtual const float& SunYawOffset();
    virtual const float& SunColorR();
    virtual const float& SunColorG();
    virtual const float& SunColorB();
    virtual const float& SunIntensity();
    virtual const int& SunType();
    virtual const float& LensIntensity();
    virtual const float& SunRadius();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_SunPitchOffset;
    /* 0x0C */ float m_lastSunPitchOffset;
    /* 0x10 */ float m_SunYawOffset;
    /* 0x14 */ float m_lastSunYawOffset;
    /* 0x18 */ float m_SunColorR;
    /* 0x1C */ float m_lastSunColorR;
    /* 0x20 */ float m_SunColorG;
    /* 0x24 */ float m_lastSunColorG;
    /* 0x28 */ float m_SunColorB;
    /* 0x2C */ float m_lastSunColorB;
    /* 0x30 */ float m_SunIntensity;
    /* 0x34 */ float m_lastSunIntensity;
    /* 0x38 */ int m_SunType;
    /* 0x3C */ int m_lastSunType;
    /* 0x40 */ float m_LensIntensity;
    /* 0x44 */ float m_lastLensIntensity;
    /* 0x48 */ float m_SunRadius;
    /* 0x4C */ float m_lastSunRadius;
};

class tWPInGameData_Surface : public tWPInGameData {
public:
    tWPInGameData_Surface();
    virtual const float& SnowSparkleDensity();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_SnowSparkleDensity;
    /* 0x0C */ float m_lastSnowSparkleDensity;
};

class tWPInGameData_Lighting : public tWPInGameData {
public:
    tWPInGameData_Lighting();
    virtual const tWPNameField& LightIrradianceName();
    virtual const tWPNameField& ShadowIrradianceName();
    virtual const tWPNameField& TunnelIrradianceName();
    virtual const tWPNameField& ObjectIrradianceName();
    virtual const float& AmbientLightIntensityOffset();
    virtual const float& RimLightIntensityOffset();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ tWPNameField m_LightIrradianceName;
    /* 0x10 */ tWPNameField m_lastLightIrradianceName;
    /* 0x18 */ tWPNameField m_ShadowIrradianceName;
    /* 0x20 */ tWPNameField m_lastShadowIrradianceName;
    /* 0x28 */ tWPNameField m_TunnelIrradianceName;
    /* 0x30 */ tWPNameField m_lastTunnelIrradianceName;
    /* 0x38 */ tWPNameField m_ObjectIrradianceName;
    /* 0x40 */ tWPNameField m_lastObjectIrradianceName;
    /* 0x48 */ float m_AmbientLightIntensityOffset;
    /* 0x4C */ float m_lastAmbientLightIntensityOffset;
    /* 0x50 */ float m_RimLightIntensityOffset;
    /* 0x54 */ float m_lastRimLightIntensityOffset;
};

class tWPInGameData_Weather : public tWPInGameData {
public:
    tWPInGameData_Weather();
    virtual const float& SnowIntensity();
    virtual const float& FlakeSize();
    virtual const float& WindIntensity();
    virtual const float& WindRotation();
    virtual const float& PlayerWindIntensity();
    virtual const float& Temperature();
    virtual const float& SnowFlurries();
    virtual const float& SnowGravityMultiplier();
    virtual const float& SnowFluffItensity();
    virtual const float& SnowFluffWindIntensity();
    virtual const float& LightningChance();
    virtual const float& SnowFlakeColourA();
    virtual const float& SnowFlakeColourR();
    virtual const float& SnowFlakeColourG();
    virtual const float& SnowFlakeColourB();
    virtual const float& SnowFluffColourA();
    virtual const float& SnowFluffColourR();
    virtual const float& SnowFluffColourG();
    virtual const float& SnowFluffColourB();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ float m_SnowIntensity;
    /* 0x0C */ float m_lastSnowIntensity;
    /* 0x10 */ float m_FlakeSize;
    /* 0x14 */ float m_lastFlakeSize;
    /* 0x18 */ float m_WindIntensity;
    /* 0x1C */ float m_lastWindIntensity;
    /* 0x20 */ float m_WindRotation;
    /* 0x24 */ float m_lastWindRotation;
    /* 0x28 */ float m_PlayerWindIntensity;
    /* 0x2C */ float m_lastPlayerWindIntensity;
    /* 0x30 */ float m_Temperature;
    /* 0x34 */ float m_lastTemperature;
    /* 0x38 */ float m_SnowFlurries;
    /* 0x3C */ float m_lastSnowFlurries;
    /* 0x40 */ float m_SnowGravityMultiplier;
    /* 0x44 */ float m_lastSnowGravityMultiplier;
    /* 0x48 */ float m_SnowFluffItensity;
    /* 0x4C */ float m_lastSnowFluffItensity;
    /* 0x50 */ float m_SnowFluffWindIntensity;
    /* 0x54 */ float m_lastSnowFluffWindIntensity;
    /* 0x58 */ float m_LightningChance;
    /* 0x5C */ float m_lastLightningChance;
    /* 0x60 */ float m_SnowFlakeColourA;
    /* 0x64 */ float m_lastSnowFlakeColourA;
    /* 0x68 */ float m_SnowFlakeColourR;
    /* 0x6C */ float m_lastSnowFlakeColourR;
    /* 0x70 */ float m_SnowFlakeColourG;
    /* 0x74 */ float m_lastSnowFlakeColourG;
    /* 0x78 */ float m_SnowFlakeColourB;
    /* 0x7C */ float m_lastSnowFlakeColourB;
    /* 0x80 */ float m_SnowFluffColourA;
    /* 0x84 */ float m_lastSnowFluffColourA;
    /* 0x88 */ float m_SnowFluffColourR;
    /* 0x8C */ float m_lastSnowFluffColourR;
    /* 0x90 */ float m_SnowFluffColourG;
    /* 0x94 */ float m_lastSnowFluffColourG;
    /* 0x98 */ float m_SnowFluffColourB;
    /* 0x9C */ float m_lastSnowFluffColourB;
};

class tWPInGameData_Danger : public tWPInGameData {
public:
    tWPInGameData_Danger();
    virtual const int& Level();
    virtual const float& PointRate();
    virtual void blend(const tWPData* data, float t);
    void debugBlend();
    bool isEqual(const tWPData* data);
    void setDefaults();

    /* 0x08 */ int m_Level;
    /* 0x0C */ int m_lastLevel;
    /* 0x10 */ float m_PointRate;
    /* 0x14 */ float m_lastPointRate;
};

} // namespace ssx::online::ssx3::game

#endif /* WORLDPAINTER_WPINGAMEDATA_H */
