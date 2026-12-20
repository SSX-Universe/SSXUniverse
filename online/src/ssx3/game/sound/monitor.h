// Copied from SSX 3 (the decomp's src/sound/monitor.h).
#ifndef SOUND_MONITOR_H
#define SOUND_MONITOR_H

#include "sound/sndplayopts.h"

#include <deque>

namespace ssx::online::ssx3::game {

// One periodic callback slot of cMonitor.
class cMonitorInstance {
public:
    cMonitorInstance();
    // Sets the slot up to run the callback after delayMs (PSP names from here).
    void Create(int delayMs, eSoundCallback callback, void* ptr, int data1,
                int data2, int data3, int data4);
    bool IsFree();
    void Reset();
    void CountReset(int count);
    void Enable();
    void Disable();
    // Counts the slot down and runs its callback on controller when it reaches zero (PSP name and signature).
    void Update(cSSXAudio* controller);

    int mEnabled;
    int mCountReset;
    int mCountdown;
    eSoundCallback mCallback;
    int mCounter;
    void* mPtr;
    int mData1;
    int mData2;
    int mData3;
    int mData4;
};

// Tracks the sounds started through it.
class cMonitor : public cSndPlayOpts {
public:
    cMonitor();
    void MONITOR_Update();
    // PSP names; July 17 linkonces, so inline.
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
        return (counter - last) * 0.01f;
    }
    // The index of the nth free callback slot, or -1.
    int MONITOR_GetFreeInstance(int nth);
    void MONITOR_Destroy(int slot); // resets one instance (unnamed)
    // Frees every slot that would call callback.
    void MONITOR_DestroyAll(eSoundCallback callback);
    void MONITOR_DestroyAll(); // resets every instance (PSP name; GetStreamSys()->MONITOR_DestroyAll() on the PS2)
    // Posts a callback to run after delayMs (a delayed sound).
    int MONITOR_Create(int delayMs, eSoundCallback callback, void* ptr,
                       int data1, int data2, int data3, int data4);

    int mCounter;
    int mLastCounter;
    int mReEntryCheck;
    int mPaused;
    std::deque<cMonitorInstance> mMonitorInstance; // ONLINE: as many as it takes
};

} // namespace ssx::online::ssx3::game

#endif /* SOUND_MONITOR_H */
