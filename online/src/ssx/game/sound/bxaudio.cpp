// SSX Online's own; what is copied from SSX (2000)'s decomp (sound/bxaudio.cpp, bankmonitor.cpp, banksys.cpp, soundcurve.cpp
// and ai/boardersound.cpp) says so.
#include "common.h"
#include "sound/bxaudio.h"

#include <algorithm>
#include <math.h>
#include <utility>

namespace ssx::online::ssx1::game {

thread_local cBXAudio* cBXAudio::Playing = 0;

// sound/bxaudio.cpp's.
enum { kNamedBank_Test = 0x80, kNamedBank_First = 0x84 };
enum { kSoundRepeatDelay = 50 };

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

// Pitch multiplier for a sound moving at delta / time, against the speed of sound (331 m/s). Tricky's clamps
// the speed; this game's does not.
static float Doppler(float Delta, float Time)
{
    return (Delta / Time + 331.0f) / 331.0f;
}

cBankMonitorInstance* cBXAudio::BANKMONITOR_GetHandle(int handle)
{
    std::map<int, cBankMonitorInstance>::iterator found = Sounds.find(handle);
    return found == Sounds.end() ? 0 : &found->second;
}

void cBXAudio::BANKMONITOR_StopHandle(int handle)
{
    std::map<int, cBankMonitorInstance>::iterator found = Sounds.find(handle);
    if (found == Sounds.end()) {
        return;
    }
    if (found->second.mSound >= 0 && !found->second.mFading) {
        Library->SNDstop(found->second.mSound, 0.25f); // StopSound
    }
    Sounds.erase(found);
}

// Fade with a level of -1: the sound is out of anybody's hands then.
void cBXAudio::BANKMONITOR_FadeOut(int handle, float fadeTime)
{
    std::map<int, cBankMonitorInstance>::iterator found = Sounds.find(handle);
    if (found == Sounds.end()) {
        return;
    }
    if (found->second.mSound >= 0) {
        Library->SNDstop(found->second.mSound, fadeTime);
    }
    Sounds.erase(found);
}

// Update3D: where it is heard from and how loud. It starts here too, so that nothing is heard before its place is known.
bool cBXAudio::updateSound(cBankMonitorInstance& sound)
{
    // IsFree: one with a radius comes back, so it isn't over until somebody stops it.
    if (sound.mStarted && sound.mRadius == 0.0f && Library->SNDover(sound.mSound)) {
        return false;
    }
    int vol = sound.mBaseVol;
    int azimuth = 0;
    int pitch = 0x1000;
    if (sound.mPlaced) {
        float dist = sqrtf(Calc3DPos(&sound, &azimuth));
        // CheckActive
        if (sound.mRadius != 0.0f) {
            if (sound.mActive && dist > sound.mRadius) {
                if (sound.mSound >= 0) {
                    Library->SNDstop(sound.mSound, 0.25f);
                }
                sound.mSound = -1;
                sound.mActive = false;
            } else if (!sound.mActive && dist < sound.mRadius) {
                sound.mActive = true;
                sound.mStarted = false;
            }
            if (!sound.mActive) {
                sound.mStarted = true;
                return true;
            }
        }
        vol = ExpScale(sound.mBaseVol, dist, sound.mVanish == 0.0f ? 50.0f : sound.mVanish);
        if (sound.mLastDist != -1.0f) {
            float times = Doppler(sound.mLastDist - dist, 1.0f / 60.0f) * 4096.0f;
            pitch = times < 1.0f ? 1 : times > 16383.0f ? 16383 : static_cast<int>(times); // PitchUpdate
        }
        sound.mLastDist = dist;
    }
    // VolUpdate
    vol = vol < 0 ? 0 : vol > 127 ? 127 : vol;
    vol = static_cast<int>(SfxVolumeScale * vol);
    if (!sound.mStarted) {
        sound.mStarted = true;
        sound.mSound = Library->SNDBANK_play(sound.mBank, sound.mPatch, vol, azimuth, pitch);
        return sound.mSound >= 0;
    }
    if (sound.mSound >= 0) {
        Library->SNDset(sound.mSound, vol, azimuth, pitch);
    }
    return true;
}

// ---- sound/banksys.cpp

int cBXAudio::SFX_End()
{
    if (!Library->BANK_has(Opts.mBank, Opts.mPatch)) {
        return -1;
    }
    int handle = NextHandle++;
    Sounds[handle] = Opts;
    return handle;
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
    const t4Vector& at = instance->mPosition;
    const tEar& ear = nearestEar(at);
    t3Vector to(at.Vector.X - ear.Position.Vector.X, at.Vector.Y - ear.Position.Vector.Y,
                at.Vector.Z - ear.Position.Vector.Z);
    t3Vector pos(dot3(to, ear.Right), dot3(to, ear.Up), dot3(to, ear.Forward));
    pos.Vector.Z += -100.0f;
    pos.Vector.Y += 25.0f;
    pos *= 0.01f;
    *azimuth = static_cast<int>(atan2f(pos.Vector.X, pos.Vector.Z) * (32768.0f / 3.1415927f));
    return pos.Vector.X * pos.Vector.X + pos.Vector.Y * pos.Vector.Y + pos.Vector.Z * pos.Vector.Z;
}

int cBXAudio::CameraInRange(const t4Vector& Pos, float Dist)
{
    float rangeSq = Dist * 100.0f;
    rangeSq *= rangeSq;
    const tEar& ear = nearestEar(Pos);
    t3Vector offset(ear.Position.Vector.X - Pos.Vector.X, ear.Position.Vector.Y - Pos.Vector.Y,
                    ear.Position.Vector.Z - Pos.Vector.Z);
    return dot3(offset, offset) < rangeSq;
}

int cBXAudio::PlayHistoryExists(int instance)
{
    for (const tPlayed& played : PlayHistory) {
        if (instance == played.Instance && (played.Handle == 0 || BANKMONITOR_GetHandle(played.Handle))) {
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
        if (played.Handle != 0 && !BANKMONITOR_GetHandle(played.Handle)) {
            continue;
        }
        if (mCounter < played.Time) {
            PlayHistory.push_back(played);
        } else if (played.Stop) {
            BANKMONITOR_StopHandle(played.Handle);
        }
    }
}

void cBXAudio::PlayHistoryAdd(int instance, int handle, int time, int stop)
{
    PlayHistory.push_back({ instance, handle, time, stop });
}

// Plays a sound of the track's bank where the instance stands, unless it has played it lately.
void cBXAudio::WorldSound(tInstanceRecord* inst, int sound)
{
    if (PlayHistoryExists(ps2_ptr_cast<int>(inst))) {
        return;
    }
    SFX_Begin(SOUND_BANK_TRACK, sound);
    OPTS_Position(inst->m_fmTransform.Rows[3]);
    OPTS_Vanish(100.0f);
    int handle = SFX_End();
    PlayHistoryAdd(ps2_ptr_cast<int>(inst), handle, mCounter + kSoundRepeatDelay, 0);
}

// A rider hits an instance that has a collision sound.
void cBXAudio::CollisionSound(const t4Vector& position, float speed, tInstanceRecord* inst)
{
    if (inst->CollisionSound < 0) {
        return;
    }
    if (!CameraInRange(position, 45.0f)) {
        return;
    }
    if (!PlayHistoryExists(ps2_ptr_cast<int>(inst))) {
        int vol = interpolateSoundCurve(&kCollisionCurve, speed < 1000000.0f ? static_cast<int>(speed) : 1000000);
        vol = vol < 0 ? 0 : vol > 127 ? 127 : vol;
        SFX_Begin(SOUND_BANK_TRACK, inst->CollisionSound % 1000);
        OPTS_Vol(vol);
        OPTS_Position(position);
        OPTS_Vanish(45.0f);
        if (inst->CollisionSound >= 2000) {
            OPTS_Radius(45.0f);
        }
        int handle = SFX_End();
        // A sound numbered from 1000 is kept for ten more seconds and stopped then.
        bool isShort = inst->CollisionSound < 1000;
        PlayHistoryAdd(ps2_ptr_cast<int>(inst), handle, !isShort ? mCounter + 1050 : mCounter + 50, !isShort);
    }
}

// Plays a sound box's sound, and returns its handle, or -1. The banks of the course's SWAP list are loaded the first
// time one is wanted. ONLINE: what the game reads from the disc meanwhile is there at the next step.
int cBXAudio::PlayEmitterSound(tSoundBox* emitter)
{
    int bank = emitter->Bank;
    if (bank >= kNamedBank_Test) {
        int index = bank - kNamedBank_First;
        bank = SOUND_BANK_SWAP;
        if (index < 0 || static_cast<size_t>(index) >= BankNames.size()) {
            return -1;
        }
        if (LoadedBank != index) {
            LoadedBank = index;
            Library->BANK_load(bank, BankNames[static_cast<size_t>(index)].c_str());
            return -1;
        }
    }
    SFX_Begin(bank, emitter->Patch);
    OPTS_Vol(emitter->SoundVolume);
    if (emitter->isPlaced()) {
        OPTS_Position(t4Vector(emitter->Volume.Centre[0], emitter->Volume.Centre[1], emitter->Volume.Centre[2], 1.0f));
        OPTS_Vanish(emitter->VanishDistance / 100.0f);
    }
    return SFX_End();
}

// ---- ai/boardersound.cpp

// For the first rider: starts the sounds of the sound boxes that the current view's camera is in. ONLINE: the cell is the
// camera's own, where the game takes the one it was in at the frame before.
// With several players it goes by all of their cameras.
void cBXAudio::startNearbyEmitters(const tEar& ear, float speed)
{
    const auto inside = [](const tSoundBox* box, const tEar& who) {
        const float at[3] = { who.Position.Vector.X, who.Position.Vector.Y, who.Position.Vector.Z };
        return isPointInVolume(&box->Volume, at);
    };
    const float position[3] = { ear.Position.Vector.X, ear.Position.Vector.Y, ear.Position.Vector.Z };
    const tSoundBoxCell* list = findBoxCell(&SoundBoxes, position);
    if (!list) {
        return;
    }
    for (int i = 0; i < list->Count; i++) {
        int item = SoundBoxes.Items[static_cast<size_t>(list->Items + i)];
        if (item < 0 || static_cast<size_t>(item) >= SoundBoxes.Boxes.size()) {
            continue;
        }
        tSoundBox* object = &SoundBoxes.Boxes[static_cast<size_t>(item)];
        if (isPointInVolume(&object->Volume, position)) {
            object->Flags |= kSoundBox_RiderInside;
            if (!(object->Flags & kSoundBox_Active)) {
                cActiveAudio node;
                node.setTarget(object);
                if (node.startTargetSound(object, speed)) {
                    Nodes.push_back(node);
                } else {
                    object->Flags &= ~kSoundBox_RiderInside;
                    node.releaseTarget();
                }
            }
        } else if (std::none_of(Ears.begin(), Ears.end(), [&](const tEar& who) { return inside(object, who); })) {
            object->Flags &= ~kSoundBox_RiderInside;
        }
    }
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
    Nodes.clear();
    for (tSoundBox& box : SoundBoxes.Boxes) {
        box.Flags = 0;
    }
    Heard = false;
}

void cBXAudio::update(const std::vector<tEar>& ears)
{
    const std::vector<tEar> before = std::exchange(Ears, ears);
    const bool moves = Heard && before.size() == ears.size();
    Heard = true;
    Ticks += 100.0f / 60.0f;
    mCounter += static_cast<int>(Ticks);
    Ticks -= static_cast<int>(Ticks);
    for (size_t i = 0; i < Ears.size(); i++) {
        t3Vector moved(Ears[i].Position.Vector.X - before[moves ? i : 0].Position.Vector.X,
                       Ears[i].Position.Vector.Y - before[moves ? i : 0].Position.Vector.Y,
                       Ears[i].Position.Vector.Z - before[moves ? i : 0].Position.Vector.Z);
        // The rider's: whoever is heard with is on them.
        startNearbyEmitters(Ears[i], moves ? sqrtf(dot3(moved, moved)) * 60.0f : 0.0f);
    }
    for (std::list<cActiveAudio>::iterator it = Nodes.begin(); it != Nodes.end();) {
        if (it->update()) {
            ++it;
        } else {
            it->releaseTarget();
            it = Nodes.erase(it);
        }
    }
    PlayHistoryUpdate();
    for (std::map<int, cBankMonitorInstance>::iterator it = Sounds.begin(); it != Sounds.end();) {
        if (updateSound(it->second)) {
            ++it;
        } else {
            it = Sounds.erase(it);
        }
    }
}

} // namespace ssx::online::ssx1::game
