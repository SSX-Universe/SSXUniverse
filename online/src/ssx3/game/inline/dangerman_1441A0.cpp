// Copied from SSX 3 (the decomp's src/inline/dangerman_1441A0.cpp).
// Out-of-line copies of cDangerMan functions in the ai unity unit's inline run (after inline/ai_144068): retail
// emits them among the deferred inline copies, so they were inline there. The bodies stay in this unit because
// ai/dangerman's callers only match while they can't be seen (see src/inline/README.md).
#include "common.h"
#include "ai/dangerman.h"
#include "outside.h"
#include "ai/rider.h"
#include "visualfx/avalanche.h"

namespace ssx::online::ssx3::game {

void cDangerMan::DeleteTrackedDangerElemRecord(tDangerElemInfo* elem)
{
    elem->state = keDangerElemState_Dead;
    mTrackedDangerElemNum--;
}

// cDangerMan::CalcAppliedDangerLevel (PSP name; cDangerMan::Update calls it in both builds).
// The rider's danger level after its surroundings: an active avalanche nearby can raise it (3 within 1200,
// 2 within 3000, else 1); a level of 2 or more stands only while the rider is inside a live tracked danger
// element, and drops to 1 otherwise.
int cDangerMan::CalcAppliedDangerLevel(int riderIndex)
{
    cRider* rider = mpAI->Riders[riderIndex];
    int baseLevel = mRiderDangerTrack[riderIndex].baseLevel;
    if (baseLevel == 0) {
        return 0;
    }
    const t4Vector& pos = rider->getPosition();
    if (mNumActiveAvalanche) {
        tAvalanchePositionalData data = cAvalanche::getAvalancheDataByPosition(t3Vector(pos));
        int level = 1;
        if (data.m_distance < 1200.446f) {
            level = 3;
        } else if (data.m_distance < 2999.697f) {
            level = 2;
        }
        if (baseLevel < level) {
            return level;
        }
    }
    if (baseLevel < 2) {
        return 1;
    }
    if (mTrackedDangerElemNum == 0) {
        return 1;
    }
    int numLeft = mTrackedDangerElemNum;
    for (int i = 0; i < 64 && numLeft != 0; i++) {
        tDangerElemInfo& elem = mTrackedDangerElems[i];
        if (elem.state == keDangerElemState_Dead) {
            continue;
        }
        numLeft--;
        float radiusSq = elem.radius * elem.radius;
        float dx = elem.pos.x - pos.x;
        dx *= dx;
        if (dx > radiusSq) {
            continue;
        }
        float dy = elem.pos.y - pos.y;
        dy *= dy;
        if (dy > radiusSq) {
            continue;
        }
        float dz = elem.pos.z - pos.z;
        dz *= dz;
        if (!(dx + dy + dz > radiusSq)) {
            return baseLevel;
        }
    }
    return 1;
}

} // namespace ssx::online::ssx3::game
