// Copied from SSX 3 (the decomp's src/wscript/wscriptprocess.cpp).
#include "common.h"
#include "outside.h"
#include "wscript/wscriptman.h"
#include "luno/lunotable.h"
#include "wscript/wscripttask.h"
#include "wscript/wscriptprocess.h"
#include "world/world.h"
#include "world/wscriptcache.h"

namespace ssx::online::ssx3::game {

cWScriptProcess::cWScriptProcess(cWScriptMan* manager, unsigned int sectionId, const tWScriptProcessData* data)
{
    MEM_fill(ProcessScriptCode, 0, sizeof(ProcessScriptCode));
    SectionId = sectionId;
    Manager = manager;
    ProcessId = data->ProcessId;
    Local = 0;
    for (int i = 0; i < 3; i++) {
        ProcessScriptCode[i] = Manager->getScriptCode(data->ProcessScriptId[i]);
    }
    for (int j = 0; j < 10; j++) {
        EventScriptCode[j] = Manager->getScriptCode(data->EventScriptId[j]);
    }
    NumTasks = data->NumTasks;
    // Retail keeps &Tasks in a register from before the event loop; assigning through a reference gives that.
    cWScriptTask*& tasks = Tasks;
    tasks = new cWScriptTask[NumTasks];
    tWScriptTaskData* taskData = data->Unknown08;
    for (int k = 0; k < NumTasks; k++) {
        Tasks[k].initTask(this, taskData++);
    }
    State = 0;
    RunningTask = NumTasks;
    Next = 0;
}

cWScriptProcess::~cWScriptProcess()
{
    delete[] Tasks;
    delete Local;
}

void cWScriptProcess::update()
{
    switch (State) {
    case 0:
        break;
    case 1:
        State = 2;
    case 2:
        if (State == 2) {
            if (RunningTask < NumTasks) {
                Tasks[RunningTask].update();
            }
            if (State == 2) {
                processUpdate();
            }
        }
        break;
    }
}

// The low half of the event ID picks the handler. Trick events expose the trick to the scripts meanwhile.
void cWScriptProcess::dispatchProcessEvent(const tWScriptEvent& event)
{
    switch (event.EventId & 0xFFFF) {
    case 0:
        eventOnCollide();
        break;
    case 1:
        eventOnJump();
        break;
    case 2:
        eventOnLand();
        break;
    case 3:
        Manager->TrickDef = &event.Trick;
        eventOnTrick();
        Manager->TrickDef = 0;
        break;
    case 4:
        eventOnWipeout();
        break;
    case 5:
        eventOnReset();
        break;
    case 6:
        eventOnCollect();
        break;
    case 7:
        eventOnEvent1();
        break;
    case 8:
        eventOnEvent2();
        break;
    case 9:
        eventOnEvent3();
        break;
    }
}

unsigned int cWScriptProcess::getRunningTaskId() const
{
    if (RunningTask < NumTasks) {
        return Tasks[RunningTask].getTaskId();
    }
    return 0xFFFFFFFF;
}

void cWScriptProcess::dispatchTaskEvent(const tWScriptEvent& event)
{
    if (RunningTask < NumTasks) {
        Tasks[RunningTask].dispatchTaskEvent(event);
    }
}

void cWScriptProcess::eventOnCollide()
{
    if (EventScriptCode[0]) {
        Manager->runScriptCode(this, EventScriptCode[0]);
    }
}

void cWScriptProcess::eventOnJump()
{
    if (EventScriptCode[1] != 0) {
        Manager->runScriptCode(this, EventScriptCode[1]);
    }
}

void cWScriptProcess::eventOnLand()
{
    if (EventScriptCode[2] != 0) {
        Manager->runScriptCode(this, EventScriptCode[2]);
    }
}

void cWScriptProcess::eventOnTrick()
{
    if (EventScriptCode[3] != 0) {
        Manager->runScriptCode(this, EventScriptCode[3]);
    }
}

void cWScriptProcess::eventOnWipeout()
{
    if (EventScriptCode[4] != 0) {
        Manager->runScriptCode(this, EventScriptCode[4]);
    }
}

void cWScriptProcess::eventOnReset()
{
    if (EventScriptCode[5] != 0) {
        Manager->runScriptCode(this, EventScriptCode[5]);
    }
}

void cWScriptProcess::eventOnCollect()
{
    if (EventScriptCode[6] != 0) {
        Manager->runScriptCode(this, EventScriptCode[6]);
    }
}

void cWScriptProcess::eventOnEvent1()
{
    if (EventScriptCode[7] != 0) {
        Manager->runScriptCode(this, EventScriptCode[7]);
    }
}

void cWScriptProcess::eventOnEvent2()
{
    if (EventScriptCode[8] != 0) {
        Manager->runScriptCode(this, EventScriptCode[8]);
    }
}

void cWScriptProcess::eventOnEvent3()
{
    if (EventScriptCode[9] != 0) {
        Manager->runScriptCode(this, EventScriptCode[9]);
    }
}

// Gives the process a fresh local table, runs its start script and starts the first task.
void cWScriptProcess::processStart()
{
    if (Local) {
        delete Local;
    }
    Local = new luno::cLunoTable(8);
    State = 1;
    RunningTask = 0;
    if (ProcessScriptCode[0]) {
        Manager->runScriptCode(this, ProcessScriptCode[0]);
    }
    Manager->processStart(this);
    if (RunningTask < NumTasks) {
        Tasks[RunningTask].taskStart();
    }
}

void cWScriptProcess::processUpdate()
{
    if (ProcessScriptCode[1] != 0) {
        Manager->runScriptCode(this, ProcessScriptCode[1]);
    }
}

void cWScriptProcess::processEnd()
{
    State = 3;
    if (ProcessScriptCode[2] != 0) {
        Manager->runScriptCode(this, ProcessScriptCode[2]);
    }
    end();
}

void cWScriptProcess::end()
{
    State = 3;
    Manager->processEnd(this);
    delete Local;
    Local = 0;
}

void cWScriptProcess::processComplete()
{
    if (Manager->isProcessActive(this)) {
        processEnd();
    }
}

// Ends the running task and starts the next one, or completes the process after the last.
void cWScriptProcess::endTask()
{
    if (State == 3) {
        return;
    }
    Tasks[RunningTask].taskEnd();
    if (RunningTask + 1 < NumTasks) {
        Tasks[++RunningTask].taskStart();
    } else {
        processComplete();
    }
}

// Ends the running task and starts the one with this id.
void cWScriptProcess::gotoTask(unsigned int taskId)
{
    for (int i = 0; i < NumTasks; i++) {
        if (Tasks[i].getTaskId() == taskId) {
            if (RunningTask < NumTasks) {
                Tasks[RunningTask].abortTask();
            }
            RunningTask = i;
            Tasks[i].taskStart();
            return;
        }
    }
}

// Like gotoTask, but the running task is ended properly first.
void cWScriptProcess::advanceToTask(unsigned int taskId)
{
    for (int i = 0; i < NumTasks; i++) {
        if (Tasks[i].getTaskId() == taskId) {
            if (RunningTask < NumTasks) {
                Tasks[RunningTask].taskEnd();
            }
            RunningTask = i;
            Tasks[i].taskStart();
            return;
        }
    }
}

const char* cWScriptProcess::getScriptCode(tResourceID scriptId) const
{
    return Manager->getScriptCode(scriptId);
}

// Saves the state, the local table (its strings relative to the section's scripts) and each task.

} // namespace ssx::online::ssx3::game
