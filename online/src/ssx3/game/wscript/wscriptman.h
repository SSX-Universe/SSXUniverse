// Copied from SSX 3 (the decomp's src/wscript/wscriptman.h).
#ifndef WSCRIPT_WSCRIPTMAN_H
#define WSCRIPT_WSCRIPTMAN_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "ai/trickname.h"
#include <set>
#include <utility>
#include <vector>

namespace ssx::online::ssx3::game {

class cWScriptProcess;
class cWScriptTask;
class cBeing;
struct tCollideInfo;
struct tIntersectInfo;

// An instance reference: section in the low byte, index above it; -1 when invalid. The plain base (PSP name)
// has no constructors, so it can sit in unions.
// A pool of collectibles (instance IDs). Size 0x10C.
class cReplayFramePtr;

class cCollectPool {
public:
    cCollectPool() { init(); }
    ~cCollectPool() {} // empty: retail keeps the array destructor loop
    void init();
    int collectCount();
    void collectInst(tResourceID* instIds, int count);
    void collect(tResourceID instId);

    /* 0x000 */ unsigned int PoolId;
    /* 0x004 */ int Size;
    /* 0x008 */ int NumInstIds;
    // ONLINE: as many as the loaded sections have; retail's 64 are too few with several views (cSectionMan::KeepsAll).
    std::vector<tResourceID> InstIds;
};
class cWScriptMission;
struct tWScriptMissionData;
struct tTrickNameDef;

// Singly linked list of script processes, chained through cWScriptProcess::Next. Size 0x4.
class cProcessList {
public:
    cProcessList();
    ~cProcessList();

    void deleteAll();
    void unloadSection(unsigned int sectionId);
    void addProcess(cWScriptProcess* process);
    void appendProcess(cWScriptProcess* process);
    void addProcess(cWScriptMission* mission);
    bool removeProcess(cWScriptProcess* process);
    cWScriptProcess* removeHead();
    int getCount() const;
    cWScriptProcess* findProcess(unsigned int processId) const;
    cWScriptProcess* findProcess(const char* name) const;
    cWScriptMission* findMission(unsigned int processId) const;
    cWScriptMission* findMission(const char* name) const;
    bool findProcess(cWScriptProcess* process) const;

    cWScriptProcess* getHead() const { return List; }

    /* 0x0 */ cWScriptProcess* List;
};

struct tMissionMenuQueueEntry {
    /* 0x0 */ unsigned int MissionId;
    /* 0x4 */ int Cmd;
    /* 0x8 */ int Being;
};

// Mission commands from the front end, waiting to be run. Size 0xC8.
struct tMissionMenuQueue {
    tMissionMenuQueue();
    void init();
    void empty();
    void addEntry(unsigned int missionId, int cmd, int being);
    // The entry at Current, or 0 when the queue is empty (PSP name; its cWScriptMan::getMenuQueueEntry calls it).
    tMissionMenuQueueEntry* getEntry();
    // Takes the entry at Current off the queue and returns it, or 0 (PSP name; popMenuQueueEntry calls it).
    tMissionMenuQueueEntry* getNextEntry();

    /* 0x00 */ int Current;
    /* 0x04 */ int Next;
    /* 0x08 */ tMissionMenuQueueEntry Queue[16];
};

class cWorld;
struct tWScriptProcessData;
namespace luno {
class cLunoTable;
}

// An event for the world scripts. Size 0xC on the PS2 (0x10 in the PSP build).
struct tWScriptEvent {
    /* 0x0 */ int EventId; // tWScriptEventBase
    union {
        _tResourceID InstId;
        int Data[2];
        tTrickNameDef Trick;
    };
};

// The events waiting for the scripts. Size 0x184 on the PS2.
struct tWScriptEventList {
    void add(tWScriptEvent event) // ONLINE: never past the list
    {
        if (NumEvents < 32) {
            Events[NumEvents++] = event;
        }
    }

