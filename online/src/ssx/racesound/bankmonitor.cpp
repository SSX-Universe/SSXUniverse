// Copied from SSX (2000)'s decomp (sound/bankmonitor.cpp): changed only to run in SSX Online (// ONLINE:).
#include "streamsys.h"

namespace ssx::online::ssx1::sound {
cBankMonitorInstance::cBankMonitorInstance()
{
    mMonitorType = MONITOR_NONE;
    mFading = 0;
}

cBankMonitorInstance::~cBankMonitorInstance()
{
}

// Whether the sound has finished, asked of the library that plays this kind of sound.
bool cBankMonitorInstance::DonePlaying()
{
    switch (mMonitorType) {
    case MONITOR_BANK:
        return SNDover(mHandle) != 0;
    case MONITOR_STREAM: {
        SNDREQUESTSTATUS status;
        if (SNDSTRM_requeststatus(mHandle, &status) >= 0) {
            if (status.state == 3) {
                return true;
            }
            return false;
        }
        return true;
    }
    }
    return true;
}

void cBankMonitorInstance::Reset()
{
    StopSound();
    mMonitorType = MONITOR_NONE;
    mFading = 0;
}

// A slot is free when it holds no sound, or when its sound has no radius (so it is never restarted) and has
// finished.
bool cBankMonitorInstance::IsFree()
{
    if (mMonitorType == MONITOR_NONE) {
        return true;
    }
    if (mRadius == 0.0f && DonePlaying()) {
        Reset();
        return true;
    }
    return false;
}

float cBankMonitorInstance::DistSq(const t4vect& a, const t4vect& b)
{
    float x = a.x() - b.x();
    float y = a.y() - b.y();
    float z = a.z() - b.z();
    return x * x + y * y + z * z;
}

// Volume at a distance (given squared): a squared fall-off that reaches 0 at vanish.
int ExpScale(int Vol, float DistSq, float Vanish)
{
    float Dist = EA::Math::fSqrt(DistSq);
    Dist -= 0.5f;
    if (Dist < 0.0f) {
        Dist = 0.0f;
    }
    int result = 0;
    if (Dist < Vanish && 0.0f < Vanish) {
        float scale = (Vanish - Dist) / Vanish;
        result = (int)(scale * scale * Vol);
    }
    return result;
}

int cBankMonitorInstance::Dist2Vol(int Vol, float DistSq, float Vanish)
{
    return ExpScale(Vol, DistSq, Vanish);
}

// Pitch multiplier for a sound moving at delta / time, against the speed of sound (331 m/s). Tricky's clamps
// the speed; this game's does not.
float cBankMonitorInstance::Doppler(float Delta, float Time)
{
    return (Delta / Time + 331.0f) / 331.0f;
}

void cBankMonitorInstance::SetBank(int Bank, int Patch)
{
    mRestartBank = Bank;
    mRestartPatch = Patch;
}

void cBankMonitorInstance::SetStream(cStreamInstance* stream, const char* name, int offset)
{
    mStream = stream;
    libc__strcpy_newlib_(mRestartName, name);
    mRestartOffset = offset;
}

void cBankMonitorInstance::SetLastDistance(cBankMonitor* Monitor)
{
    SNDPLAYOPTS opts;
    mLastDist = EA::Math::fSqrt(Monitor->Calc3DPos(this, &opts));
}

// Moves the sound around the listener.
void cBankMonitorInstance::PosUpdate(int Azimuth, int Elevation)
{
    switch (mMonitorType) {
    case MONITOR_BANK:
        SND3dpos(mHandle, Azimuth, Elevation);
        break;
    case MONITOR_STREAM:
        mStream->Set3DPosition(Azimuth, Elevation);
        break;
    }
}

// Sets the pitch multiplier, kept between 1 and 0x3FFF.
void cBankMonitorInstance::PitchUpdate(int Pitch)
{
    Pitch = Pitch < 0x4000 ? Pitch : 0x3FFF;
    Pitch = Pitch > 0 ? Pitch : 1;
    switch (mMonitorType) {
    case MONITOR_BANK:
        SNDpitchmult(mHandle, Pitch);
        break;
    case MONITOR_STREAM:
        mStream->SetPitch(Pitch);
        break;
    }
}

// Sends the new volume; a volume of -1 stops the sound instead.
void cBankMonitorInstance::VolUpdate(int Vol)
{
    int vol = ps2_max(ps2_min(Vol, 127), 0);
    switch (mMonitorType) {
    case MONITOR_BANK:
        vol = (int)(gSfxVolumeScale * vol);
        if (Vol == -1) {
            SNDstop(mHandle);
        } else {
            SNDvol(mHandle, vol);
        }
        break;
    case MONITOR_STREAM:
        if (Vol == -1) {
            mStream->Purge();
        } else {
            mStream->SetBaseVolume(vol);
        }
        break;
    }
}

// Fades a bank sound out; a volume target of -1 stops it.
void cBankMonitorInstance::StopSound()
{
    mActive = false;
    if (mMonitorType == MONITOR_BANK) {
        SNDautovol(mHandle, 25, -1);
    }
}

// Starts the instance's bank sound again, silent, with its own volume control.
void cBankMonitorInstance::RestartSound(cBankMonitor* Monitor)
{
    mActive = true;
    if (mMonitorType == MONITOR_BANK) {
        Monitor->OPTS_Open();
        Monitor->OPTS_VolControl(mVolControl);
        Monitor->OPTS_Vol(0);
        mHandle = SNDBANK_play(mRestartBank, mRestartPatch, Monitor->OPTS_Current());
        Monitor->OPTS_Close();
    }
}

// Stops the sound when the listener is beyond its radius and restarts it when back inside; a zero radius
// means no limit. Returns whether the sound is active.
bool cBankMonitorInstance::CheckActive(cBankMonitor* Monitor, float Dist)
{
    if (mRadius == 0.0f) {
        return true;
    }
    if (mActive) {
        if (Dist > mRadius) {
            StopSound();
            return false;
        }
        return true;
    }
    if (Dist < mRadius) {
        RestartSound(Monitor);
        return true;
    }
    return false;
}

// Repositions a playing sound and updates its pitch and volume.
void cBankMonitorInstance::Update3D(cBankMonitor* Monitor, float Time)
{
    int vol;
    if (Monitor->mPositionalEnable && mPosition) {
        SNDPLAYOPTS opts;
        float distSq = Monitor->Calc3DPos(this, &opts);
        float dist = EA::Math::fSqrt(distSq);
        if (!CheckActive(Monitor, dist)) {
            return;
        }
        float pitch;
        if (mLastDist != -1.0f && Monitor->mDopplerEnable) {
            pitch = Doppler(mLastDist - dist, Time);
        } else {
            pitch = 1.0f;
        }
        PosUpdate(opts.azimuth, opts.elevation);
        PitchUpdate((int)(pitch * 4096.0f));
        if (mVanish == 0.0f) {
            vol = Dist2Vol(mBaseVol, distSq, 50.0f);
        } else {
            vol = Dist2Vol(mBaseVol, distSq, mVanish);
        }
        vol = vol < 128 ? vol : 127;
        vol = vol > -1 ? vol : 0;
        mLastDist = dist;
    } else {
        vol = mBaseVol;
    }
    if (!mFading) {
        if (mVolControl) {
            vol = (int)(vol * *mVolControl);
        }
        VolUpdate(vol);
    }
}

void cBankMonitorInstance::Pause()
{
    if (!IsFree()) {
        PitchUpdate(0);
        VolUpdate(0);
    }
}

void cBankMonitorInstance::Resume()
{
    if (!IsFree()) {
        PitchUpdate(0x1000);
    }
}

// Fades a sound out over time (100 library ticks per second) when the level is -1; otherwise sets its volume
// (0 to 127) at once.
void cBankMonitorInstance::Fade(float Duration, int Level)
{
    if (Level == -1) {
        mFading = 1;
    } else {
        Level = Level < 128 ? Level : 127;
        Level = Level > -1 ? Level : 0;
    }
    switch (mMonitorType) {
    case MONITOR_BANK:
        if (mFading) {
            SNDautovol(mHandle, (int)(Duration * 100.0f), Level);
        } else {
            SNDvol(mHandle, Level);
        }
        break;
    case MONITOR_STREAM:
        if (mFading) {
            mStream->Purge();
        } else {
            mStream->SetBaseVolume(Level);
        }
        break;
    }
}

cBankMonitor::cBankMonitor()
    : cMonitor(), mReEntry(0), mDopplerEnable(true), mPositionalEnable(true), mPaused(0)
{
}

cBankMonitor::~cBankMonitor()
{
}

// The index of the SkipCount-th free instance (counting from 1), or -1.
int cBankMonitor::FindFreeInstance(int SkipCount)
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        if (mBankMonitorInstance[i].IsFree() && --SkipCount == 0) {
            return i;
        }
    }
    SoundSys->SndAssert(0, "0", "sound/newsound/bankmonitor.cpp", 553);
    return -1;
}

