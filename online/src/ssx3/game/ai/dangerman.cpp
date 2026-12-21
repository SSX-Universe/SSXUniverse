// Copied from SSX 3 (the decomp's src/ai/dangerman.cpp).
#include "common.h"
#include "ai/dangerman.h"
#include "object/instancenode.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "outside.h"
#include "ai/rider.h"

namespace ssx::online::ssx3::game {

cDangerMan::cDangerMan(cAI* ai)
{
    mpAI = ai;
    Reset();
}

// Checks one rider against the active danger zones, ages the riders' danger levels, then follows the
// tracked danger elements: a dying one counts down, a live one tracks its instance until that goes away.
void cDangerMan::Update()
{
    if (mpActiveList) {
        int riderIndex = mRiderIndexDangerZoneCheck;
        if (riderIndex >= mpAI->NumberOfRidersAllocated) {
            riderIndex = 0;
        }
        int level = 0;
        cRider* rider = mpAI->Riders[riderIndex];
        tRiderDangerTrack& track = mRiderDangerTrack[riderIndex];
        for (tDangerZoneTrack* zone = mpActiveList; zone; zone = zone->pNext) {
            if (rider->isIntersecting(cWorld::getTheWorld()->getInstanceResource(zone->rID))) {
                if (level < zone->level) {
                    level = zone->level;
                }
            }
        }
        if (level) {
            track.baseLevel = level;
            track.expiryTicksLeft = 60;
        }
        track.appliedLevel = CalcAppliedDangerLevel(riderIndex);
    }

    for (int i = 0; i < PORT_MAX_RIDERS; i++) {
        tRiderDangerTrack& track = mRiderDangerTrack[i];
        if (track.baseLevel) {
            if (tickFrame60() && --track.expiryTicksLeft == 0) {
                track.baseLevel = 0;
                track.appliedLevel = 0;
            }
        }
    }

    if (mTrackedDangerElemNum) {
        int remaining = mTrackedDangerElemNum;
        for (int i = 0; i < 64 && remaining; i++) {
            tDangerElemInfo* elem = &mTrackedDangerElems[i];
            if (elem->state == keDangerElemState_Dead) {
                continue;
            }
            remaining--;
            if (elem->state == keDangerElemState_Dying) {
                elem->endDelaySecsLeft -= TICK_DT;
                if (elem->endDelaySecsLeft <= 0.0f) {
                    DeleteTrackedDangerElemRecord(elem);
                    continue;
                }
            }
            cInstanceNode* node = cWorld::getTheWorld()->getInstanceResource(elem->rID)->m_pActiveNode;
            if (node == 0 || node->isComplete()) {
                elem->state = keDangerElemState_Dying;
            } else {
                t4Vector offset = node->getRootTransform()->getOffset();
                elem->pos.x = offset.x;
                elem->pos.y = offset.y;
                elem->pos.z = offset.z;
            }
        }
    }

    // Empty in both builds (the PSP calls cAI::getNumRiders each pass).
    for (int i = 0; i < mpAI->NumberOfRidersAllocated; i++) {
    }
}

void cDangerMan::Reset()
{
    mTrackedDangerElemNum = 0;
    for (int i = 0; i < 64; i++) {
        mTrackedDangerElems[i].state = keDangerElemState_Dead;
    }
    for (int j = 0; j < PORT_MAX_RIDERS; j++) {
        mRiderDangerTrack[j].baseLevel = 0;
        mRiderDangerTrack[j].appliedLevel = 0;
    }
    for (int k = 0; k < 63; k++) {
        mDangerZoneTrackHeap[k].pNext = &mDangerZoneTrackHeap[k + 1];
    }
    mDangerZoneTrackHeap[63].pNext = 0;
    mpActiveList = 0;
    mpInactiveList = mDangerZoneTrackHeap;
    mRiderIndexDangerZoneCheck = 0;
    mNumActiveAvalanche = 0;
}

// Tracks an instance as a danger, in the first free element, at the instance's current position.
void cDangerMan::AddDangerElem(const tResourceID& rID, float radius, float endDelaySecs)
{
    cInstanceNode* node = cWorld::getTheWorld()->getInstanceResource(rID)->m_pActiveNode;
    if (node != 0 && !node->isComplete()) {
        RemoveDangerElem(rID);
        for (int i = 0; i < 64; i++) {
            tDangerElemInfo& elem = mTrackedDangerElems[i];
            if (elem.state == keDangerElemState_Dead) {
                elem.state = keDangerElemState_Active;
                elem.rID = rID;
                elem.radius = radius;
                elem.endDelaySecsLeft = endDelaySecs;
                t4Vector offset = node->getRootTransform()->getOffset();
                elem.pos.x = offset.x;
                elem.pos.y = offset.y;
                elem.pos.z = offset.z;
                mTrackedDangerElemNum++;
                break;
            }
        }
    }
}

// Stops once every tracked element has been looked at.
void cDangerMan::RemoveDangerElem(const tResourceID& rID)
{
    if (mTrackedDangerElemNum == 0) {
        return;
    }
    int remaining = mTrackedDangerElemNum;
    for (int i = 0; i < 64 && remaining; i++) {
        tDangerElemInfo* elem = &mTrackedDangerElems[i];
        if (elem->state != keDangerElemState_Dead) {
            remaining--;
            if (elem->rID == rID) {
                DeleteTrackedDangerElemRecord(elem);
                return;
            }
        }
    }
}

// Counts another use of the zone, taking a free track for a new one.
void cDangerMan::AddDangerVolume(tResourceID& rID, int level)
{
    for (tDangerZoneTrack* track = mpActiveList; track; track = track->pNext) {
        if (track->rID.m_ID == rID.m_ID) {
            track->refCount++;
            return;
        }
    }
    tDangerZoneTrack* track = mpInactiveList;
    mpInactiveList = track->pNext;
    track->rID = rID;
    track->level = level;
    track->refCount = 1;
    track->pNext = mpActiveList;
    mpActiveList = track;
}

// Drops one use of the zone; the last one returns its track. With no zones left, the riders' levels are cleared.
void cDangerMan::RemoveDangerVolume(tResourceID& rID)
{
    tDangerZoneTrack* prev = 0;
    for (tDangerZoneTrack* track = mpActiveList; track; prev = track, track = track->pNext) {
        if (track->rID.m_ID == rID.m_ID) {
            if (--track->refCount == 0) {
                if (prev) {
                    prev->pNext = track->pNext;
                } else {
                    mpActiveList = track->pNext;
                }
                track->pNext = mpInactiveList;
                mpInactiveList = track;
                if (mpActiveList == 0) {
                    for (int i = 0; i < PORT_MAX_RIDERS; i++) {
                        mRiderDangerTrack[i].baseLevel = 0;
                        mRiderDangerTrack[i].appliedLevel = 0;
                    }
                }
            }
            return;
        }
    }
}

int cDangerMan::GetRiderDangerLevel(int riderIndex) const
{
    return mRiderDangerTrack[riderIndex].appliedLevel;
}

} // namespace ssx::online::ssx3::game
