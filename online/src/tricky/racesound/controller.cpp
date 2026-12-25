// Copied from SSX Tricky's decomp (sound/controller.cpp): changed only to run in SSX Online (// ONLINE:).
#include "controller.h"

namespace ssx::online::tricky::sound {
cController::cController(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode)
    : cCrowdSys(MaxBanks, numStreams, audioMode)
{
    Unknown382C = 0;
}

cController::~cController()
{
}

void cBankMonitorInstance::Update(cController* Monitor, float Time)
{
    if (IsFree()) {
        return;
    }
    if (Time > 0.0f) {
        if (mCallback != 0) {
            (Monitor->*mCallback)(this, Time);
        }
        Update3D(Monitor, Time);
    }
}

// Updates every bank monitor instance; time stands still for them while the monitor is paused.
void cController::BANKMONITOR_Update(float Time)
{
    if (mPaused) {
        Time = 0.0f;
    }
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        mBankMonitorInstance[i].Update(this, Time);
    }
}

void cMonitorInstance::Update(cController* ControlPtr)
{
    if (mEnabled == 0) {
        return;
    }
    mCountdown -= 10; // ms
    if (mCountdown < 5) {
        if ((ControlPtr->*mCallback)(this) != 0) {
            Reset();
            return;
        }
        mCountdown += mCountReset;
    }
}

// Unless monitoring is paused, runs the monitor's own update and then every callback slot on this controller.
void cController::MONITOR_Update()
{
    if (!cMonitor::mPaused) {
        cMonitor::MONITOR_Update();
        for (int i = 0; i < NUM_MONITORS; i++) {
            mMonitorInstance[i].Update(this);
        }
    }
}

void cController::Update(float time)
{
    ASYNCSYS_Update();
    CROWD_Update();
    BANKMONITOR_Update(time);
    updateVolume();
    SPEECH_Update();
    STREAM_Update();
}

} // namespace ssx::online::tricky::sound
