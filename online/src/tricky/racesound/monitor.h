// Copied from SSX Tricky's decomp (sound/monitor.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_MONITOR_H
#define TRICKY_SOUND_SOUND_MONITOR_H

#include "sndplayopts.h"

namespace ssx::online::tricky::sound {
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
    // Descriptive name: whether callback is the one this slot calls.
    int Calls(tMonitorCallback callback) { return callback == mCallback; }
    // Counts the slot down and runs its callback on controller when it reaches zero (SSX 3's name and signature).
    void Update(cController* ControlPtr);

    int mEnabled;
    int mCountReset;
    int mCountdown;
    tMonitorCallback mCallback;
    int mCounter;
    void* mPtr;
    int mData1;
    int mData2;
    int mData3;
    int mData4;
};

enum { NUM_MONITORS = 48 }; // descriptive name

// Calls functions of the sound system after a time or again and again, from the sound library's 100 Hz callback.
class cMonitor : public cSndPlayOpts {
public:
    cMonitor(eSOUNDDEF_MODE audioMode);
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
    int MONITOR_Create(int time, tMonitorCallback callback, void* ptr, int data1, int data2, int data3,
                       int data4);
    void MONITOR_Destroy(int slot); // resets one slot
    void MONITOR_DestroyAll(); // resets every slot
    void MONITOR_DestroyAll(tMonitorCallback callback); // frees every slot that would call callback

    // The three counters are volatile in the PSP build's debug info too (cMonitor, at 0x8C, 0x90 and 0x94 there): the
    // 100 Hz callback changes them from another thread.
    volatile int mCounter;
    volatile int mLastCounter;
    volatile int mReEntryCheck;
    int mPaused;
    cMonitorInstance mMonitorInstance[NUM_MONITORS];
};

// The monitor the 100 Hz callback drives; set by the constructor, cleared by the destructor.
extern cMonitor* gMonitor;

// The 100 Hz callback that drives gMonitor.
void MONITOR_Callback();

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_MONITOR_H */
