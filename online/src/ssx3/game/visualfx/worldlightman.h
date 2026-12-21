// Copied from SSX 3 (the decomp's src/visualfx/worldlightman.h).
#ifndef VISUALFX_WORLDLIGHTMAN_H
#define VISUALFX_WORLDLIGHTMAN_H

#include "common.h"
#include "vector.h"
#include "intersect/overlaplist.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

struct tLightRecord;
class cIrradiance;
class cBXNash;
struct tInstanceRecord;
struct tWorldPainterQuery;

// Size 0x40.
struct tOverlapListNode {
    tOverlapListNode() { RID.m_ID = 0xFFFFFFFF; }

    /* 0x00 */ tResourceID RID;
    /* 0x04 */ int iTick;
    /* 0x10 */ tBoundBox box;
    /* 0x30 */ cOverlapList* pOverlapList;
};

// A cached light result. Size 0x180 on the PS2 (0x90 in the PSP build, whose member names these are).
struct tLightCacheEntry {
    tLightCacheEntry() { RID.m_ID = 0xFFFFFFFF; }

    /* 0x000 */ tResourceID RID;
    /* 0x004 */ int iTick;
    /* 0x008 */ char Unknown008[0xA8]; // includes RTlightInfo (PSP)
    /* 0x0B0 */ t4Vector pos;
    /* 0x0C0 */ tOverlapListNode* pOverlapNode;
    /* 0x0C4 */ char Unknown0C4[0xAC]; // includes ObjIrradiance (PSP)
    /* 0x170 */ tLightCacheEntry* pNext;
    /* 0x174 */ tLightCacheEntry* pPrev;
};

// Lights the world's instances. Same offsets as the PSP build so far. Only the members used by decompiled code
// are declared.
class cWorldLightMan {
public:
    cWorldLightMan(cBXNash* nash);
    ~cWorldLightMan();
    void initLightCache();
    void purgeLightCache();
    void flushOverlapCache();
    // The entry last used before tick, taken out of the hash table to be reused.
    tLightCacheEntry* evictHashTableEntry(int tick);
    // False when position is out of the light's range. cosAngle, if wanted, is the cosine between the
    // light's direction and the direction from the light to position.
    bool CalcLightDist(const t4Vector* position, const tLightRecord* light, float* distance,
                       float* invDistance, float* cosAngle);
    // A free overlap node, else the one last used before tick (PSP name; inlined there, so not in its map).
    tOverlapListNode* evictOverlapNode(int tick);
    void IntersectLights(const t4Vector& position, cOverlapList* overlapList, cIrradiance* irradiance, int maxLights);
    // The lighting of an instance, cached by its resource ID: the entry is made or refreshed when the instance has
    // moved (refresh), then the lights near it are added to its irradiance. Unnamed on the PSP.
    cIrradiance* getRealTimeLights(tInstanceRecord* instance, bool refresh);
    float GetIntensity(const t4Vector& position, const tLightRecord& light);
    // Fills lights with the maxLights (at most 32) strongest lights at position, strongest first.
    void IntersectLights(const t4Vector& position, cOverlapList* overlapList, tLightRecord** lights, int maxLights);

    /* 0x00 */ cBXNash* m_pNash;
    /* 0x04 */ tWorldPainterQuery* m_pWPQuery;
    /* 0x08 */ char Unknown08[0x8];
    /* 0x10 */ tOverlapListNode OverlapNodeList[8];
    /* 0x210 */ tLightCacheEntry LightCacheArray[32];
    /* 0x3210 */ tLightCacheEntry* LightCacheHashTable[32];
    /* 0x3290 */ unsigned int m_uiNumLightCacheEntry;
};

} // namespace ssx::online::ssx3::game

#endif /* VISUALFX_WORLDLIGHTMAN_H */
