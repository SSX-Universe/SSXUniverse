// Copied from SSX (2000)'s decomp (sound/monitor.h): changed only to run in SSX Online (// ONLINE:).
// From the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24), with this game's layout: all of
// the functions of sound/monitor match, and the base classes' headers have this game's members.
#pragma once

#include "sndplayopts.h"

namespace ssx::online::ssx1::sound {
// The inline functions of cMonitor have out-of-line copies in sound/monitor (#pragma implementation in the .cpp).

class cController;
class cMonitorInstance;
// A callback of a monitor slot: a member of the full sound system, called with the slot (cController's base
// cMusicSys sits at offset 0, so music callbacks need no adjustment).
typedef int (cController::*tMonitorCallback)(cMonitorInstance*);

// One periodic callback slot of cMonitor. Size 0x2C. The names are SSX 3's.
class cMonitorInstance {
public:
    cMonitorInstance();
    ~cMonitorInstance();
    // Sets the slot up to run the callback after delayMs.
    void Create(int delayMs, tMonitorCallback callback, void* ptr, int data1, int data2, int data3, int data4);
    bool IsFree();
    void Reset(); // disables the slot and clears its countdown
    void CountReset(int count);
    void Enable();
    void Disable();
    // Whether callback is the one this slot calls. Descriptive name; written in place it does not match.
    int Calls(tMonitorCallback callback) { return callback == mCallback; }
    // Counts the slot down and runs its callback on controller when it reaches zero (SSX 3's name and signature).
    void Update(cController* ControlPtr);

    /* 0x00 */ int mEnabled;
    /* 0x04 */ int mCountReset;
    /* 0x08 */ int mCountdown;
    /* 0x0C */ tMonitorCallback mCallback;
    /* 0x14 */ int mCounter;
    /* 0x18 */ void* mPtr;
    /* 0x1C */ int mData1;
    /* 0x20 */ int mData2;
    /* 0x24 */ int mData3;
    /* 0x28 */ int mData4;
};

// Tracks the sounds started through it. Only the members used by decompiled code are declared.
class cMonitor : public cSndPlayOpts {
public:
    cMonitor();
    ~cMonitor();
    virtual void MONITOR_Update(); // the vtable's one new slot
    // SSX 3's names.
    void MONITOR_Pause() { mPaused = 1; }
    void MONITOR_Resume() { mPaused = 0; }
    int MONITOR_Paused() { return mPaused; }
    int MONITOR_Counter() { return mCounter; }
    // Seconds since the last call (the counter runs at 100 Hz).
    float MONITOR_Delta()
    {
        int counter = mCounter;
        int last = mLastCounter;
        mLastCounter = counter;
        return (counter - last) / 100.0f;
    }
    int MONITOR_GetFreeInstance(int nth); // the index of the nth free callback slot, or -1
    // Starts a callback that runs after time (ms) and each time it asks for; returns its slot, or -1.
    int MONITOR_Create(int time, tMonitorCallback callback, void* ptr, int a, int b, int c, int d);
    void MONITOR_Destroy(int slot); // resets one slot
    void MONITOR_DestroyAll(); // resets every slot
    void MONITOR_DestroyAll(tMonitorCallback callback); // frees every slot that would call callback

    // The three counters are volatile in the PSP build's debug info too (cMonitor, at 0x8C, 0x90 and 0x94 there): the
    // 100 Hz callback changes them from another thread.

    /* 0x32160 */ volatile int mCounter;
    /* 0x32164 */ volatile int mLastCounter;
    /* 0x32168 */ volatile int mReEntryCheck;
    /* 0x3216C */ int mPaused;
    /* 0x32170 */ cMonitorInstance mMonitorInstance[48];
};

// The monitor the 100 Hz callback drives; set by the constructor (this game's destructor leaves it).
extern cMonitor* gMonitor;

// The 100 Hz callback that drives gMonitor.
void MONITOR_Callback();

} // namespace ssx::online::ssx1::sound
