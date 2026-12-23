// Copied from SSX 3 (the decomp's src/visualfx/renderstateman.h).
#ifndef VISUALFX_RENDERSTATEMAN_H
#define VISUALFX_RENDERSTATEMAN_H

#include "common.h"
#include "render/graphicsman.h"
#include "render/irradiance.h"
#include "argb.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

class cReplayFramePtr;
struct tPatchRecord;

// A world painter name that is swapped for its database ID the first time it is used. Size 0x8.
struct tWPNameField {
    // m_resolvedTag's value once m_nameId has replaced the name.
    enum { kResolved = 0x123400 };

    union {
        char m_name[8];
        struct {
            int m_nameId;
            int m_resolvedTag;
        } m_resolved;
    };

    // Starts empty: the lighting data constructor clears each name before filling it in.
    tWPNameField()
    {
        m_resolved.m_resolvedTag = 0;
        m_resolved.m_nameId = 0;
    }
};

bool operator!=(const tWPNameField& a, const tWPNameField& b);

struct tWPData;

// The world painter's in-game values. The getters are virtual on the PS2, in the PSP build's declaration order
// (slot 1 is Type; SnowFlakeColourR is slot 55 and SnowFlakeColourB slot 57). The vtable pointer is at 0x4.
// Declared up to slot 69 (setDefaults).
class tWPInGameData {
public:
    virtual const int& Type();
    virtual const int& Value();
    virtual const int& MixPreset();
    virtual const int& BankID();
    virtual const int& SpeechID();
    virtual const float& DrawDistance();
    virtual const float& FogDensity();
    virtual const float& FogNear();
    virtual const float& FogFar();
    virtual const float& FogColourR();
    virtual const float& FogColourG();
    virtual const float& FogColourB();
    virtual const float& LightGlowCutoff();
    virtual const float& LightGlowCutoffScale();
    virtual const float& LightGlowCopyIntensity();
    virtual const float& LightGlowSourceIntensity();
    virtual const float& LightGlowFrameIntensity();
    virtual const float& LightGlowBlend2();
    virtual const float& LightGlowBlend3();
    virtual const float& ScreenTintScaleR();
    virtual const float& ScreenTintScaleG();
    virtual const float& ScreenTintScaleB();
    virtual const float& ScreenTintOffsetR();
    virtual const float& ScreenTintOffsetG();
    virtual const float& ScreenTintOffsetB();
    virtual const float& SkyBoxRotation();
    virtual const float& SunPitchOffset();
    virtual const float& SunYawOffset();
    virtual const float& SunColorR();
    virtual const float& SunColorG();
    virtual const float& SunColorB();
    virtual const float& SunIntensity();
    virtual const int& SunType();
    virtual const float& LensIntensity();
    virtual const float& SunRadius();
    virtual const float& SnowSparkleDensity();
    virtual const tWPNameField& LightIrradianceName();
    virtual const tWPNameField& ShadowIrradianceName();
    virtual const tWPNameField& TunnelIrradianceName();
    virtual const tWPNameField& ObjectIrradianceName();
    virtual const float& AmbientLightIntensityOffset();
    virtual const float& RimLightIntensityOffset();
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
    virtual const int& Level();
    virtual const float& PointRate();
    // blend() calls debugBlend() (slot 67) before and after it moves the values towards data by t squared.
    virtual void blend(const tWPData* data, float t) = 0;
    virtual void debugBlend();
    virtual bool isEqual(const tWPData* data) = 0;
    virtual void setDefaults() = 0;

    // Unnamed (see docs/unnamed_symbols.md): move a value towards a target by a blend factor.
    void blend(int& value, const int& target, float blend);
    void blend(float& value, const float& target, float blend);

    /* 0x0 */ float m_wpTravelDistance;
    // vtable pointer at 0x4
};

// The world painter's answer for one position. Size 0x8.
struct tWorldPainterQuery {
    virtual ~tWorldPainterQuery() {}
    // Slot 2: pure here; cWorldPainterQuery answers it.
    virtual tWPInGameData* queryPosition(float x, float y, float travelDistance) = 0;

    /* 0x0 */ tWPInGameData* m_data;
    // vtable pointer at 0x4
};

// The lighting set (irradiance) of a view. Only the name at its start is declared.
// The render state for one view. Size 0xF0 on the PS2 (0xA0 in the PSP build). m_query[8] is the in-game query.
struct tRenderState {
    /* 0x00 */ tWorldPainterQuery* m_query[9];
    /* 0x24 */ float m_inTunnel;
    /* 0x28 */ tARGB m_colour;         // PSP 0x30
    /* 0x38 */ tARGB m_lightMapColour; // PSP 0x40
    /* 0x48 */ char Unknown48[0x8];
    /* 0x50 */ cIrradiance m_irradiance;

    // Moves both colours towards the new ones: all the way when snap is set, otherwise by 0.9.
    void blendToColour(const tARGB& colour, const tARGB& lightMapColour, bool snap);
    void blendToColour(const tARGB& colour, const tARGB& lightMapColour, float t);
};

