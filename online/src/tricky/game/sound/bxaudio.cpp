// SSX Online's own; what is copied from SSX Tricky's decomp (sound/bxaudio.cpp, bankmonitor.cpp, banksys.cpp and
// crowdsys.cpp) says so.
#include "common.h"
#include "math/eamath.h"
#include "sound/bxaudio.h"

namespace ssx::online::tricky::game {

thread_local cBXAudio* cBXAudio::Playing = 0;

// sound/bxaudio.cpp's.
static const float kRiderSoundRadius = 40.0f;
enum { SOUND_REPEAT_DELAY = 50 };

// Four points of a volume by a speed (kSoundCurves[kSoundCurve_Collision], interpolateSoundCurve).
struct tSoundCurve {
    int In[4];
    int Out[4];
};
static const tSoundCurve kCollisionCurve = { { 200, 400, 550, 800 }, { 33, 70, 100, 127 } };

static int interpolateSoundCurve(const tSoundCurve* points, int input)
{
    for (int i = 1; i < 4; i++) {
        if (input >= points->In[i - 1] && input < points->In[i]) {
            int range = points->In[i] - points->In[i - 1];
            int height = points->Out[i] - points->Out[i - 1];
            return points->Out[i - 1] + (input - points->In[i - 1]) * height / range;
        }
    }
    if (input < points->In[0]) {
        return points->Out[0];
    }
    return points->Out[3]; // the original has 0 for exactly the last point
}

static float dot3(const t3Vector& a, const t3Vector& b)
{
    return a.Vector.X * b.Vector.X + a.Vector.Y * b.Vector.Y + a.Vector.Z * b.Vector.Z;
}

// ---- sound/bankmonitor.cpp

// Volume at a distance: a squared fall-off that reaches 0 at vanish.
static int ExpScale(int Vol, float Dist, float Vanish)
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

// Pitch multiplier for a sound moving at delta / time, clamped to +-20 mph (894.08 cm/s).
static float Doppler(float delta, float time)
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

cBankMonitorInstance* cBXAudio::BANKMONITOR_GetHandle(int handle, int)
{
    std::map<int, cBankMonitorInstance>::iterator found = Sounds.find(handle);
    return found == Sounds.end() ? 0 : &found->second;
}

void cBXAudio::BANKMONITOR_StopHandle(int handle, float fadeTime, int)
{
    std::map<int, cBankMonitorInstance>::iterator found = Sounds.find(handle);
    if (found == Sounds.end()) {
        return;
    }
    if (found->second.mSound >= 0 && !found->second.mFading) {
        Library->SNDstop(found->second.mSound, fadeTime);
    }
    Sounds.erase(found);
}

// Update3D: where it is heard from and how loud. It starts here too, so that nothing is heard before its place is known.
bool cBXAudio::updateSound(cBankMonitorInstance& sound)
{
    if (sound.mStarted && sound.mCloseOnEnd && Library->SNDover(sound.mSound)) {
        return false;
    }
    if (sound.mFading) {
        return true;
    }
    int vol = sound.mBaseVol;
    int azimuth = 0;
    int pitch = 0x1000;
    const t4Vector* position = sound.mPosStatic ? &sound.mStaticPosition : sound.mPosition;
    if (position) {
        float dist = EA::Math::fSqrt(Calc3DPos(&sound, &azimuth));
        // CheckActive: out of its radius it goes for good, unless it is one that comes back.
        if (!sound.mExternalVol) {
            if (sound.mRadius != 0.0f && dist > sound.mRadius) {
                if (sound.mSound >= 0) {
                    Library->SNDstop(sound.mSound, 0.25f);
                }
                sound.mFading = true;
                return sound.mStarted;
            }
            vol = ExpScale(sound.mBaseVol, dist, sound.mVanish == 0.0f ? 30.0f : sound.mVanish);
        }
        if (sound.mLastDist != -1.0f) {
            pitch = static_cast<int>(Doppler(sound.mLastDist - dist, 1.0f / 60.0f) * 4096.0f);
        }
        sound.mLastDist = dist;
    }
    if (sound.mVolControl) {
        vol = static_cast<int>(vol * *sound.mVolControl);
    }
    vol = ps2_max(ps2_min(vol, 127), 0);
    if (!sound.mStarted) {
        sound.mStarted = true;
        sound.mSound = Library->SNDBANK_play(sound.mBank, sound.mPatch, vol, azimuth, pitch);
        return sound.mSound >= 0 || !sound.mCloseOnEnd;
    }
    if (sound.mSound >= 0) {
        Library->SNDset(sound.mSound, vol, azimuth, pitch);
    }
    return true;
}

// ---- sound/banksys.cpp

int cBXAudio::SFX_End()
{
    if (!Library->BANK_has(Opts.mBank, Opts.mPatch) && Opts.mCloseOnEnd) {
        return -1;
    }
    if (Opts.mPosition && Opts.mPosStatic) {
        Opts.mStaticPosition = *Opts.mPosition;
        Opts.mPosition = 0;
    } else {
        Opts.mPosStatic = false;
    }
    int handle = NextHandle++;
    Sounds[handle] = Opts;
    return handle;
}

// ---- sound/crowdsys.cpp

int cBXAudio::CROWD_Play(int sound)
{
    int slot = Crowd.AddSound(*this, sound);
    return slot >= 0 ? slot << 8 : slot;
}

void cBXAudio::CROWD_SetVolume(int handle, int volume)
{
    if (handle >= 0) {
        Crowd.SetSlotVolume(handle >> 8, volume);
    }
}

void cBXAudio::CROWD_Stop(int handle, float fadeTime)
{
    if (handle >= 0) {
        Crowd.StopSlot(handle >> 8, fadeTime);
    }
}

// Which of those who hear it is nearest to a place.
const tEar& cBXAudio::nearestEar(const t4Vector& at) const
{
    const tEar* nearest = &Ears[0];
    float best = 0.0f;
    for (const tEar& ear : Ears) {
        t3Vector to(at.Vector.X - ear.Position.Vector.X, at.Vector.Y - ear.Position.Vector.Y,
                    at.Vector.Z - ear.Position.Vector.Z);
        float distance = dot3(to, to);
        if (&ear == nearest || distance < best) {
            nearest = &ear;
            best = distance;
        }
    }
    return *nearest;
}

// ---- sound/bxaudio.cpp

float cBXAudio::Calc3DPos(const cBankMonitorInstance* instance, int* azimuth)
{
    const t4Vector& at = instance->mPosStatic ? instance->mStaticPosition : *instance->mPosition;
    const tEar& ear = nearestEar(at);
    t3Vector to(at.Vector.X - ear.Position.Vector.X, at.Vector.Y - ear.Position.Vector.Y,
                at.Vector.Z - ear.Position.Vector.Z);
    t3Vector pos(dot3(to, ear.Right), dot3(to, ear.Up), dot3(to, ear.Forward));
    pos.Vector.Z += -100.0f;
    pos.Vector.Y += 25.0f;
    pos *= 0.01f;
    *azimuth = static_cast<int>(atan2f(pos.Vector.X, pos.Vector.Z) * (32768.0f / EA::Math::kPi));
    return pos.Vector.X * pos.Vector.X + pos.Vector.Y * pos.Vector.Y + pos.Vector.Z * pos.Vector.Z;
}

int cBXAudio::SFX_Play2D(int Bank, int Patch)
{
    SFX_Begin(Bank, Patch);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    return SFX_End();
}

int cBXAudio::CameraInRange(const t4Vector& Pos, float Dist)
{
    float rangeSq = Dist * 100.0f;
    rangeSq *= rangeSq;
    const tEar& ear = nearestEar(Pos);
    t3Vector offset(ear.Position.Vector.X - Pos.Vector.X, ear.Position.Vector.Y - Pos.Vector.Y,
                    ear.Position.Vector.Z - Pos.Vector.Z);
    return dot3(offset, offset) < rangeSq ? 0 : -1;
}

int cBXAudio::PlayHistoryExists(int instance)
{
    for (const tPlayed& played : PlayHistory) {
        if (instance == played.Instance && (played.Handle == 0 || BANKMONITOR_GetHandle(played.Handle, MONITOR_BANK))) {
            return 1;
        }
    }
    return 0;
}

void cBXAudio::PlayHistoryUpdate()
{
    std::deque<tPlayed> before;
    before.swap(PlayHistory);
    for (const tPlayed& played : before) {
        if (played.Handle < 0) {
            continue;
        }
        if (played.Handle != 0 && !BANKMONITOR_GetHandle(played.Handle, MONITOR_BANK)) {
            continue;
        }
        if (mCounter < played.Time) {
            PlayHistory.push_back(played);
        } else if (played.Stop) {
            BANKMONITOR_StopHandle(played.Handle, 0.0f, MONITOR_BANK);
        }
    }
}

void cBXAudio::PlayHistoryAdd(int instance, int handle, int time, int stop)
{
    PlayHistory.push_back({ instance, handle, time, stop });
}

void cBXAudio::WorldSound(tInstanceRecord* inst, int sound)
{
    if (PlayHistoryExists(ps2_ptr_cast<int>(inst))) {
        return;
    }
    // One sound of Merqury City is heard equally loud from everywhere.
    if (sound == EverywhereSound) {
        int handle = SFX_Play2D(SOUND_BANK_TRACK, sound);
        PlayHistoryAdd(ps2_ptr_cast<int>(inst), handle, mCounter + SOUND_REPEAT_DELAY, 0);
        return;
    }
    t4Vector pos = inst->m_fmTransform.getOffset();
    SFX_Begin(SOUND_BANK_TRACK, sound);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Position(&pos);
    OPTS_StaticPos();
    // PORT: the courses let their fireworks (sound 82) off 50 to 200 m ahead, where the original's 30 m leaves them silent.
    OPTS_Radius(sound == 82 ? 250.0f : 30.0f, -1.0f);
    int handle = SFX_End();
    PlayHistoryAdd(ps2_ptr_cast<int>(inst), handle, mCounter + SOUND_REPEAT_DELAY, 0);
}

void cBXAudio::CollisionSound(const t4Vector& position, float speed, tInstanceRecord* inst)
{
    tInstanceAudio* audio = inst->Audio;
    if (audio == 0) {
        return;
    }
    if (CameraInRange(position, kRiderSoundRadius) < 0) {
        return;
    }
    if (!PlayHistoryExists(ps2_ptr_cast<int>(inst))) {
        int vol = interpolateSoundCurve(&kCollisionCurve, static_cast<int>(ps2_min(speed, 1000000.0f)));
        vol = ps2_max(ps2_min(vol, 127), 0);
        int handle = Triggers.HandleCollision(ps2_ptr_cast<int>(inst), inst->Audio->Data->CollisionTrigger, &position, vol);
        if (handle >= 0) {
            PlayHistoryAdd(ps2_ptr_cast<int>(inst), handle, mCounter + SOUND_REPEAT_DELAY, 0);
        }
    }
}

int cBXAudio::FindBank(const char* name)
{
    for (size_t i = 0; i < BankNames.size(); i++) {
        if (BankNames[i] == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// 1 once the bank is there. The game reads it from the disc meanwhile; here it is there at the next step.
int cBXAudio::LoadAmbienceBank(int index)
{
    if (index < 0 || static_cast<size_t>(index) >= BankNames.size()) {
        return -1;
    }
    if (LoadedBank == index) {
        return 1;
    }
    Library->BANK_load(SOUND_BANK_SWAP, BankNames[static_cast<size_t>(index)].c_str());
    LoadedBank = index;
    return -1;
}

// ---- Its own

void cBXAudio::reset()
{
    for (std::pair<const int, cBankMonitorInstance>& sound : Sounds) {
        if (sound.second.mSound >= 0) {
            Library->SNDstop(sound.second.mSound, 0.02f);
        }
    }
    Sounds.clear();
    PlayHistory.clear();
    for (cWorldTriggerInstance& trigger : Triggers.m_aWorldTriggerInstances) {
        trigger = cWorldTriggerInstance();
    }
    Triggers.ResetStates();
    Crowd = tCrowdInstance();
}

void cBXAudio::update(cWorldSound* world, const std::vector<tEar>& ears)
{
    Ears = ears;
    Ticks += 100.0f / 60.0f;
    mCounter += static_cast<int>(Ticks);
    Ticks -= static_cast<int>(Ticks);
    if (world) {
        for (size_t view = 0; view < Ears.size(); view++) { // cBoarder::updateWorldSounds
            world->TriggerWorldAudio(t4Vector(Ears[view].Position, 1.0f), static_cast<int>(view));
        }
    }
    Triggers.Update();
    Crowd.Update();
    PlayHistoryUpdate();
    for (std::map<int, cBankMonitorInstance>::iterator it = Sounds.begin(); it != Sounds.end();) {
        if (updateSound(it->second)) {
            ++it;
        } else {
            it = Sounds.erase(it);
        }
    }
}

} // namespace ssx::online::tricky::game
