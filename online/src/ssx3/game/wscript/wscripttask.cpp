// Copied from SSX 3 (the decomp's src/wscript/wscripttask.cpp).
#include "common.h"
#include "outside.h"
#include "wscript/wscriptman.h"
#include "luno/lunotable.h"
#include "wscript/wscripttask.h"
#include "wscript/wscriptprocess.h"
#include "world/world.h"
#include "world/wscriptcache.h"

namespace ssx::online::ssx3::game {

cWScriptTask::cWScriptTask()
{
    MEM_fill(TaskScriptCode, 0, sizeof(TaskScriptCode));
    Process = 0;
    TaskId = 0;
    State = kTaskState_Init;
}

// Looks up the task's and its events' script code in the process.
void cWScriptTask::initTask(cWScriptProcess* process, tWScriptTaskData* data)
{
    Process = process;
    TaskId = data->TaskId;
    for (int i = 0; i < 3; i++) {
        TaskScriptCode[i] = Process->getScriptCode(data->TaskScriptId[i]);
    }
    for (int i = 0; i < 10; i++) {
        EventScriptCode[i] = Process->getScriptCode(data->EventScriptId[i]);
    }
}

// A started task moves to update; an updating task runs its update script.
void cWScriptTask::update()
{
    switch (State) {
    case kTaskState_Init:
        break;
    case kTaskState_Start:
        State = kTaskState_Update;
        taskUpdate();
        break;
    case kTaskState_Update:
        taskUpdate();
        break;
    }
}

// While the task updates, the low half of the event ID picks the handler, as in cWScriptProcess.
void cWScriptTask::dispatchTaskEvent(const tWScriptEvent& event)
{
    if (State == kTaskState_Update) {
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
            Process->Manager->TrickDef = &event.Trick;
            eventOnTrick();
            Process->Manager->TrickDef = 0;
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
}

void cWScriptTask::eventOnCollide()
{
    if (EventScriptCode[0] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[0]);
    }
}

void cWScriptTask::eventOnJump()
{
    if (EventScriptCode[1] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[1]);
    }
}

void cWScriptTask::eventOnLand()
{
    if (EventScriptCode[2] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[2]);
    }
}

void cWScriptTask::eventOnTrick()
{
    if (EventScriptCode[3] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[3]);
    }
}

void cWScriptTask::eventOnWipeout()
{
    if (EventScriptCode[4] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[4]);
    }
}

void cWScriptTask::eventOnReset()
{
    if (EventScriptCode[5] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[5]);
    }
}

void cWScriptTask::eventOnCollect()
{
    if (EventScriptCode[6] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[6]);
    }
}

void cWScriptTask::eventOnEvent1()
{
    if (EventScriptCode[7] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[7]);
    }
}

void cWScriptTask::eventOnEvent2()
{
    if (EventScriptCode[8] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[8]);
    }
}

void cWScriptTask::eventOnEvent3()
{
    if (EventScriptCode[9] != 0) {
        Process->Manager->runScriptCode(this, EventScriptCode[9]);
    }
}

void cWScriptTask::taskStart()
{
    if (State != kTaskState_Start) {
        State = kTaskState_Start;
        if (TaskScriptCode[0] != 0) {
            Process->Manager->runScriptCode(this, TaskScriptCode[0]);
        }
    }
}

void cWScriptTask::taskUpdate()
{
    if (TaskScriptCode[1] != 0) {
        Process->Manager->runScriptCode(this, TaskScriptCode[1]);
    }
}

void cWScriptTask::taskEnd()
{
    if (State != kTaskState_End) {
        State = kTaskState_End;
        if (TaskScriptCode[2] != 0) {
            Process->Manager->runScriptCode(this, TaskScriptCode[2]);
        }
    }
}

} // namespace ssx::online::ssx3::game
