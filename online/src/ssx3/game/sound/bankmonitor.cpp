// Copied from SSX 3 (the decomp's src/sound/bankmonitor.cpp).
#include "sound/ssxaudio.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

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

// Whether the sound has finished, asked of the library that plays this kind of sound.
bool cBankMonitorInstance::DonePlaying()
{
    switch (mMonitorType) {
    case MONITOR_BANK: {
        bool over = SoundWorld->Library->SNDover(mHandle) != 0;
        return over;
    }
    case MONITOR_MIDI: {
        int status = SNDseqstatus(mHandle);
        return status == 2 || status < 0;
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

float cBankMonitorInstance::DistSq(const t4Vector& a, const t4Vector& b)
{
    float x = a.x - b.x;
    float y = a.y - b.y;
    float z = a.z - b.z;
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
        result = (int)(scale * scale * Vol);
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
    return (speed + 8000.0f) * (1.0f / 8000.0f);
}

void cBankMonitorInstance::SetBank(int Bank, int Patch)
{
    mRestartBank = Bank;
    mRestartPatch = Patch;
}

void cBankMonitorInstance::SetMIDI(const char* song, int bank)
{
    mRestartSong = song;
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
        SoundWorld->Library->SND3dpos(mHandle, azimuth, elevation);
        break;
    case MONITOR_MIDI:
        SNDMIDI_azimuth(mHandle, azimuth);
        break;
    }
}

// Sets the pitch, skipping changes smaller than 256.
void cBankMonitorInstance::PitchUpdate(int Pitch)
{
    Pitch = ps2_max((ps2_min(Pitch, 0x3FFF)), 0);
    int delta = Pitch - mLastPitch;
    if (delta > -256 && delta < 256) {
        return;
    }
    mLastPitch = Pitch;
    switch (mMonitorType) {
    case MONITOR_BANK:
        SoundWorld->Library->SNDpitchmult(mHandle, Pitch);
        break;
    case MONITOR_MIDI:
        SNDMIDI_pitchmult(mHandle, Pitch);
        break;
    }
}

// Applies the monitor's volume multiplier and sends the new volume when it moved by more than 4. A volume
// of -1 stops the sound instead.
void cBankMonitorInstance::VolUpdate(int Vol)
{
    int requested = Vol;
    switch (mMonitorType) {
    case MONITOR_BANK: // bank
        if (mVolMultiplier >= 0.0f) {
            Vol = static_cast<int>(mVolMultiplier * Vol);
        }
        Vol = Vol < 128 ? Vol : 127;
        Vol = Vol > -1 ? Vol : 0;
        if (mLastVolume >= 0 && static_cast<unsigned int>(Vol - mLastVolume + 4) <= 8) {
            return;
        }
        mLastVolume = Vol;
        if (requested == -1) {
            SoundWorld->Library->SNDstop(mHandle);
        } else {
            SoundWorld->Library->SNDvol(mHandle, Vol);
        }
        break;
    case MONITOR_MIDI: // MIDI sequence
        if (mVolMultiplier >= 0.0f) {
            Vol = static_cast<int>(mVolMultiplier * Vol);
        }
        Vol = Vol < 128 ? Vol : 127;
        Vol = Vol > -1 ? Vol : 0;
        if (mLastVolume >= 0 && static_cast<unsigned int>(Vol - mLastVolume + 4) <= 8) {
            return;
        }
        mLastVolume = Vol;
        if (requested == -1) {
            SNDseqstop(mHandle);
        } else {
            SNDseqvol(mHandle, Vol);
        }
        break;
    }
}

// Starts fading the sound out; a volume target of -1 stops it.
void cBankMonitorInstance::StopSound()
{
    if (mFading) {
        return;
    }
    mActive = false;
    mFading = 1;
    switch (mMonitorType) {
    case MONITOR_BANK: // bank
        SoundWorld->Library->SNDautovol(mHandle, 25, -1);
        break;
    case MONITOR_MIDI: // MIDI sequence
        SNDseqautovol(mHandle, 25, -1);
        break;
    }
}

// Starts the instance's bank sound or MIDI sequence again, silent, with its own volume control.
void cBankMonitorInstance::RestartSound(cBankMonitor* monitor)
{
    mActive = true;
    mFading = 0;
    switch (mMonitorType) {
    case MONITOR_BANK:
        monitor->OPTS_Open();
        monitor->OPTS_VolControl(mVolControl);
        monitor->OPTS_Vol(0);
        mHandle = SoundWorld->Library->SNDBANK_play(mRestartBank, mRestartPatch, monitor->OPTS_Current());
        monitor->OPTS_Close();
        break;
    case MONITOR_MIDI:
        monitor->OPTS_Open();
        monitor->OPTS_VolControl(mVolControl);
        monitor->OPTS_Vol(0);
        mHandle = SNDMIDI_play(monitor->OPTS_Current(), mRestartSong, mRestartPatch, -1);
        monitor->OPTS_Close();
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
        if (mMonitorType == MONITOR_BANK && !mCloseOnEnd && !mFading && DonePlaying()) {
            RestartSound(monitor);
            mLastVolume = -1;
            mLastPitch = 0x8000;
            mLastAzimuth = -30000;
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
                if (mMapToMaxVol != 127) {
                    vol = vol * 127 / mMapToMaxVol;
                    vol = ps2_max((ps2_min(vol, 127)), 0);
                }
            }
        }
        vol = ps2_max((ps2_min(vol, 127)), 0);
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
    if (!IsFree() && !mFading) {
        PitchUpdate(0);
        VolUpdate(0);
        if (mMonitorType == MONITOR_MIDI) {
            SNDseqpause(mHandle);
        }
    }
}

void cBankMonitorInstance::Resume()
{
    if (!IsFree()) {
        PitchUpdate(0x1000);
        if (mMonitorType == MONITOR_MIDI) {
            SNDseqresume(mHandle);
        }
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
        volume = ps2_max((ps2_min(volume, 127)), 0);
    }
    switch (mMonitorType) {
    case MONITOR_BANK:
        if (time != 0.0f) {
            SoundWorld->Library->SNDautovol(mHandle, static_cast<int>(time * 100.0f), volume);
        } else {
            SoundWorld->Library->SNDvol(mHandle, volume);
        }
        break;
    case MONITOR_MIDI:
        if (time != 0.0f) {
            SNDseqautovol(mHandle, static_cast<int>(time * 100.0f), volume);
        } else {
            SNDseqvol(mHandle, volume);
        }
        break;
    }
}

cBankMonitor::cBankMonitor()
{
    mReEntry = 0;
    mDopplerEnable = true;
    mPositionalEnable = true;
}

// The index of the which-th free instance (counting from 1), or -1.
int cBankMonitor::FindFreeInstance(int which)
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        if (mBankMonitorInstance[i].IsFree() && --which == 0) {
            return i;
        }
    }
    return -1;
}

