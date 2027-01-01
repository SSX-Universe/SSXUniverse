// Copied from SSX 3 (the decomp's src/visualfx/renderstateman.cpp).
#include "common.h"
#include "intersect/bxnash.h"
#include <string.h>
#include "eamath.h"
#include "visualfx/renderstateman.h"
#include "render/irradiance.h"
#include "outside.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "main/sectionman.h"
#include "ai/airpredictor.h"
#include "ai/rider.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "render/graphicsman.h"
#include "worldpainter/worldpainterman.h"
#include "worldpainter/worldpainterquery.h"
#include "confman/cmrender.h"

namespace ssx::online::ssx3::game {

// The world painter region types each render state queries are worldpainterquery.h's kWPR_* statics (this unit's
// copies, at 0x004A5560..0x004A55A0 in retail).

void cRenderStateMan::purge()
{
    if (m_initialized) {
        for (int i = 0; i < kNumRenderStateQueryIds; i++) {
            for (int j = 0; j < 9; j++) {
                delete m_state[i].m_query[j];
            }
        }
    }
    m_initialized = false;
}

void cRenderStateMan::init()
{
    cWorldPainterMan* painter = SSXApp->getGame()->getWorld()->m_pWorldPainterMan;
    for (int i = 0; i < kNumRenderStateQueryIds; i++) {
        tWorldPainterQuery* query = painter->getQuery(kWPR_Camera);
        tRenderState& state = m_state[i];
        state.m_query[0] = query;
        state.m_query[1] = painter->getQuery(kWPR_Fog);
        state.m_query[2] = painter->getQuery(kWPR_LightGlow);
        state.m_query[3] = painter->getQuery(kWPR_ScreenTint);
        state.m_query[4] = painter->getQuery(kWPR_SkyBox);
        state.m_query[5] = painter->getQuery(kWPR_Sun);
        state.m_query[6] = painter->getQuery(kWPR_Surface);
        state.m_query[7] = painter->getQuery(kWPR_Lighting);
        state.m_query[8] = painter->getQuery(kWPR_Weather);
        state.m_inTunnel = 0.0f;
        m_state[i].m_colour.set(1.0f, 1.0f, 1.0f, 1.0f);
        m_state[i].m_lightMapColour.set(1.0f, 1.0f, 1.0f, 1.0f);
    }
    m_initialized = true;
}

// PORT: the next update takes the place's values at once instead of fading to them.
void cRenderStateMan::resetQueries(eRenderStateQueryId id)
{
    if (!m_initialized) return; // ONLINE: riders are made before the course is there, and tests have none
    for (int i = 0; i < 9; i++) {
        m_state[id].m_query[i]->m_data->m_wpTravelDistance = -99999.0f;
    }
}

// Moves both colours towards the new ones: all the way when snap is set, otherwise by 0.9.
void tRenderState::blendToColour(const tARGB& colour, const tARGB& lightMapColour, bool snap)
{
    float t = tickPart(0.9f);
    if (snap) {
        t = 1.0f;
    }
    m_colour = m_colour * (1.0f - t) + colour * t;
    m_lightMapColour = m_lightMapColour * (1.0f - t) + lightMapColour * t;
}

void tRenderState::blendToColour(const tARGB& colour, const tARGB& lightMapColour, float t)
{
    t = tickPart(t);
    m_colour = m_colour * (1.0f - t) + colour * t;
    m_lightMapColour = m_lightMapColour * (1.0f - t) + lightMapColour * t;
}

// A cRenderStateMan static that only update uses (the name isn't known; see docs/unnamed_symbols.md):
extern float kIrradianceBlend; // the share of the new irradiance blended in each update
// kDefaultGroundColour, kDefaultLightMapColour: the colours an airborne rider starts from (set up by func_002F6B88).
extern tARGB kDefaultGroundColour;
extern tARGB kDefaultLightMapColour;

// Queries the world painter for this view at (x, y, z), then for a player view follows the ground (or landing)
// patch's colour and blends the lighting towards the tunnel or the patch-lit irradiance.
void cRenderStateMan::update(eRenderStateQueryId id, float x, float y, float z)
{
    if (!SSXApp->getGame()->getNash()->isWorld()) { // ONLINE
        onlineUpdateWind(id, x, y);
    }
    // ONLINE: with several views, each by the part of the mountain that its own rider is on, not all by the first one's; with
    // one that watches somebody else, its camera by the part that one is on. So are riders whom another machine moves, whose
    // ride asks nothing of this; what one that is ridden here finds stays as it is, whoever is watched.
    const unsigned int current = cWorldPainterMan::m_iCurrSection;
    cGameViewMan* views = SSXApp->getGame()->ViewMan;
    cAI* riders = SSXApp->getGame()->getAI();
    if (views && views->NumViews == 1 && SSXApp->Followed >= 0 && static_cast<unsigned int>(id) >= eRSCamera0) {
        if (SSXApp->PaintedSection[SSXApp->Followed] >= 0) {
            cWorldPainterMan::m_iCurrSection = SSXApp->PaintedSection[SSXApp->Followed];
        }
    } else if (views && (views->NumViews > 1 || (id < eRSCamera0 && riders->getRider(id) && riders->getRider(id)->Elsewhere))) {
        cRider* rider = id < eRSCamera0 ? SSXApp->getGame()->getAI()->getRider(id)
                                        : views->getView(id - eRSCamera0)->getChaseController()->getTarget()->getRider();
        if (rider && SSXApp->PaintedSection[rider->getAIIndex()] >= 0) {
            cWorldPainterMan::m_iCurrSection = SSXApp->PaintedSection[rider->getAIIndex()];
        }
    }
    for (int i = 0; i < 9; i++) {
        // The queries are cWorldPainterQuery objects (see cWorldPainterMan::getQuery).
        static_cast<cWorldPainterQuery*>(m_state[id].m_query[i])->queryPosition(x, y, z);
    }
    cWorldPainterMan::m_iCurrSection = current;
    if (static_cast<unsigned int>(id) >= eRSCamera0) {
        return;
    }
    if (m_inNIS && id == eRSPlayer0) {
        cSectionMan* sections = SSXApp->getGame()->getSectionMan();
        unsigned int section = sections->getWorldSectionIDFromBELocationID(sections->mBELocationID);
        if (SSXApp->getGame()->getWorld()->m_pWorldCache->m_WorldView.isSectionIDActive(section) &&
            section != m_sectionId) {
            cWorldPainterMan::m_iCurrSection = section;
            m_sectionId = section;
        }
    }
    cRider* rider = SSXApp->getGame()->getAI()->getRider(id);
    float previous = m_state[id].m_inTunnel * tickKeep(0.9f);
    m_state[id].m_inTunnel = rider->isInTunnel() ? previous + tickPart(0.1f) : previous;
    tPatchRecord* patch;
    tResourceID rid = SSXApp->getGame()->getNash()->isWorld() ? rider->PatchRID : tResourceID::Invalid(); // ONLINE
    if (rid != tResourceID::Invalid()) {
        patch = cWorld::getTheWorld()->getPatchResource(rid);
        SSXApp->PaintedSection[id] = rid.m_Section; // ONLINE
        if (id == eRSPlayer0) {
            cWorldPainterMan::m_iCurrSection = rid.m_Section;
            m_sectionId = rid.m_Section;
        }
    } else {
        patch = 0;
    }
    const t2Vector& uv = rider->PatchUV;
    if (rider->getMotionState() == MS_Air) {
        tARGB colour = kDefaultGroundColour;
        tARGB lightMapColour = kDefaultLightMapColour;
        float blend = 0.02f;
        if (rider->AirPredictor->isSimDone()) {
            tResourceID landRid = SSXApp->getGame()->getNash()->isWorld() ? rider->AirPredictor->GuessLandPatchRID
                                                                          : tResourceID::Invalid(); // ONLINE
            float total = rider->AirPredictor->TotalAirTime;
            float left = rider->AirPredictor->getAirTimeLeft();
            if (landRid != tResourceID::Invalid()) {
                float fadeTime = ps2_min((ps2_max(total * 0.5f, 2.0f)), total);
                total -= fadeTime;
                if (fadeTime < left) {
                    blend = bracket(0.0f, (total - (left - fadeTime)) / total, 0.1f);
                } else {
                    tPatchRecord* land = cWorld::getTheWorld()->getPatchResource(landRid);
                    calculatePatchColour(land, rider->AirPredictor->GuessLandPatchUV.x,
                                         rider->AirPredictor->GuessLandPatchUV.y, colour, lightMapColour);
                    if (0.0f < fadeTime) {
                        blend = bracket(0.0f, (fadeTime - left) / fadeTime, 0.1f);
                    } else {
                        blend = 1.0f;
                    }
                }
            }
        }
        m_state[id].blendToColour(colour, lightMapColour, blend);
        m_doColourReset = true;
    } else if (patch == 0 || !cWorld::getTheWorld()->isValid(patch)) {
        tARGB colour; // ONLINE: on a course that isn't the game's own world, that of its ground
        if (!SSXApp->getGame()->getNash()->isWorld() && onlineGroundColour(rider->SurfacePos, colour)) {
            m_state[id].blendToColour(colour, kDefaultLightMapColour, rider->getMotionState() == MS_Ground && m_doColourReset);
            m_doColourReset = rider->getMotionState() != MS_Ground;
        } else {
            m_doColourReset = true;
            m_state[id].blendToColour(tARGB(0.0f, 1.0f, 1.0f, 1.0f), kDefaultLightMapColour, false);
        }
    } else if (rider->getMotionState() == MS_Railslide) {
        m_doColourReset = true;
    } else {
        tARGB colour;
        tARGB lightMapColour;
        calculatePatchColour(patch, uv.x, uv.y, colour, lightMapColour);
        m_state[id].blendToColour(colour, lightMapColour, m_doColourReset);
        m_doColourReset = false;
    }

    const float irradianceBlend = tickPart(kIrradianceBlend);
    bool inTunnel = m_state[id].m_inTunnel > 0.1f;
    if (inTunnel) {
        m_state[id].m_irradiance = static_cast<const cIrradiance&>(TunnelIrradiance(id)) * irradianceBlend +
                             m_state[id].m_irradiance * (1.0f - irradianceBlend);
    } else {
        cIrradiance light = LightIrradiance(id);
        cIrradiance shadow = ShadowIrradiance(id);
        float lit = calculateIrradianceBlend(m_state[id].m_lightMapColour) * AmbientLightIntensityOffset(id);
        m_state[id].m_irradiance = (light * lit + shadow * (1.0f - lit)) * irradianceBlend +
                                   m_state[id].m_irradiance * (1.0f - irradianceBlend);
    }
}

// ColourScale: a colour the static initialiser sets up (func_002F6B88).
extern tARGB ColourScale;

// Samples a patch's base texture and light map at (u, v) and gives the lit colour and the light map's share of it.
void cRenderStateMan::calculatePatchColour(tPatchRecord* patch, float u, float v, tARGB& colour, tARGB& lightMapColour)
{
    tARGB lightMap(0.0f, 0.0f, 0.0f, 0.0f);
    tARGB base(0.0f, 0.0f, 0.0f, 0.0f);
    if (patch == 0 || !cWorld::getTheWorld()->isValid(patch)) {
        return;
    }
    for (int i = 0; i < 3; i++) {
        if (((patch->m_iFlags >> (i * 3)) & 7) == 5) {
            float mapU = patch->m_fMapScale[0].x + patch->m_fMapScale[1].x * bracket(0.0f, u, 1.0f);
            float mapV = patch->m_fMapScale[0].y + patch->m_fMapScale[1].y * bracket(0.0f, v, 1.0f);
            lightMap = cGraphicsMan::TheGraphicsMan->GetTexel(patch->m_sTextures[i], mapU, mapV, GM_FILTER_LINEAR);
        }
        if (((patch->m_iFlags >> (i * 3)) & 7) == 1) {
            const t2Vector* uv = patch->m_fUV0;
            float x0 = uv[0].x + (uv[2].x - uv[0].x) * u;
            float x1 = uv[1].x + (uv[3].x - uv[1].x) * u;
            float y0 = uv[0].y + (uv[1].y - uv[0].y) * v;
            float y1 = uv[2].y + (uv[3].y - uv[2].y) * v;
            float x = x0 + (x1 - x0) * v + 1000.0f;
            float y = y0 + (y1 - y0) * u + 1000.0f;
            base = cGraphicsMan::TheGraphicsMan->GetTexel(patch->m_sTextures[i], x - static_cast<int>(x),
                                                          y - static_cast<int>(y), GM_FILTER_LINEAR);
        }
    }
    float scale = lightMap.A * 2.0f;
    colour = (base - lightMap) * ColourScale * scale;
    lightMapColour = tARGB(colour.A / base.A, colour.R / base.R, colour.G / base.G, colour.B / base.B);
    colour.A = 0.5f;
    lightMapColour.A = 0.5f;
}

// How far a colour's intensity is between the two blend thresholds, on a curve. The PSP build reads the
// thresholds and the exponent from globals and calls fLog/fExp; here they are constants the compiler folds,
// and the curve is fPow (the exponent is loaded before the logf call).
float cRenderStateMan::calculateIrradianceBlend(const tARGB& colour)
{
    const float threshold0 = 0.1f;
    const float threshold1 = 0.45f;
    const float exponent = cfm_sav::Render_VisualFX_RenderState_IrradianceIntensityPower;
    float intensity = colour.getIntensity();
    float lo, hi;
    if (threshold1 <= threshold0) {
        lo = threshold1;
        hi = threshold0;
    } else {
        lo = threshold0;
        hi = threshold1;
    }
    if (intensity <= lo) {
        return 0.0f;
    }
    if (hi <= intensity) {
        return 1.0f;
    }
    intensity = (intensity - lo) / EA::Math::fAbs(hi - lo);
    return bracket(0.0f, EA::Math::fPow(intensity, exponent), 1.0f);
}

cIrradiance& cRenderStateMan::getIrradiance(eRenderStateQueryId id)
{
    return m_state[id].m_irradiance;
}

void cRenderStateMan::resolveIrradianceName(tWPNameField& name)
{
    name.m_resolved.m_nameId = cIrradianceDataBase::TheDataBase.GetIDByName(name.m_name);
    name.m_resolved.m_resolvedTag = tWPNameField::kResolved;
}

cIrradiance& cRenderStateMan::Irradiance(const tWPNameField& name)
{
    if (name.m_resolved.m_resolvedTag != tWPNameField::kResolved) {
        if (name.m_name[0] == '\0') {
            return cIrradianceDataBase::GetTheDataBase().Get();
        }
        resolveIrradianceName(const_cast<tWPNameField&>(name));
    }
    return cIrradianceDataBase::GetTheDataBase().Get(name.m_resolved.m_nameId);
}

float cRenderStateMan::SunPitchOffset(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunPitchOffset();
}

float cRenderStateMan::SunYawOffset(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunYawOffset();
}

float cRenderStateMan::SunColorR(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunColorR();
}

float cRenderStateMan::SunColorG(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunColorG();
}

float cRenderStateMan::SunColorB(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunColorB();
}

float cRenderStateMan::SunIntensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunIntensity();
}

