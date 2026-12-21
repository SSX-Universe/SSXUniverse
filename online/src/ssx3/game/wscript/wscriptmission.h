// Copied from SSX 3 (the decomp's src/wscript/wscriptmission.h).
#ifndef WSCRIPT_WSCRIPTMISSION_H
#define WSCRIPT_WSCRIPTMISSION_H

// Keeps cWScriptMission's vtable out of the objects that include this header: retail's copy is the
// INCLUDE_RODATA in wscript/wscriptmission, and a compiled one would not diff clean against it.

#include "common.h"
#include "outside.h"
#include "wscript/wscriptprocess.h"

namespace ssx::online::ssx3::game {

// A mission entry in the world data (PSP layout). Size 0x54.
struct tWScriptMissionData : public tWScriptProcessData {
    /* 0x40 */ tResourceID MissionScriptId[4];
    /* 0x50 */ int MissionScope;
};

// A script process that is a mission: it can be passed or failed and awards a medal. Size 0x78 (the PS2
// allocates that much, so the PSP build's MedalLevel at 0x78 isn't here).
class cWScriptMission : public cWScriptProcess {
public:
    cWScriptMission(cWScriptMan* manager, unsigned int processId, const tWScriptMissionData* data, int sortKey);
    ~cWScriptMission();
    void processStart();
    void processComplete();
    bool isMission() const { return true; }
    bool isScopeLocal() const { return Scope == 2; }

    void processComplete(eBEMedalID medal);
    // Virtual order from the PS2 vtable (0x00489A30), with the PSP map's order for the names.
    virtual void missionRestart();
    virtual void missionPass();
    virtual void missionFail();
    virtual void missionUpdateWorld();
    void addLeaderBoardPoints(eBEMedalID medal);

    /* 0x60 */ int Scope;
    /* 0x64 */ int SortKey;
    /* 0x68 */ const char* MissionScriptCode[4];
};

} // namespace ssx::online::ssx3::game

#endif /* WSCRIPT_WSCRIPTMISSION_H */
