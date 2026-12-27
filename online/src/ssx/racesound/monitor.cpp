// Copied from SSX (2000)'s decomp (sound/monitor.cpp): changed only to run in SSX Online (// ONLINE:).
#include "monitor.h"

namespace ssx::online::ssx1::sound {
cMonitorInstance::cMonitorInstance()
{
    mEnabled = 0;
    mCountReset = -1;
}

cMonitorInstance::~cMonitorInstance()
{
}

// Calls the callback in delayMs, and again after mCountReset for as long as it returns 0.
void cMonitorInstance::Create(int delayMs, tMonitorCallback callback, void* ptr, int data1, int data2, int data3,
                              int data4)
{
    Reset();
    CountReset(delayMs);
    mCallback = callback;
    mPtr = ptr;
    mData1 = data1;
    mData2 = data2;
    mData3 = data3;
    mData4 = data4;
    Enable();
}

// A slot with no count to reload is free.
bool cMonitorInstance::IsFree()
{
    return mCountReset == -1;
}

void cMonitorInstance::Reset()
{
    Disable();
    CountReset(-1);
}

// Sets the time to the next call and between the calls after it.
void cMonitorInstance::CountReset(int count)
{
    mCountReset = count;
    mCountdown = count;
}

void cMonitorInstance::Enable()
{
    mEnabled = 1;
}

void cMonitorInstance::Disable()
{
    mEnabled = 0;
}

// The sound library calls this 100 times a second.
void MONITOR_Callback()
{
    gMonitor->MONITOR_Update();
}

cMonitor::cMonitor()
    : cSndPlayOpts(), mCounter(0), mLastCounter(0), mReEntryCheck(0), mPaused(0)
{
    gMonitor = this;
    SNDSYS_add100hzclient(MONITOR_Callback);
}

cMonitor::~cMonitor()
{
    SNDSYS_remove100hzclient(MONITOR_Callback);
    gMonitor = 0;
}

// Counts the 100 Hz ticks while not paused.
void cMonitor::MONITOR_Update()
{
    if (!mPaused) {
        mCounter++;
    }
}

// The nth free slot (from 1), or -1.
int cMonitor::MONITOR_GetFreeInstance(int nth)
{
    for (int i = 0; i < 48; i++) {
        if (mMonitorInstance[i].IsFree()) {
            if (--nth == 0) {
                return i;
            }
        }
    }
    return -1;
}

// Posts the callback in a free slot. Nested calls take successive free slots.
int cMonitor::MONITOR_Create(int time, tMonitorCallback callback, void* ptr, int a, int b, int c, int d)
{
    int slot = MONITOR_GetFreeInstance(++mReEntryCheck);
    if (slot >= 0) {
        mMonitorInstance[slot].Create(time, callback, ptr, a, b, c, d);
    }
    mReEntryCheck--;
    return slot;
}

void cMonitor::MONITOR_Destroy(int slot)
{
    if (slot >= 0) {
        mMonitorInstance[slot].Reset();
    }
}

void cMonitor::MONITOR_DestroyAll()
{
    for (int i = 0; i < 48; i++) {
        mMonitorInstance[i].Reset();
    }
}

// Resets every slot that calls callback.
void cMonitor::MONITOR_DestroyAll(tMonitorCallback callback)
{
    for (int i = 0; i < 48; i++) {
        if (mMonitorInstance[i].Calls(callback)) {
            mMonitorInstance[i].Reset();
        }
    }
}

// The copies of the header's inline functions.

// The unit's uninitialised data.
cMonitor* gMonitor;

} // namespace ssx::online::ssx1::sound