// Blends the world painter's values into the render state of each view. Only the members used by decompiled
// code are declared.
class cRenderStateMan {
public:
    static cIrradiance& getCustomIrradiance();
    static cIrradiance& ShadowIrradiance(eRenderStateQueryId id);
    static cIrradiance& ObjectIrradiance(eRenderStateQueryId id);
    static float Temperature(eRenderStateQueryId id);
    static float RimLightIntensityOffset(eRenderStateQueryId id);
    static const tWPNameField& ShadowIrradianceName(eRenderStateQueryId id);
    static const tWPNameField& ObjectIrradianceName(eRenderStateQueryId id);
    static float SnowFlakeColourR(eRenderStateQueryId id);
    static int SunType(eRenderStateQueryId id);
    static float ScreenTintScaleR(eRenderStateQueryId id);
    static float ScreenTintScaleG(eRenderStateQueryId id);
    static float ScreenTintScaleB(eRenderStateQueryId id);
    static float ScreenTintOffsetR(eRenderStateQueryId id);
    static float ScreenTintOffsetG(eRenderStateQueryId id);
    static float ScreenTintOffsetB(eRenderStateQueryId id);
    static float SnowFluffItensity(eRenderStateQueryId id);
    static float WindIntensity(eRenderStateQueryId id);
    static float SnowSparkleDensity(eRenderStateQueryId id);
    static float SnowIntensity(eRenderStateQueryId id);
    static float SnowFlakeColourB(eRenderStateQueryId id);
    static float SnowFlakeColourG(eRenderStateQueryId id);
    static float AmbientLightIntensityOffset(eRenderStateQueryId id);
    static float DrawDistance(eRenderStateQueryId id);
    static float FlakeSize(eRenderStateQueryId id);
    static float FogColourB(eRenderStateQueryId id);
    static float FogColourG(eRenderStateQueryId id);
    static float FogColourR(eRenderStateQueryId id);
    // PSP name; inlined in the PS2 build.
    static tARGB fogColour(eRenderStateQueryId id) { return tARGB(1.0f, FogColourR(id), FogColourG(id), FogColourB(id)); }
    static float FogDensity(eRenderStateQueryId id);
    static float FogFar(eRenderStateQueryId id);
    static float FogNear(eRenderStateQueryId id);
    static float LensIntensity(eRenderStateQueryId id);
    static float LightGlowBlend2(eRenderStateQueryId id);
    static float LightGlowBlend3(eRenderStateQueryId id);
    static float LightGlowCopyIntensity(eRenderStateQueryId id);
    static float LightGlowCutoffScale(eRenderStateQueryId id);
    static float LightGlowCutoff(eRenderStateQueryId id);
    static float LightGlowFrameIntensity(eRenderStateQueryId id);
    static float LightGlowSourceIntensity(eRenderStateQueryId id);
    static float LightningChance(eRenderStateQueryId id);
    static float PlayerWindIntensity(eRenderStateQueryId id);
    static float SkyBoxRotation(eRenderStateQueryId id);
    static float SnowFlakeColourA(eRenderStateQueryId id);
    static float SnowFluffColourA(eRenderStateQueryId id);
    static float SnowFluffColourB(eRenderStateQueryId id);
    static float SnowFluffColourG(eRenderStateQueryId id);
    static float SnowFluffColourR(eRenderStateQueryId id);
    static float SnowFluffWindIntensity(eRenderStateQueryId id);
    static float SnowFlurries(eRenderStateQueryId id);
    static float SnowGravityMultiplier(eRenderStateQueryId id);
    static float SunColorB(eRenderStateQueryId id);
    static float SunColorG(eRenderStateQueryId id);
    static float SunColorR(eRenderStateQueryId id);
    static float SunIntensity(eRenderStateQueryId id);
    static float SunRadius(eRenderStateQueryId id);
    static float WindRotation(eRenderStateQueryId id);
    static float SunPitchOffset(eRenderStateQueryId id);
    static float SunYawOffset(eRenderStateQueryId id);
    static cIrradiance& getIrradiance(eRenderStateQueryId id);
    static const tWPNameField& LightIrradianceName(eRenderStateQueryId id);
    static cIrradiance& Irradiance(const tWPNameField& name);
    static void resolveIrradianceName(tWPNameField& name);
    static cIrradiance& LightIrradiance(eRenderStateQueryId id);
    static const tWPNameField& TunnelIrradianceName(eRenderStateQueryId id);
    static cIrradiance& TunnelIrradiance(eRenderStateQueryId id);

    static tRenderState m_state[kNumRenderStateQueryIds];
    static void setCustomIrradiance(const char* name);
    static void setInNIS(bool inNIS);
    static void update(eRenderStateQueryId id, float x, float y, float z);
    static void init();
    static void purge();
    static void resetQueries(eRenderStateQueryId id); // PORT: cWorldPainterMan::reset for one rider or view
    static float calculateIrradianceBlend(const tARGB& colour);
    // The colour and light-map colour of patch at (u, v) (PSP name and signature).
    static void calculatePatchColour(tPatchRecord* patch, float u, float v, tARGB& colour, tARGB& lightMapColour);
    static bool m_initialized;
    static bool m_doColourReset;     // snap the colour on the next ground patch (PSP name)
    static bool m_inNIS;
    static bool m_indoor;
    static bool isIndoor() { return m_indoor; }
    static void setIndoor(bool indoor) { m_indoor = indoor; } // PSP name
    static bool m_hasCustomIrradiance;
    // The far plane of the last camera update (PSP name; set by cCamera::updateCamMat).
    static float m_farPlane;
    static unsigned int m_sectionId; // PSP name
    static void setFarPlane(float farPlane) { m_farPlane = farPlane; } // PSP name
    // A name that replaces the world painter's irradiance names while m_hasCustomIrradiance is set.
    static tWPNameField m_customIrradiance;
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_RENDERSTATEMAN_H */
