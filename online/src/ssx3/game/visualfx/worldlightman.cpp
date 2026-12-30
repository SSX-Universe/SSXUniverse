// Copied from SSX 3 (the decomp's src/visualfx/worldlightman.cpp).
#include "common.h"
#include "outside.h"
#include "visualfx/renderstateman.h"
#include "visualfx/worldlightman.h"
#include "render/irradiance.h"
#include "render/graphicsman.h"
#include "eamath.h"
#include "world/chunkresolve.h"
#include "worldpainter/worldpainterquery.h"
#include "world/world.h"
#include "worldpainter/worldpainterman.h"
#include "object/flexrailnode.h"
#include "object/instancenode.h"

namespace ssx::online::ssx3::game {

// Looks up an instance's irradiance in the world light manager (bit 12 of its flags asks for a refresh).
cIrradiance* getInstanceLights(tInstanceRecord* instance)
{
    return SSXApp->Game->WorldLightMan->getRealTimeLights(instance, (instance->m_iFlags >> 12) & 1);
}

// ONLINE: 0xC with the PS2's pointers. Here pOverlapNode before it is 4 bytes longer, and GCC copies an irradiance in a
// way that ends the program where it isn't aligned.
static const int kNewIrradiance = 8;
static_assert((offsetof(tLightCacheEntry, Unknown0C4) + kNewIrradiance) % alignof(cIrradiance) == 0);
static_assert(kNewIrradiance + sizeof(cIrradiance) <= sizeof(tLightCacheEntry::Unknown0C4));

cWorldLightMan::cWorldLightMan(cBXNash* nash)
{
    m_pNash = nash;
    initLightCache();
    // The query class is cWorldPainterQuery, whose base is the tWorldPainterQuery seen here.
    m_pWPQuery = reinterpret_cast<tWorldPainterQuery*>(
        SSXApp->getGame()->getWorld()->m_pWorldPainterMan->getQuery(kWPR_Lighting));
}

cWorldLightMan::~cWorldLightMan()
{
    delete m_pWPQuery;
    purgeLightCache();
}

void cWorldLightMan::initLightCache()
{
    unsigned int i;
    for (i = 0; i < 8; i++)
    {
        OverlapNodeList[i].RID.m_ID = 0xFFFFFFFF;
        OverlapNodeList[i].iTick = 0;
        OverlapNodeList[i].pOverlapList = new cOverlapList(m_pNash);
    }
    for (i = 0; i < 32; i++)
    {
        LightCacheArray[i].iTick = 0;
        LightCacheArray[i].RID.m_ID = 0xFFFFFFFF;
        LightCacheArray[i].pos = t4Vector::Zero;
        LightCacheArray[i].pOverlapNode = 0;
        LightCacheArray[i].pNext = 0;
        LightCacheArray[i].pPrev = 0;
    }
    m_uiNumLightCacheEntry = 0;
    for (i = 0; i < 32; i++)
    {
        LightCacheHashTable[i] = 0;
    }
}

void cWorldLightMan::purgeLightCache()
{
    for (unsigned int i = 0; i < 8; i++)
    {
        delete OverlapNodeList[i].pOverlapList;
    }
}

// Finds or makes the instance's light cache entry; when it is new or has moved, refreshes its overlap node (a
// 1000-unit box around it) and its irradiance (the custom one, or the world painter's object or light irradiance at
// its position, resolving each name to an ID once), then adds the nearby lights. The name resolution is
// cRenderStateMan::resolveIrradianceName, inlined.
cIrradiance* cWorldLightMan::getRealTimeLights(tInstanceRecord* instance, bool refresh)
{
    bool found = false;
    int hash = (instance->m_RID.m_ID >> 8) & 0x1F;
    tLightCacheEntry* entry;
    for (entry = LightCacheHashTable[hash]; entry; entry = entry->pNext) {
        if (entry->RID.m_ID == instance->m_RID.m_ID) {
            found = true;
            break;
        }
    }
    int tick = cAppMan::TheAppMan->TimerTick;
    if (!found) {
        if (m_uiNumLightCacheEntry < 32) {
            entry = &LightCacheArray[m_uiNumLightCacheEntry++];
        } else {
            entry = evictHashTableEntry(tick);
        }
        entry->RID.m_ID = instance->m_RID.m_ID;
        entry->pNext = LightCacheHashTable[hash];
        entry->pPrev = 0;
        if (entry->pNext) {
            entry->pNext->pPrev = entry;
        }
        LightCacheHashTable[hash] = entry;
    }
    entry->iTick = tick;

    bool moved = false;
    bool far = false;
    t4Vector pos;
    if (!found) {
        far = true;
        moved = true;
        if (instance->m_pActiveNode) {
            t4Matrix mat;
            cInstanceNode::buildMeshMat(instance, 0, mat);
            pos = mat.getOffset();
        } else {
            pos = instance->m_fmTransform.getOffset();
        }
    } else if (refresh) {
        if (instance->m_pActiveNode) {
            t4Matrix mat;
            cInstanceNode::buildMeshMat(instance, 0, mat);
            pos = mat.getOffset();
        } else {
            pos = instance->m_fmTransform.getOffset();
        }
        float dist = ~(pos - entry->pos);
        if (dist > 10.0f) {
            moved = true;
        }
        if (dist > 500.0f) {
            far = true;
        }
    }
    if (moved) {
        entry->pos = pos;
        bool rebuild = false;
        if (!entry->pOverlapNode || entry->pOverlapNode->RID != entry->RID) {
            entry->pOverlapNode = evictOverlapNode(entry->iTick);
            entry->pOverlapNode->RID = entry->RID;
            rebuild = true;
        }
        entry->pOverlapNode->iTick = entry->iTick;
        if (!rebuild) {
            const tBoundBox& box = entry->pOverlapNode->box;
            bool inside = box.MinPoint.x < entry->pos.x && entry->pos.x < box.MaxPoint.x
                          && box.MinPoint.y < entry->pos.y && entry->pos.y < box.MaxPoint.y
                          && box.MinPoint.z < entry->pos.z && entry->pos.z < box.MaxPoint.z;
            if (!inside) {
                rebuild = true;
            }
        }
        if (rebuild) {
            entry->pOverlapNode->box = tBoundBox(entry->pos - t4Vector(1000.0f, 1000.0f, 1000.0f, 0.0f),
                                                 entry->pos + t4Vector(1000.0f, 1000.0f, 1000.0f, 0.0f));
            entry->pOverlapNode->pOverlapList->gettyped(entry->pOverlapNode->box);
        }
        cIrradiance* irradiance = reinterpret_cast<cIrradiance*>(&entry->Unknown0C4[kNewIrradiance]);
        if (far) {
            if (cRenderStateMan::m_hasCustomIrradiance) {
                *irradiance = cRenderStateMan::getCustomIrradiance();
            } else {
                static_cast<cWorldPainterQuery*>(m_pWPQuery)->queryPosition(entry->pos.x, entry->pos.y, -99999.0f);
                tWPNameField& object = const_cast<tWPNameField&>(m_pWPQuery->m_data->ObjectIrradianceName());
                if (object.m_name[0]) {
                    if (object.m_resolved.m_resolvedTag != tWPNameField::kResolved) {
                        object.m_resolved.m_nameId = cIrradianceDataBase::TheDataBase.GetIDByName(object.m_name);
                        object.m_resolved.m_resolvedTag = tWPNameField::kResolved;
                    }
                    *irradiance = cIrradianceDataBase::TheDataBase.Get(object.m_resolved.m_nameId);
                } else {
                    tWPNameField& light = const_cast<tWPNameField&>(m_pWPQuery->m_data->LightIrradianceName());
                    if (light.m_name[0]) {
                        if (light.m_resolved.m_resolvedTag != tWPNameField::kResolved) {
                            light.m_resolved.m_nameId = cIrradianceDataBase::TheDataBase.GetIDByName(light.m_name);
                            light.m_resolved.m_resolvedTag = tWPNameField::kResolved;
                        }
                        *irradiance = cIrradianceDataBase::TheDataBase.Get(light.m_resolved.m_nameId);
                    } else {
                        *irradiance = cIrradianceDataBase::GetTheDataBase().Get();
                    }
                }
            }
        }
        // The new irradiance (at 0xD0) becomes the current one (at 0x10).
        cIrradiance* current = reinterpret_cast<cIrradiance*>(&entry->Unknown008[8]);
        *current = reinterpret_cast<cIrradiance&>(entry->Unknown0C4[kNewIrradiance]);
        IntersectLights(entry->pos, entry->pOverlapNode->pOverlapList, current, 4);
    }
    return reinterpret_cast<cIrradiance*>(&entry->Unknown008[8]);
}

void cWorldLightMan::flushOverlapCache()
{
    for (unsigned int i = 0; i < 8; i++)
    {
        OverlapNodeList[i].RID.m_ID = 0xFFFFFFFF;
    }
}

tLightCacheEntry* cWorldLightMan::evictHashTableEntry(int tick)
{
    tLightCacheEntry* oldest = 0;
    int oldestTick = tick + 1;
    for (unsigned int i = 0; i < 32; i++) {
        if (LightCacheArray[i].iTick < oldestTick) {
            oldestTick = LightCacheArray[i].iTick;
            oldest = &LightCacheArray[i];
        }
    }
    int hash = oldest->RID.m_Index & 0x1F;
    if (oldest->pPrev == 0) {
        LightCacheHashTable[hash] = oldest->pNext;
        if (oldest->pNext) {
            oldest->pNext->pPrev = 0;
        }
    } else if (oldest->pNext == 0) {
        oldest->pPrev->pNext = 0;
    } else {
        oldest->pPrev->pNext = oldest->pNext;
        oldest->pNext->pPrev = oldest->pPrev;
    }
    return oldest;
}

// A free node, else the one last used before tick.
tOverlapListNode* cWorldLightMan::evictOverlapNode(int tick)
{
    tOverlapListNode* result = 0;
    int oldestTick = tick + 1;
    for (unsigned int i = 0; i < 8; i++) {
        if (OverlapNodeList[i].RID == tResourceID::Invalid()) {
            result = &OverlapNodeList[i];
            break;
        }
        if (OverlapNodeList[i].iTick < oldestTick) {
            oldestTick = OverlapNodeList[i].iTick;
            result = &OverlapNodeList[i];
        }
    }
    return result;
}

// Adds the lights at position (at most maxLights) to irradiance.
void cWorldLightMan::IntersectLights(const t4Vector& position, cOverlapList* overlapList, cIrradiance* irradiance,
                                   int maxLights)
{
    tLightRecord* lights[32];
    IntersectLights(position, overlapList, lights, maxLights);
    for (int i = 0; i < maxLights; i++) {
        if (lights[i] != 0) {
            irradiance->AddLight(position, lights[i]);
        }
    }
}

void cWorldLightMan::IntersectLights(const t4Vector& position, cOverlapList* overlapList, tLightRecord** lights,
                                     int maxLights)
{
    float intensities[32];
    int numLights = 0;
    int i;

    for (i = 0; i < maxLights; i++) {
        lights[i] = 0;
        intensities[i] = 0.0f;
    }

    float minIntensity = 0.0f;
    unsigned int numTyped = overlapList->getNumTyped();
    for (unsigned int n = 0; n < numTyped; n++) {
        cTypedSpaceNode* node = overlapList->getTyped(n);
        if (node->type == kSNT_Light) { // a light
            tLightRecord* light = reinterpret_cast<tLightRecord*>(node);
            float intensity = GetIntensity(position, *light);
            if (intensity > minIntensity) {
                int slot = 0;
                while (slot < numLights && intensity < intensities[slot]) {
                    slot++;
                }
                if (slot < maxLights) {
                    if (numLights < maxLights) {
                        numLights++;
                    }
                    for (int k = numLights - 1; k > slot; k--) {
                        lights[k] = lights[k - 1];
                        intensities[k] = intensities[k - 1];
                    }
                    lights[slot] = light;
                    intensities[slot] = intensity;
                }
                minIntensity = intensities[maxLights - 1];
            }
        }
    }
}

float cWorldLightMan::GetIntensity(const t4Vector& position, const tLightRecord& light)
{
    float distance;
    float invDistance;
    float cosAngle;
    float distanceScale;
    float intensity;
    switch (light.m_eLightType) {
    case eNEWLight_Directional:
        return light.m_fRGBIntensity;
    case eNEWLight_Spot:
        if (CalcLightDist(&position, &light, &distance, &invDistance, &cosAngle)) {
            if (cosAngle >= light.Unknown60) {
                distanceScale = cGraphicsMan::adjustDistanceIntensity(light.m_fMaxDistance, distance);
                intensity = cGraphicsMan::getIntensityInv(invDistance, light.m_cDecayRate) * light.m_fIntensity *
                                  distanceScale;
                if (cosAngle >= light.Unknown5C) {
                    intensity *= cGraphicsMan::calcLightPowf(cosAngle, light.m_cDropOff);
                } else {
                    intensity *= cGraphicsMan::calcLightPowf(light.Unknown5C, light.m_cDropOff);
                    intensity *= (cosAngle - light.Unknown60) / (light.Unknown5C - light.Unknown60);
                }
                return light.m_fRGBIntensity * intensity;
            }
        }
        return 0.0f;
    case eNEWLight_Point:
        if (CalcLightDist(&position, &light, &distance, &invDistance, 0)) {
            distanceScale = cGraphicsMan::adjustDistanceIntensity(light.m_fMaxDistance, distance);
            intensity = cGraphicsMan::getIntensityInv(invDistance, light.m_cDecayRate) * light.m_fIntensity * distanceScale;
            return light.m_fRGBIntensity * intensity;
        }
        return 0.0f;
    case eNEWLight_Ambient:
        return 0.0f;
    }
    return 0.0f;
}

bool cWorldLightMan::CalcLightDist(const t4Vector* position, const tLightRecord* light, float* distance,
                                   float* invDistance, float* cosAngle)
{
    float x = light->m_fvWorldPos.x - position->x;
    float y = light->m_fvWorldPos.y - position->y;
    float z = light->m_fvWorldPos.z - position->z;
    float distanceSquared = x * x + y * y + z * z;
    if (distanceSquared > light->m_fMaxDistance * light->m_fMaxDistance) {
        return false;
    }
    float length;
    float invLength;
    if (distanceSquared != 0.0f) {
        length = EA::Math::fSqrt(distanceSquared);
        invLength = 1.0f / length;
    } else {
        length = 1.0f;
        invLength = 1.0f;
    }
    if (cosAngle != 0) {
        *cosAngle = -(x * light->m_fvDirection.x + y * light->m_fvDirection.y + z * light->m_fvDirection.z)
                    * invLength;
    }
    *distance = length;
    *invDistance = invLength;
    return true;
}

} // namespace ssx::online::ssx3::game