// Takes a free entry for a sound that was started, with the options set before; without a free one a bank's sound is
// stopped.
cBankMonitorInstance* cBankMonitor::BANKMONITOR_Create(int Handle, int Vol, eMonitorType Type)
{
    cBankMonitorInstance* instance = 0;
    mReEntry++;
    int index = FindFreeInstance(mReEntry);
    if (index >= 0) {
        instance = &mBankMonitorInstance[index];
        instance->Reset();
        instance->SetType(Type);
        instance->SetHandle(Handle);
        instance->SetVolControl(OPTS_GetVolControl());
        instance->SetBaseVol(Vol);
        instance->SetPosition(static_cast<const t4vect*>(OPTS_GetPos()));
        instance->SetCallback(OPTS_GetCallback());
        instance->SetPtr(OPTS_GetPtr());
        instance->SetViewport(OPTS_GetViewport());
        if (OPTS_GetStaticPos()) {
            instance->SetStatic();
        }
        instance->SetVanish(OPTS_GetVanish());
        instance->SetRadius(OPTS_GetRadius());
        if (OPTS_GetPos()) {
            instance->SetLastDistance(this);
        }
        instance->SetActive(Handle >= 0);
    } else {
        bxLogPrint("************* WARNING: Out of BankMonitor instances\n");
        if (Type == MONITOR_BANK) {
            SNDstop(Handle);
        }
    }
    mReEntry--;
    return instance;
}

