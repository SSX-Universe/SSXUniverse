// Copied from SSX 3 (the decomp's src/wscript/wscripttask.h).
#ifndef WSCRIPT_WSCRIPTTASK_H
#define WSCRIPT_WSCRIPTTASK_H

// Inline methods have out-of-line copies in src/inline units (#pragma implementation).

#include "common.h"
#include "wscript/wscriptprocess.h"

namespace ssx::online::ssx3::game {

class cWScriptProcess;
struct tWScriptTaskData;
struct tWScriptEvent;
class cReplayFramePtr;

// Names from the PSP build.
enum tTaskState {
    kTaskState_Init = 0,
    kTaskState_Start = 1,
    kTaskState_Update = 2,
    kTaskState_End = 3,
};

// The part of a task's state that is saved into replays. Size 0x4.
class cWScriptTaskState {
public:
    /* 0x0 */ int State; // tTaskState
};

// One task of a world-script process. Size 0x44 (PSP layout).
class cWScriptTask : public cWScriptTaskState {
public:
    cWScriptTask();
    void initTask(cWScriptProcess* process, tWScriptTaskData* data);
    // Virtual order is from the PS2 vtable (0x00489AE0).
    virtual ~cWScriptTask();
    virtual void update();
    virtual void dispatchTaskEvent(const tWScriptEvent& event);
    virtual void taskStart(); // slot 4, by the PSP call at the same offset in cWScriptProcess::gotoTask
    virtual void taskUpdate(); // slots 5 and 6 are in the PSP order
    virtual void taskEnd();
    // Slots 7-16 (PS2 vtable order).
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

    luno::cLunoTable* getLocalTable() { return Process->getLocalTable(); } // PSP name
    unsigned int getTaskId() const { return TaskId; }
    void abortTask() { State = kTaskState_End; }

    /* 0x04 */ unsigned int TaskId;
    /* 0x08 */ const char* TaskScriptCode[3];
    /* 0x14 */ const char* EventScriptCode[10];
    /* 0x3C */ cWScriptProcess* Process;
    /* 0x40 */ // vtable pointer
};

// Inline bodies; their out-of-line copies are in inline/wscripttask_30D420.cpp.

inline cWScriptTask::~cWScriptTask()
{
}

} // namespace ssx::online::ssx3::game

#endif /* WSCRIPT_WSCRIPTTASK_H */