int cRenderStateMan::SunType(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunType();
}

float cRenderStateMan::LensIntensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->LensIntensity();
}

float cRenderStateMan::SunRadius(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[5]->m_data;
    return data->SunRadius();
}

cIrradiance& cRenderStateMan::getCustomIrradiance()
{
    return Irradiance(m_customIrradiance);
}

cIrradiance& cRenderStateMan::LightIrradiance(eRenderStateQueryId id)
{
    return Irradiance(LightIrradianceName(id));
}

cIrradiance& cRenderStateMan::ShadowIrradiance(eRenderStateQueryId id)
{
    return Irradiance(ShadowIrradianceName(id));
}

cIrradiance& cRenderStateMan::TunnelIrradiance(eRenderStateQueryId id)
{
    return Irradiance(TunnelIrradianceName(id));
}

cIrradiance& cRenderStateMan::ObjectIrradiance(eRenderStateQueryId id)
{
    return Irradiance(ObjectIrradianceName(id));
}

float cRenderStateMan::DrawDistance(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[0]->m_data;
    return data->DrawDistance();
}

float cRenderStateMan::SkyBoxRotation(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[4]->m_data;
    return data->SkyBoxRotation();
}

float cRenderStateMan::SnowIntensity(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 0.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[8]->m_data;
        result = data->SnowIntensity() * (1.0f - state.m_inTunnel);
    }
    return result;
}

