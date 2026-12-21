// Copied from SSX 3 (the decomp's src/ai/dangerman.h).
#ifndef AI_DANGERMAN_H
#define AI_DANGERMAN_H

#include "common.h"
#include "vector.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

class cAI;

// Tracks the dangers (avalanches and danger zones) around the riders. Names from the PSP build; the PS2 has
// 6 rider tracks.
class cDangerMan {
public:
    enum eDangerElemState {
        keDangerElemState_Active = 0,
        keDangerElemState_Dying = 1,
        keDangerElemState_Dead = 2,
    };

    struct tDangerElemInfo { // size 0x1C
        tDangerElemInfo() { rID.m_ID = 0xFFFFFFFF; }

        /* 0x00 */ float radius;
        /* 0x04 */ float endDelaySecsLeft;
        /* 0x08 */ eDangerElemState state;
        /* 0x0C */ t3Vector pos;
        /* 0x18 */ tResourceID rID;
    };

    struct tRiderDangerTrack { // size 0xC
        /* 0x0 */ int baseLevel;
        /* 0x4 */ int appliedLevel;
        /* 0x8 */ int expiryTicksLeft;
    };

    struct tDangerZoneTrack { // size 0x10
        tDangerZoneTrack() { rID.m_ID = 0xFFFFFFFF; }

        /* 0x0 */ tResourceID rID;
        /* 0x4 */ int level;
        /* 0x8 */ int refCount;
        /* 0xC */ tDangerZoneTrack* pNext;
    };

    cDangerMan(cAI* ai);
    void Reset();
    int GetRiderDangerLevel(int riderIndex) const;
    void AddDangerVolume(tResourceID& rID, int level);
    void RemoveDangerElem(const tResourceID& rID);
    void DeleteTrackedDangerElemRecord(tDangerElemInfo* elem);
    void RemoveDangerVolume(tResourceID& rID);
    void AddDangerElem(const tResourceID& rID, float radius, float endDelaySecs);
    void Update();
    int CalcAppliedDangerLevel(int riderIndex); // retail 0x1441B8, outside ai/dangerman
    void AddAvalancheElem() { mNumActiveAvalanche++; }
    void RemoveAvalancheElem()
    {
        if (mNumActiveAvalanche) {
            mNumActiveAvalanche--;
        }
    }

    /* 0x000 */ cAI* mpAI;
    /* 0x004 */ tDangerElemInfo mTrackedDangerElems[64];
    /* 0x704 */ int mTrackedDangerElemNum;
    /* 0x708 */ int mNumActiveAvalanche;
    /* 0x70C */ tRiderDangerTrack mRiderDangerTrack[PORT_MAX_RIDERS];
    /* 0x754 */ tDangerZoneTrack mDangerZoneTrackHeap[64];
    /* 0xB54 */ tDangerZoneTrack* mpInactiveList;
    /* 0xB58 */ tDangerZoneTrack* mpActiveList;
    /* 0xB5C */ int mRiderIndexDangerZoneCheck;
};

} // namespace ssx::online::ssx3::game

#endif /* AI_DANGERMAN_H */