    /* 0x0 */ int NumEvents;
    /* 0x4 */ tWScriptEvent Events[32];
};

// The world-script manager's mission state (PSP name and members). Size 0x28C on the PS2, 0x84 bytes smaller
// than the PSP build's.
class cWScriptManState {
public:
    /* 0x000 */ int Being;
    /* 0x004 */ bool MissionPointsEnable;
    /* 0x008 */ int MissionPoints;
    /* 0x00C */ int MissionPointsGoal;
    /* 0x010 */ bool MissionCountEnable;
    /* 0x014 */ int MissionCount;
    /* 0x018 */ int MissionCountMax;
    /* 0x01C */ bool MissionTicksEnable;
    /* 0x020 */ int MissionTicks;
    /* 0x024 */ int MissionTicksDir;
    /* 0x028 */ bool MissionHeightEnable;
    /* 0x02C */ tInvalidResourceID MissionHeightInstId; // -1 from the constructor
    /* 0x030 */ int MissionHeightBeing;
    /* 0x034 */ bool MissionTrickEnable;
    /* 0x038 */ tTrickNameDef MissionTrick;
    /* 0x040 */ tWScriptEventList Events;
    /* 0x1C4 */ tMissionMenuQueue MissionMenuQueue;
};

// The world-script manager. The PS2 has no LastMedalWon (PSP 0x328), so there is one word less between World
// and IdleList. Only the members used by decompiled code are declared.
struct tInstanceRecord;

class cWScriptMan : public cWScriptManState {
public:
    cWScriptMan();
    virtual ~cWScriptMan();
    void eventTrick(const tTrickNameDef* trick);
    void render(); // PSP name (empty; cGame::render calls it)
    void eventCollide(tResourceID instId);
    void eventJump();
    void doOnCollideScript(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being);

    // ONLINE: what comes of a rider touching an instance, where each has their own things to take. kTaken_Whole: as the game has it.
    enum tTaken { kTaken_Whole, kTaken_Nothing, kTaken_OnlyGives };
    tTaken howTaken(const tInstanceRecord* instance, cBeing* being) const;
    std::set<std::pair<unsigned int, int>> Taken; // instances, and the riders who had theirs while they stay for others

    static cWScriptMan* TheWScriptMan;

