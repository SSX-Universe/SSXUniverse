// Copied from SSX 3 (the decomp's src/sound/monitor.cpp).
#include "sound/monitor.h"

namespace ssx::online::ssx3::game {

cMonitorInstance::cMonitorInstance()
{
    mEnabled = 0;
    mCountReset = -1;
}

void cMonitorInstance::Create(int delayMs, eSoundCallback callback,
                              void* ptr, int data1, int data2, int data3, int data4)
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

cMonitor::cMonitor() : mCounter(0), mLastCounter(0), mReEntryCheck(0), mPaused(0)
{
}

// Counts the 100 Hz ticks while not paused.
void cMonitor::MONITOR_Update()
{
    if (!mPaused) {
        mCounter++;
    }
}

int cMonitor::MONITOR_GetFreeInstance(int nth)
{
    for (int i = 0; i < static_cast<int>(mMonitorInstance.size()); i++) {
        if (mMonitorInstance[i].IsFree()) {
            if (--nth == 0) {
                return i;
            }
        }
    }
    return -1;
}

// Posts the callback in a free slot. Nested calls take successive free slots.
int cMonitor::MONITOR_Create(int delayMs, eSoundCallback callback, void* ptr,
                             int data1, int data2, int data3, int data4)
{
    int slot = MONITOR_GetFreeInstance(++mReEntryCheck);
    if (slot < 0) {
        mMonitorInstance.emplace_back();
        slot = static_cast<int>(mMonitorInstance.size()) - 1;
    }
    if (slot >= 0) {
        mMonitorInstance[slot].Create(delayMs, callback, ptr, data1, data2, data3, data4);
    }
    mReEntryCheck--;
    return slot;
}

void cMonitor::MONITOR_Destroy(int slot)
{
    mMonitorInstance[slot].Reset();
}

// Resets every instance.
void cMonitor::MONITOR_DestroyAll()
{
    for (int i = 0; i < static_cast<int>(mMonitorInstance.size()); i++) {
        mMonitorInstance[i].Reset();
    }
}

// Resets every monitor instance that calls back through callback.
void cMonitor::MONITOR_DestroyAll(eSoundCallback callback)
{
    for (int i = 0; i < static_cast<int>(mMonitorInstance.size()); i++) {
        cMonitorInstance* inst = &mMonitorInstance[i];
        eSoundCallback cb = callback;
        bool same = cb == inst->mCallback;
        if (same) {
            inst->Reset();
        }
    }
}

} // namespace ssx::online::ssx3::game