float cRenderStateMan::FlakeSize(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->FlakeSize();
}

float cRenderStateMan::WindIntensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->WindIntensity() * (1.0f - state.m_inTunnel);
}

float cRenderStateMan::WindRotation(eRenderStateQueryId id)
{
    if (!SSXApp->getGame()->getNash()->isWorld()) { // ONLINE
        return onlineWindRotation(id);
    }
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->WindRotation();
}

float cRenderStateMan::SnowFlurries(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFlurries();
}

float cRenderStateMan::SnowFluffItensity(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 0.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[8]->m_data;
        result = data->SnowFluffItensity();
    }
    return result;
}

float cRenderStateMan::SnowFluffWindIntensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFluffWindIntensity();
}

float cRenderStateMan::SnowGravityMultiplier(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowGravityMultiplier();
}

float cRenderStateMan::Temperature(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->Temperature();
}

float cRenderStateMan::LightningChance(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->LightningChance();
}

float cRenderStateMan::SnowFlakeColourA(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFlakeColourA();
}

float cRenderStateMan::SnowFlakeColourR(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFlakeColourR();
}

float cRenderStateMan::SnowFlakeColourG(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFlakeColourG();
}

float cRenderStateMan::SnowFlakeColourB(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFlakeColourB();
}

float cRenderStateMan::SnowFluffColourA(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFluffColourA();
}