void cBankMonitor::BANKMONITOR_Pause()
{
    mPaused = 1;
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        mBankMonitorInstance[i].Pause();
    }
}

void cBankMonitor::BANKMONITOR_Resume()
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        mBankMonitorInstance[i].Resume();
    }
    mPaused = 0;
}

void cBankMonitor::BANKMONITOR_FadeOut(int handle, float fadeTime)
{
    cBankMonitorInstance* instance = BANKMONITOR_GetHandle(handle);
    if (instance) {
        instance->Fade(fadeTime, -1);
    }
}

void cBankMonitor::BANKMONITOR_Destroy(int Index)
{
    mBankMonitorInstance[Index].Reset();
}

void cBankMonitor::BANKMONITOR_DestroyAll()
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        BANKMONITOR_Destroy(i);
    }
}

void cBankMonitor::BANKMONITOR_DestroyAll(tSndPlayCallback Callback)
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        if (mBankMonitorInstance[i].Calls(Callback)) {
            mBankMonitorInstance[i].Reset();
        }
    }
}

// The instance playing this bank sound, or 0.
cBankMonitorInstance* cBankMonitor::BANKMONITOR_GetHandle(int Handle)
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        cBankMonitorInstance* instance = &mBankMonitorInstance[i];
        if (!instance->IsFree() && instance->mMonitorType == MONITOR_BANK && instance->mHandle == Handle) {
            return instance;
        }
    }
    return 0;
}

void cBankMonitor::BANKMONITOR_StopHandle(int Handle)
{
    cBankMonitorInstance* instance = BANKMONITOR_GetHandle(Handle);
    if (instance) {
        instance->Reset();
    }
}

// How many entries in use are active.
int cBankMonitor::BANKMONITOR_Active()
{
    int count = 0;
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        cBankMonitorInstance* instance = &mBankMonitorInstance[i];
        if (!instance->IsFree() && instance->mActive) {
            count++;
        }
    }
    return count;
}

// How many entries are in use.
int cBankMonitor::BANKMONITOR_Used()
{
    int count = 0;
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        if (!mBankMonitorInstance[i].IsFree()) {
            count++;
        }
    }
    return count;
}

// Forgets every instance's last distance, so the Doppler shift doesn't jump on the new camera.
void cBankMonitor::BANKMONITOR_CameraChange()
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        mBankMonitorInstance[i].InvalidateDoppler();
    }
}

bool cBankMonitor::BANKMONITOR_PositionalEnabled()
{
    return mPositionalEnable;
}

bool cBankMonitor::BANKMONITOR_DopplerEnabled()
{
    return mDopplerEnable;
}

void cBankMonitor::BANKMONITOR_SetPositional(bool Enable)
{
    mPositionalEnable = Enable;
}

void cBankMonitor::BANKMONITOR_SetDoppler(bool Enable)
{
    mDopplerEnable = Enable;
}

int cBankMonitor::BANKMONITOR_Paused()
{
    return mPaused;
}

cBankMonitorInstance* cBankMonitor::BANKMONITOR_GetInstance(int Index)
{
    return &mBankMonitorInstance[Index];
}

// The unit's small variables.
float gSfxVolumeScale = 1.0f;

} // namespace ssx::online::ssx1::sound