cBankMonitorInstance* cBankMonitor::BANKMONITOR_Create(int handle, int vol, eMonitorType type)
{
    cBankMonitorInstance* instance = 0;
    mReEntry++;
    int index = FindFreeInstance(mReEntry);
    if (index < 0) {
        mBankMonitorInstance.emplace_back();
        index = static_cast<int>(mBankMonitorInstance.size()) - 1;
    }
    instance = &mBankMonitorInstance[index];
    instance->Reset();
    instance->SetType(type);
    instance->SetHandle(handle);
    instance->SetVolControl(OPTS_GetVolControl());
    instance->SetBaseVol(vol);
    instance->SetPosition(OPTS_GetPos());
    instance->SetCallback(OPTS_GetCallback());
    instance->SetPtr(OPTS_GetPtr());
    instance->SetViewport(OPTS_GetViewport());
    if (OPTS_GetStaticPos()) {
        instance->SetStatic();
    }
    instance->SetVanish(OPTS_GetVanish());
    instance->SetRadius(OPTS_GetRadius());
    instance->SetExternalVol(OPTS_GetExternalVol());
    instance->SetMapToMaxVol(OPTS_GetMapToMaxVol());
    instance->SetCloseOnEnd(OPTS_GetCloseOnEnd());
    instance->SetVolMultiplier(-1.0f);
    instance->SetTwoPlayerPan(OPTS_GetTwoPlayerPan());
    instance->SetTwoPlayerSide(OPTS_GetTwoPlayerSide());
    if (OPTS_GetPos()) {
        instance->SetLastDistance(this);
    }
    instance->SetActive(handle >= 0);
    mReEntry--;
    return instance;
}

void cBankMonitor::BANKMONITOR_Pause()
{
    mPaused = 1;
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        mBankMonitorInstance[i].Pause();
    }
}

// Resumes every instance and clears the pause flag.
void cBankMonitor::BANKMONITOR_Resume()
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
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

void cBankMonitor::BANKMONITOR_Destroy(int index)
{
    mBankMonitorInstance[index].Reset();
}

void cBankMonitor::BANKMONITOR_DestroyAll()
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        BANKMONITOR_Destroy(i);
    }
}

void cBankMonitor::BANKMONITOR_DestroyAll(tSndPlayCallback callback)
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        if (mBankMonitorInstance[i].Calls(callback)) {
            mBankMonitorInstance[i].Reset();
        }
    }
}

void cBankMonitor::BANKMONITOR_DestroyAllWithPtr(void* ptr)
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        if (mBankMonitorInstance[i].mPtr == ptr) {
            mBankMonitorInstance[i].Reset();
        }
    }
}

// The instance playing this handle, or 0.
cBankMonitorInstance* cBankMonitor::BANKMONITOR_GetHandle(int handle, eMonitorType type)
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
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

// A zero fade time stops the sounds at once.
void cBankMonitor::BANKMONITOR_StopBank(int bank, float fadeTime)
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        if (!mBankMonitorInstance[i].IsFree() && mBankMonitorInstance[i].mMonitorType == MONITOR_BANK
            && mBankMonitorInstance[i].mRestartBank == bank) {
            if (fadeTime != 0.0f) {
                mBankMonitorInstance[i].Fade(fadeTime, -1, true);
            } else {
                mBankMonitorInstance[i].Reset();
            }
        }
    }
}

int cBankMonitor::BANKMONITOR_Active()
{
    int count = 0;
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        if (!mBankMonitorInstance[i].IsFree() && mBankMonitorInstance[i].mActive) {
            count++;
        }
    }
    return count;
}

int cBankMonitor::BANKMONITOR_Used()
{
    int count = 0;
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        if (!mBankMonitorInstance[i].IsFree()) {
            count++;
        }
    }
    return count;
}

// Forgets every instance's last distance, so the Doppler shift doesn't jump on the new camera.
void cBankMonitor::BANKMONITOR_CameraChange()
{
    for (int i = 0; i < static_cast<int>(mBankMonitorInstance.size()); i++) {
        mBankMonitorInstance[i].InvalidateDoppler();
    }
}

// (sound/controller.cpp) Runs the instance's per-update callback, then positions the sound.
void cBankMonitorInstance::Update(cSSXAudio* controller, float delta)
{
    if (IsFree()) {
        return;
    }
    if (delta > 0.0f) {
        if (mCallback != 0) {
            controller->Call(mCallback, this, delta);
        }
        Update3D(controller, delta);
    }
}

} // namespace ssx::online::ssx3::game