float cRenderStateMan::SnowFluffColourR(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFluffColourR();
}

float cRenderStateMan::SnowFluffColourG(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFluffColourG();
}

float cRenderStateMan::SnowFluffColourB(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->SnowFluffColourB();
}

float cRenderStateMan::FogDensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[1]->m_data;
    return data->FogDensity();
}

float cRenderStateMan::FogNear(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[1]->m_data;
    return data->FogNear();
}

float cRenderStateMan::FogFar(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[1]->m_data;
    return data->FogFar();
}

float cRenderStateMan::FogColourR(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[1]->m_data;
    return data->FogColourR();
}

float cRenderStateMan::FogColourG(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[1]->m_data;
    return data->FogColourG();
}

float cRenderStateMan::FogColourB(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[1]->m_data;
    return data->FogColourB();
}

float cRenderStateMan::ScreenTintScaleR(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 1.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[3]->m_data;
        result = data->ScreenTintScaleR();
    }
    return result;
}

float cRenderStateMan::ScreenTintScaleG(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 1.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[3]->m_data;
        result = data->ScreenTintScaleG();
    }
    return result;
}

float cRenderStateMan::ScreenTintScaleB(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 1.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[3]->m_data;
        result = data->ScreenTintScaleB();
    }
    return result;
}

float cRenderStateMan::ScreenTintOffsetR(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 0.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[3]->m_data;
        result = data->ScreenTintOffsetR();
    }
    return result;
}

