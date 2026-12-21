// Copied from SSX 3 (the decomp's src/wscript/wscriptprocess.h).
#ifndef WSCRIPT_WSCRIPTPROCESS_H
#define WSCRIPT_WSCRIPTPROCESS_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

class cWScriptMan;
class cWScriptTask;
namespace luno {
class cLunoTable;
}
class cReplayFramePtr;
// A task's entry in the world data (PSP layout). Size 0x38.
struct tWScriptTaskData {
    /* 0x00 */ unsigned int TaskId;
    /* 0x04 */ tResourceID TaskScriptId[3];
    /* 0x10 */ tResourceID EventScriptId[10];
};

// A process script's entry in the world data. Size 0x40.
struct tWScriptProcessData {
    /* 0x00 */ unsigned int ProcessId;
    /* 0x04 */ int NumTasks;
    /* 0x08 */ ps2::ptr32<tWScriptTaskData> Unknown08; // the NumTasks tasks (unnamed in the PSP DWARF); PORT: ptr32 (file record)
    /* 0x0C */ tResourceID ProcessScriptId[3];
    /* 0x18 */ tResourceID EventScriptId[10];
};
// PORT: read in place from the script file.
static_assert(sizeof(tWScriptProcessData) == 0x40, "a script file record");
struct tWScriptEvent;

// A global script's entry in the world data (PSP layout). Size 0x4.
struct tWScriptGlobalData {
    /* 0x0 */ tResourceID ScriptId;
};

// The part of a process's state that is saved into replays. Size 0x10.
class cWScriptProcessState {
public:
    /* 0x0 */ int State;
    /* 0x4 */ int NumTasks;
    /* 0x8 */ int RunningTask;
    /* 0xC */ unsigned int SectionId;
};

// A running world script: a list of tasks plus event handlers. Size 0x60.
// Processes are chained through Next in a cProcessList.
// Virtual order is from the PS2 vtable (0x00489B70).
class cWScriptProcess : public cWScriptProcessState {
public:
    cWScriptProcess(cWScriptMan* manager, unsigned int processId, const tWScriptProcessData* data);
    virtual ~cWScriptProcess();
    virtual void processComplete();
    virtual bool isMission() const { return false; }
    virtual void processStart();
    virtual void processUpdate();
    virtual void processEnd();
    virtual void eventOnCollide();
    virtual void eventOnJump();
    virtual void eventOnLand();
    virtual void eventOnTrick();
    virtual void eventOnWipeout();
    virtual void eventOnReset();
    virtual void eventOnCollect();
    virtual void eventOnEvent1();
    virtual void eventOnEvent2();
    virtual void eventOnEvent3();

    const char* getScriptCode(tResourceID scriptId) const;
    void update();
    void dispatchProcessEvent(const tWScriptEvent& event);
    void dispatchTaskEvent(const tWScriptEvent& event);
    void endTask();
    void end();
    unsigned int getRunningTaskId() const;
    void gotoTask(unsigned int taskId);
    void advanceToTask(unsigned int taskId);

    cWScriptProcess* getNext() const { return Next; }
    void setNext(cWScriptProcess* next) { Next = next; } // demo linkonce names
    unsigned int getSectionId() { return SectionId; }
    void setTrickDef(const tTrickNameDef* trickDef) { Manager->setTrickDef(trickDef); }
    bool isProcessEvent(int event) { return (unsigned int)event < 10; }
    void clearState() { State = 0; } // July 17 .gnu.linkonce.t name
    luno::cLunoTable* getLocalTable() const { return Local; }
    unsigned int getProcessId() const { return ProcessId; }
    // July 17 .gnu.linkonce.t names (the PSP build keeps only the task one).
    void runScriptCode(cWScriptProcess* process, const char* code) { Manager->runScriptCode(process, code); }
    void runScriptCode(cWScriptTask* task, const char* code) { Manager->runScriptCode(task, code); }

    /* 0x10 */ cWScriptMan* Manager;
    /* 0x14 */ cWScriptTask* Tasks;
    /* 0x18 */ cWScriptProcess* Next;
    /* 0x1C */ luno::cLunoTable* Local;
    /* 0x20 */ unsigned int ProcessId;
    /* 0x24 */ unsigned int SectionId;
    /* 0x28 */ const char* ProcessScriptCode[3];
    /* 0x34 */ const char* EventScriptCode[10];
    /* 0x5C */ // vtable pointer
};

} // namespace ssx::online::ssx3::game

#endif /* WSCRIPT_WSCRIPTPROCESS_H */