    bool hasOnFocusScript(tInstanceRecord* instance) const;
    void upFocusScript(tInstanceRecord* instance);
    void downFocusScript(tInstanceRecord* instance);
    bool isFocusInstance(tInstanceRecord* instance) const;
    void init();
    void initMissions();
    void runGlobalScripts();
    void setupMissions();
    void doOnFocusScript(tInstanceRecord* instance);
    void eventLand();
    void eventWipeout();
    void eventReset();
    bool hasOnLoseFocusScript(tInstanceRecord* instance) const;
    void doOnLoseFocusScript(tInstanceRecord* instance);
    void doOnFrameUpdateScript(tInstanceRecord* instance);
    void runScript(const tResourceID& scriptId);
    void loadSection(unsigned int sectionId);
    void allocateGlobalTable(unsigned int sectionId);
    bool isProcessActive(cWScriptProcess* process) const;
    int collectCount(unsigned int poolId);
    void collectInst(unsigned int poolId, tResourceID* instIds, int count);
    void collectPool(unsigned int poolId, int size);
    void collect(int riderIndex, unsigned int poolId, tResourceID instId);
    void processStart(cWScriptProcess* process);
    void processEnd(cWScriptProcess* process);
    void updateWorld();
    void processPass(cWScriptProcess* process);
    void startProcess(cWScriptProcess* process);
    void stopProcess(cWScriptProcess* process);
    void doProcessCmd(unsigned int processId, int cmd);
    int doMissionCmd(unsigned int missionId, int cmd, int being);
    void gotoTask(unsigned int taskId);
    void advanceToTask(unsigned int taskId);
    cWScriptMission* getCurrentMission();
    bool isLocalMissionActive() const;
    void startLocalMission();
    void restartLocalMission();
    void cancelLocalMission();
    void setLocalMissionId(unsigned int id) { LocalMissionId = id; }
    // Inlines named from the PS2 demo's linkonce sections.
    void setTrickDef(const tTrickNameDef* trickDef) { TrickDef = trickDef; }
    // July 17 names, except getNumPointsGoal and getClockDir (descriptive: fields July 17 doesn't have).
    bool isPointsEnabled() { return MissionPointsEnable; }
    int getNumPointsCurr() { return MissionPoints; }
    int getNumPointsGoal() { return MissionPointsGoal; }
    bool isCountEnabled() { return MissionCountEnable; }
    int getCountCurr() { return MissionCount; }
    int getCountMax() { return MissionCountMax; }
    bool isClockEnabled() { return MissionTicksEnable; }
    int getClockTicksCurr() { return MissionTicks; }
    int getClockDir() { return MissionTicksDir; }
    bool isHeightEnabled() { return MissionHeightEnable; }
    bool isTrickEnabled() { return MissionTrickEnable; }
    tTrickNameDef* getTrickCurr() { return &MissionTrick; }
    unsigned int getLocalMissionId() const { return LocalMissionId; }
    static cWScriptMan* getTheWScriptMan() { return TheWScriptMan; }
    tInstanceRecord* getInst() { return Inst; }
    int getBeing() { return Being; }
    const tCollideInfo* getCollideInfo() { return CollideInfo; }
    const tIntersectInfo* getIntersectInfo() { return IntersectInfo; }
    void setInst(tInstanceRecord* inst) { Inst = inst; }
    luno::cLunoTable* getGlobalTable(int index) { return GlobalTables[index]; }
    cWScriptTask* getCurrentTask() { return CurrentTask; }
    void setCurrentTask(cWScriptTask* task) { CurrentTask = task; }
    cWScriptProcess* getCurrentProcess() { return CurrentProcess; }
    bool isMenuQueueReady() { return MissionMenuQueue.Current != MissionMenuQueue.Next; }
    tMissionMenuQueueEntry* popMenuQueueEntry() { return MissionMenuQueue.getNextEntry(); }
    tMissionMenuQueueEntry* getMenuQueueEntry() { return MissionMenuQueue.getEntry(); }
    void setBeing(int being) { Being = being; }
    void quitLocalMission();
    void failActiveLocalMission();
    bool hasOnExpireScript(tInstanceRecord* instance) const;
    void doOnExpireScript(tInstanceRecord* instance);
    void remProcess(unsigned int processId); // descriptive name; deletes the process
    void removeProcess(cWScriptProcess* process); // unlinks the process
    void doOnInitScript(tInstanceRecord* instance);
    bool hasOnFrameUpdateScript(tInstanceRecord* instance);
    cWScriptMission* findMission(unsigned int processId);
    bool previewLocalMission();
    void cancelPreviewLocalMission();
    void runScriptAs(const tResourceID& scriptId, tInstanceRecord* instance);
    void processLocalMissionCmd();
    void update();
    int checkGate(tResourceID from, tResourceID gate, tResourceID to);
    void updateMissionPoints(int points, int goal);
    bool isFunc(unsigned int sectionId, unsigned int funcId) const;
    void runFunc(unsigned int sectionId, unsigned int funcId);
    void purgeGlobalTables();
    void rebuildGlobalTables();
    void unloadSection(unsigned int sectionId);
    void activeSection(unsigned int sectionId);
    void purgeMissions();
    void runScriptCode(cWScriptProcess* process, const char* code);
    void runScriptCode(cWScriptTask* task, const char* code);
    int getCurrentTrick(int, int field) const;
    void updateMissionCount(int count, int max);
    void updateMissionTicks(int ticks, int direction);
    void updateMissionHeight(int height, tInstanceRecord* instance);
    void updateMissionTrick(const tTrickNameDef& trick);
    // How far the mission's rider is above the mission instance, or 0.
    float getHeightCurr();
    cWScriptProcess* addProcess(unsigned int sectionId, const tWScriptProcessData* data, bool start);
    cWScriptMission* addProcess(unsigned int sectionId, const tWScriptMissionData* data, int sortKey, bool start);
    const char* getScriptCode(tResourceID scriptId) const;
    void purgeSection(unsigned int sectionId);

    /* 0x28C */ cWorld* World;
    /* 0x290 */ tInstanceRecord* Inst;
    /* 0x294 */ const tCollideInfo* CollideInfo;
    /* 0x298 */ const tIntersectInfo* IntersectInfo;
    /* 0x29C */ const tTrickNameDef* TrickDef;
    /* 0x2A0 */ unsigned int LocalMissionId;
    /* 0x2A4 */ cWScriptProcess* CurrentProcess;
    /* 0x2A8 */ cWScriptTask* CurrentTask;
    /* 0x2AC */ int LocalMissionCmd;
    /* 0x2B0 */ unsigned int LocalMissionCmdId;
    /* 0x2B4 */ cProcessList IdleList;
    /* 0x2B8 */ cProcessList ActiveList;
    /* 0x2BC */ cProcessList AddList;
    /* 0x2C0 */ cCollectPool CollectPools[1];
    /* 0x3CC */ luno::cLunoTable* GlobalTables[50];
    // vtable pointer at 0x494
};

} // namespace ssx::online::ssx3::game

#endif /* WSCRIPT_WSCRIPTMAN_H */