float cRenderStateMan::ScreenTintOffsetG(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 0.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[3]->m_data;
        result = data->ScreenTintOffsetG();
    }
    return result;
}

float cRenderStateMan::ScreenTintOffsetB(eRenderStateQueryId id)
{
    float result;
    if (isIndoor()) {
        result = 0.0f;
    } else {
        tRenderState& state = m_state[id];
        tWPInGameData* data = state.m_query[3]->m_data;
        result = data->ScreenTintOffsetB();
    }
    return result;
}

float cRenderStateMan::LightGlowCutoff(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[2]->m_data;
    return data->LightGlowCutoff();
}

float cRenderStateMan::LightGlowCutoffScale(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[2]->m_data;
    return data->LightGlowCutoffScale();
}

float cRenderStateMan::LightGlowCopyIntensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[2]->m_data;
    return data->LightGlowCopyIntensity();
}

float cRenderStateMan::LightGlowSourceIntensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[2]->m_data;
    return data->LightGlowSourceIntensity();
}

float cRenderStateMan::LightGlowFrameIntensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[2]->m_data;
    return data->LightGlowFrameIntensity();
}

float cRenderStateMan::LightGlowBlend2(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[2]->m_data;
    return data->LightGlowBlend2();
}

float cRenderStateMan::LightGlowBlend3(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[2]->m_data;
    return data->LightGlowBlend3();
}

