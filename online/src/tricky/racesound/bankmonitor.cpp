// Copied from SSX Tricky's decomp (sound/bankmonitor.cpp): changed only to run in SSX Online (// ONLINE:).
#include "streamsys.h"

namespace ssx::online::tricky::sound {
cBankMonitorInstance::cBankMonitorInstance()
{
    mMonitorType = MONITOR_NONE;
    mFading = 0;
    mCloseStateLocked = false;
    mVolMultiplier = -1.0f;
    mLastPitch = 0x8000;
    mLastVolume = -1;
    mLastAzimuth = -30000;
}

cBankMonitorInstance::~cBankMonitorInstance()
{
}

// Whether the sound has finished, asked of the library that plays this kind of sound.
bool cBankMonitorInstance::DonePlaying()
{
    switch (mMonitorType) {
    case MONITOR_BANK: {
        SNDSYS_entercritical();
        bool over = SNDover(mHandle) != 0;
        SNDSYS_leavecritical();
        return over;
    }
    case MONITOR_MIDI: {
        SNDSYS_entercritical();
        int status = SNDseqstatus(mHandle);
        SNDSYS_leavecritical();
        return status == SEQSTATUS_STOPPED || status < 0;
    }
    case MONITOR_STREAM: {
        SNDREQUESTSTATUS status;
        SNDSYS_entercritical();
        if (SNDSTRM_requeststatus(mHandle, &status) >= 0) {
            SNDSYS_leavecritical();
            return status.state == REQUESTSTATE_FINISHED;
        }
        SNDSYS_leavecritical();
        return true;
    }
    }
    return true;
}

void cBankMonitorInstance::Reset()
{
    StopSound();
    mLastPitch = 0x8000;
    mLastVolume = -1;
    mMonitorType = MONITOR_NONE;
    mFading = 0;
    mCloseStateLocked = false;
    mLastAzimuth = 0xFFFF;
}

// A slot is free when it holds no sound, or when its sound closes itself on end and has finished.
bool cBankMonitorInstance::IsFree()
{
    if (mMonitorType == MONITOR_NONE) {
        return true;
    }
    if (mCloseOnEnd && DonePlaying()) {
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

// Volume at a distance: a squared fall-off that reaches 0 at vanish.
int ExpScale(int Vol, float Dist, float Vanish)
{
    Dist -= 0.5f;
    if (Dist < 0.0f) {
        Dist = 0.0f;
    }
    int result = 0;
    if (Dist < Vanish && 0.0f < Vanish) {
        float scale = (Vanish - Dist) / Vanish;
        result = static_cast<int>(scale * scale * Vol);
    }
    return result;
}

int cBankMonitorInstance::Dist2Vol(int Vol, float Dist, float Vanish)
{
    return ExpScale(Vol, Dist, Vanish);
}

// Pitch multiplier for a sound moving at delta / time, clamped to +-20 mph (894.08 cm/s).
float cBankMonitorInstance::Doppler(float delta, float time)
{
    float speed = delta / time;
    const float kMaxSpeed = 20.0f * 44.704f; // 20 mph in cm/s
    if (speed < -kMaxSpeed) {
        speed = -kMaxSpeed;
    } else if (kMaxSpeed < speed) {
        speed = kMaxSpeed;
    }
    return (speed + 8000.0f) / 8000.0f;
}

void cBankMonitorInstance::SetBank(int Bank, int Patch)
{
    mRestartBank = Bank;
    mRestartPatch = Patch;
}

void cBankMonitorInstance::SetStream(cStreamInstance* stream, const char* name, int offset)
{
    mStream = stream;
    snprintf(mRestartName, sizeof(mRestartName), "%s", name);
    mRestartOffset = offset;
}

void cBankMonitorInstance::SetMIDI(char* midiData, int bank)
{
    mRestartData = midiData;
    mRestartPatch = bank;
}

void cBankMonitorInstance::SetLastDistance(cBankMonitor* monitor)
{
    SNDPLAYOPTS opts;
    mLastDist = EA::Math::fSqrt(monitor->Calc3DPos(this, &opts));
}

// Repositions the sound, skipping azimuth changes smaller than 512.
void cBankMonitorInstance::PosUpdate(int azimuth, int elevation)
{
    int delta = azimuth - mLastAzimuth;
    if (delta > -512 && delta < 512) {
        return;
    }
    mLastAzimuth = azimuth;
    switch (mMonitorType) {
    case MONITOR_BANK:
        SNDSYS_entercritical();
        SND3dpos(mHandle, azimuth, elevation);
        SNDSYS_leavecritical();
        break;
    case MONITOR_MIDI:
        SNDSYS_entercritical();
        SNDMIDI_azimuth(mHandle, azimuth);
        SNDSYS_leavecritical();
        break;
    case MONITOR_STREAM:
        mStream->Set3DPosition(azimuth, elevation);
        break;
    }
}

// Sets the pitch, skipping changes smaller than 256.
void cBankMonitorInstance::PitchUpdate(int Pitch)
{
    Pitch = ps2_max(ps2_min(Pitch, 0x3FFF), 0);
    int delta = Pitch - mLastPitch;
    if (delta > -256 && delta < 256) {
        return;
    }
    mLastPitch = Pitch;
    switch (mMonitorType) {
    case MONITOR_BANK:
        SNDSYS_entercritical();
        SNDpitchmult(mHandle, Pitch);
        SNDSYS_leavecritical();
        break;
    case MONITOR_MIDI:
        SNDSYS_entercritical();
        SNDMIDI_pitchmult(mHandle, Pitch);
        SNDSYS_leavecritical();
        break;
    case MONITOR_STREAM:
        mStream->SetPitch(Pitch);
        break;
    }
}

// Descriptive name: scales a volume by the multiplier, if there is one, and keeps it from 0 to 127.
#define SCALE_VOLUME(volume, multiplier) \
    if (multiplier >= 0.0f) { \
        volume = static_cast<int>(multiplier * volume); \
    } \
    volume = volume < 128 ? volume : 127; \
    volume = volume > -1 ? volume : 0;

// Applies the monitor's volume multiplier and sends the new volume when it moved by more than 4. A volume
// of -1 stops the sound instead.
void cBankMonitorInstance::VolUpdate(int Vol)
{
    int requested = Vol;
    switch (mMonitorType) {
    case MONITOR_BANK:
        SCALE_VOLUME(Vol, mVolMultiplier)
        if (mLastVolume >= 0 && static_cast<unsigned int>(Vol - mLastVolume + 4) <= 8) {
            return;
        }
        mLastVolume = Vol;
        SNDSYS_entercritical();
        if (requested == -1) {
            SNDstop(mHandle);
        } else {
            SNDvol(mHandle, Vol);
        }
        SNDSYS_leavecritical();
        return;
    case MONITOR_MIDI:
        SCALE_VOLUME(Vol, mVolMultiplier)
        if (mLastVolume >= 0 && static_cast<unsigned int>(Vol - mLastVolume + 4) <= 8) {
            return;
        }
        mLastVolume = Vol;
        SNDSYS_entercritical();
        if (requested == -1) {
            SNDseqstop(mHandle);
        } else {
            SNDseqvol(mHandle, Vol);
        }
        SNDSYS_leavecritical();
        return;
    case MONITOR_STREAM:
        SCALE_VOLUME(Vol, mVolMultiplier)
        if (mLastVolume >= 0 && static_cast<unsigned int>(Vol - mLastVolume + 4) <= 8) {
            return;
        }
        mLastVolume = Vol;
        if (requested == -1) {
            mStream->Purge();
        } else {
            mStream->SetBaseVolume(Vol);
        }
        return;
    default:
        return;
    }
}

// Starts fading the sound out over a quarter of a second; the target -1 stops it at the end.
void cBankMonitorInstance::StopSound()
{
    if (mFading) {
        return;
    }
    mActive = false;
    mFading = 1;
    switch (mMonitorType) {
    case MONITOR_BANK:
        SNDSYS_entercritical();
        SNDautovol(mHandle, 25, -1);
        SNDSYS_leavecritical();
        break;
    case MONITOR_MIDI:
        SNDSYS_entercritical();
        SNDseqautovol(mHandle, 25, -1);
        SNDSYS_leavecritical();
        break;
    }
}

// Starts the instance's bank sound or MIDI sequence again, silent, with its own volume control.
void cBankMonitorInstance::RestartSound(cBankMonitor* monitor)
{
    mActive = true;
    switch (mMonitorType) {
    case MONITOR_BANK:
        monitor->OPTS_Open();
        monitor->OPTS_VolControl(mVolControl);
        monitor->OPTS_Vol(0);
        SNDSYS_entercritical();
        mHandle = SNDBANK_play(mRestartBank, mRestartPatch, monitor->OPTS_Current());
        SNDSYS_leavecritical();
        monitor->OPTS_Close();
        break;
    case MONITOR_MIDI:
        monitor->OPTS_Open();
        monitor->OPTS_VolControl(mVolControl);
        monitor->OPTS_Vol(0);
        SNDSYS_entercritical();
        mHandle = SNDMIDI_play(monitor->OPTS_Current(), mRestartData, mRestartPatch, -1);
        SNDSYS_leavecritical();
        monitor->OPTS_Close();
        break;
    case MONITOR_STREAM: // streams are not restarted
        break;
    }
}

// Stops the sound when the listener is beyond its radius and restarts it when back inside; a zero radius
// means no limit. Returns whether the sound is active.
bool cBankMonitorInstance::CheckActive(cBankMonitor* monitor, float dist)
{
    if (mRadius == 0.0f) {
        return true;
    }
    if (mActive) {
        if (dist > mRadius) {
            StopSound();
            return false;
        }
        return true;
    }
    if (dist < mRadius) {
        RestartSound(monitor);
        return true;
    }
    return false;
}

// Repositions a playing sound and updates its pitch and volume; frees the slot once a faded sound is done.
void cBankMonitorInstance::Update3D(cBankMonitor* monitor, float delta)
{
    if (mMonitorType == MONITOR_NONE) {
        return;
    }
    int vol = 0;
    if (mMonitorType == MONITOR_STREAM) {
        SNDREQUESTSTATUS status;
        SNDSYS_entercritical();
        int result = SNDSTRM_requeststatus(mHandle, &status);
        SNDSYS_leavecritical();
        if (result <= 0 && status.state != REQUESTSTATE_PLAYING) {
            return;
        }
    }
    if (monitor->mPositionalEnable && mPosition) {
        SNDPLAYOPTS opts;
        float dist = EA::Math::fSqrt(monitor->Calc3DPos(this, &opts));
        if (mExternalVol || CheckActive(monitor, dist)) {
            float pitch;
            if (mLastDist != -1.0f && monitor->mDopplerEnable) {
                pitch = Doppler(mLastDist - dist, delta);
            } else {
                pitch = 1.0f;
            }
            PosUpdate(opts.azimuth, opts.elevation);
            PitchUpdate(static_cast<int>(pitch * 4096.0f));
            if (mExternalVol) {
                vol = mBaseVol;
            } else {
                if (mVanish == 0.0f) {
                    vol = Dist2Vol(mBaseVol, dist, 30.0f);
                } else {
                    vol = Dist2Vol(mBaseVol, dist, mVanish);
                }
            }
        }
        vol = ps2_max(ps2_min(vol, 127), 0);
        mLastDist = dist;
    } else {
        vol = mBaseVol;
    }
    if (!mFading) {
        if (mVolControl) {
            vol = static_cast<int>(vol * *mVolControl);
        }
        VolUpdate(vol);
    } else if (DonePlaying()) {
        mHandle = -1;
        mFading = 0;
        mActive = false;
    }
}

void cBankMonitorInstance::Pause()
{
    if (IsFree() || mFading) {
        return;
    }
    PitchUpdate(0);
    VolUpdate(0);
    if (mMonitorType == MONITOR_MIDI) {
        SNDseqpause(mHandle);
    }
}

void cBankMonitorInstance::Resume()
{
    if (IsFree()) {
        return;
    }
    PitchUpdate(SOUND_PITCH_NORMAL);
    if (mMonitorType == MONITOR_MIDI) {
        SNDseqresume(mHandle);
    }
}

// Fades to a volume (0 to 127) over time (100 library ticks per second); volume -1 fades the sound out.
// Nothing happens once it is fading out.
void cBankMonitorInstance::Fade(float time, int volume, bool stopAtEnd)
{
    if (stopAtEnd) {
        mCloseStateLocked = true;
        mCloseOnEnd = true;
    }
    if (mFading) {
        return;
    }
    if (volume == -1) {
        mFading = 1;
    } else {
        volume = ps2_max(ps2_min(volume, 127), 0);
    }
    switch (mMonitorType) {
    case MONITOR_BANK:
        SNDSYS_entercritical();
        if (time != 0.0f) {
            SNDautovol(mHandle, static_cast<int>(time * 100.0f), volume);
        } else {
            SNDvol(mHandle, volume);
        }
        SNDSYS_leavecritical();
        break;
    case MONITOR_MIDI:
        SNDSYS_entercritical();
        if (time != 0.0f) {
            SNDseqautovol(mHandle, static_cast<int>(time * 100.0f), volume);
        } else {
            SNDseqvol(mHandle, volume);
        }
        SNDSYS_leavecritical();
        break;
    case MONITOR_STREAM:
        if (mFading) {
            mStream->Purge();
        } else {
            mStream->SetBaseVolume(volume);
        }
        break;
    }
}

cBankMonitor::cBankMonitor(eSOUNDDEF_MODE audioMode)
    : cMonitor(audioMode)
{
    mReEntry = 0;
    mDopplerEnable = true;
    mPositionalEnable = true;
    mBankMonitorInstance = new cBankMonitorInstance[NUM_BANK_MONITORS];
}

cBankMonitor::~cBankMonitor()
{
    delete[] mBankMonitorInstance;
}

// The index of the free instance with this number, counting from 1, or -1.
int cBankMonitor::FindFreeInstance(int SkipCount)
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        if (mBankMonitorInstance[i].IsFree() && --SkipCount == 0) {
            return i;
        }
    }
    return -1;
}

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
        instance->SetExternalVol(OPTS_GetExternalVol());
        instance->SetCloseOnEnd(OPTS_GetCloseOnEnd());
        instance->SetVolMultiplier(-1.0f);
        if (OPTS_GetPos()) {
            instance->SetLastDistance(this);
        }
        instance->SetActive(Handle >= 0);
    } else {
        bxLogPrint("************* WARNING: Out of BankMonitor instances\n");
        switch (Type) {
        case MONITOR_BANK:
            SNDstop(Handle);
            break;
        case MONITOR_MIDI:
            SNDseqstop(Handle);
            break;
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

void cBankMonitor::BANKMONITOR_FadeOut(int handle, float fadeTime, eMonitorType type)
{
    cBankMonitorInstance* instance = BANKMONITOR_GetHandle(handle, type);
    if (instance) {
        instance->Fade(fadeTime, -1, false);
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

// The instance playing this handle, or 0.
cBankMonitorInstance* cBankMonitor::BANKMONITOR_GetHandle(int handle, eMonitorType type)
{
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        if (!mBankMonitorInstance[i].IsFree() && mBankMonitorInstance[i].mMonitorType == type &&
            mBankMonitorInstance[i].mHandle == handle) {
            return &mBankMonitorInstance[i];
        }
    }
    return 0;
}

// A zero fade time stops the sound at once.
void cBankMonitor::BANKMONITOR_StopHandle(int handle, float fadeTime, eMonitorType type)
{
    cBankMonitorInstance* instance = BANKMONITOR_GetHandle(handle, type);
    if (instance) {
        if (fadeTime != 0.0f) {
            instance->Fade(fadeTime, -1, true);
        } else {
            instance->Reset();
        }
    }
}

int cBankMonitor::BANKMONITOR_Active()
{
    int count = 0;
    for (int i = 0; i < NUM_BANK_MONITORS; i++) {
        if (!mBankMonitorInstance[i].IsFree() && mBankMonitorInstance[i].mActive) {
            count++;
        }
    }
    return count;
}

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

} // namespace ssx::online::tricky::sound