float cRenderStateMan::RimLightIntensityOffset(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[7]->m_data;
    return data->RimLightIntensityOffset();
}

float cRenderStateMan::AmbientLightIntensityOffset(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[7]->m_data;
    return data->AmbientLightIntensityOffset();
}

float cRenderStateMan::SnowSparkleDensity(eRenderStateQueryId id)
{
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[6]->m_data;
    return data->SnowSparkleDensity() * (1.0f - state.m_inTunnel);
}

float cRenderStateMan::PlayerWindIntensity(eRenderStateQueryId id)
{
    if (!SSXApp->getGame()->getNash()->isWorld()) { // ONLINE
        return onlineWindSpeed(id);
    }
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[8]->m_data;
    return data->PlayerWindIntensity();
}

const tWPNameField& cRenderStateMan::LightIrradianceName(eRenderStateQueryId id)
{
    if (m_hasCustomIrradiance) {
        return m_customIrradiance;
    }
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[7]->m_data;
    return data->LightIrradianceName();
}

const tWPNameField& cRenderStateMan::ShadowIrradianceName(eRenderStateQueryId id)
{
    if (m_hasCustomIrradiance) {
        return m_customIrradiance;
    }
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[7]->m_data;
    return data->ShadowIrradianceName();
}

const tWPNameField& cRenderStateMan::TunnelIrradianceName(eRenderStateQueryId id)
{
    if (m_hasCustomIrradiance) {
        return m_customIrradiance;
    }
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[7]->m_data;
    return data->TunnelIrradianceName();
}

const tWPNameField& cRenderStateMan::ObjectIrradianceName(eRenderStateQueryId id)
{
    if (m_hasCustomIrradiance) {
        return m_customIrradiance;
    }
    tRenderState& state = m_state[id];
    tWPInGameData* data = state.m_query[7]->m_data;
    return data->ObjectIrradianceName();
}

// Each player state's in-game query is saved twice, as in the PSP build.
// Each player state's in-game query is saved twice, as in the PSP build.
// The plants only sway during an in-game sequence.
void cRenderStateMan::setInNIS(bool inNIS)
{
    m_inNIS = inNIS;
    // ONLINE: no plants are drawn (render/plants), in a cut scene or out of one.
}

void cRenderStateMan::setCustomIrradiance(const char* name)
{
    if (name == 0) {
        m_hasCustomIrradiance = false;
    } else {
        strcpy(m_customIrradiance.m_name, name);
        m_hasCustomIrradiance = true;
    }
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
bool cRenderStateMan::m_doColourReset = true;
bool cRenderStateMan::m_inNIS = false;
bool cRenderStateMan::m_indoor = false;
bool cRenderStateMan::m_hasCustomIrradiance = false;
float cRenderStateMan::m_farPlane = 30000.0f;
unsigned int cRenderStateMan::m_sectionId = 0xFFFFFFFF;

} // namespace ssx::online::ssx3::game
