// What the copied sound code of SSX Tricky's courses runs in here, in place of the game's cBXAudio and the chain of classes
// under it (sound/bxaudio, crowdsys, banksys, bankmonitor, sndplayopts): the same names and rules, for the sounds of the course
// alone, over a sound library that the engine gives it. This file and bxaudio.cpp are SSX Online's own; the methods that are
// the game's say so.
#ifndef SOUND_BXAUDIO_H
#define SOUND_BXAUDIO_H

#include "common.h"
#include "bx/bxutil.h"
#include "math/vector.h"
#include "object/instancerecord.h"
#include "sound/crowdsys.h"
#include "sound/icepick/worldsound.h"
#include "sound/icepick/worldtriggermanager.h"

#include <deque>
#include <map>
#include <string>
#include <vector>

namespace ssx::online::tricky::game {

// sound/bxaudio.h's, those that a course's things play from.
enum tSoundBank {
    SOUND_BANK_MAIN = 0,
    SOUND_BANK_TRACK = 2,
    SOUND_BANK_CROWD = 3,
    SOUND_BANK_SWAP = 6
};
enum eVolumeControl { keVolumeControl_SFX = 4 };
enum eMonitorType { MONITOR_NONE, MONITOR_BANK };

// The engine's side of it.
class cSoundLibrary {
public:
    virtual ~cSoundLibrary() {}
    // Loads the bank of a file, by the game's name of it, in place of what bank has.
    virtual bool BANK_load(int bank, const char* name) = 0;
    virtual bool BANK_has(int bank, int patch) = 0;
    // The handle, or -1. vol is 0 to 127, azimuth of a whole turn's 65536 from ahead to the right, pitch 4096 for its own.
    virtual int SNDBANK_play(int bank, int patch, int vol, int azimuth, int pitch) = 0;
    virtual bool SNDover(int handle) = 0;
    virtual void SNDset(int handle, int vol, int azimuth, int pitch) = 0;
    virtual void SNDstop(int handle, float seconds) = 0;
};

// Where the course is heard from.
struct tEar {
    t3Vector Position; // cm
    t3Vector Right;
    t3Vector Forward;
    t3Vector Up;
};

// cBankMonitorInstance: a sound, and what it goes by while it plays.
struct cBankMonitorInstance {
    int mBank = 0;
    int mPatch = 0;
    int mSound = -1; // the library's handle, -1 until it has played
    int mBaseVol = 127;
    float* mVolControl = 0;
    const t4Vector* mPosition = 0;
    t4Vector mStaticPosition;
    bool mPosStatic = false;
    float mRadius = 0.0f;
    float mVanish = 0.0f;
    float mLastDist = -1.0f;
    bool mExternalVol = false;
    bool mCloseOnEnd = true;
    bool mStarted = false;
    bool mFading = false;
};

class cBXAudio {
public:
    explicit cBXAudio(cSoundLibrary* library) : Library(library) {}

    // The one whose code runs on this thread now: the copied code finds it here. Set by tEnter only.
    static thread_local cBXAudio* Playing;
    struct tEnter {
        explicit tEnter(cBXAudio& audio) : Before(Playing) { Playing = &audio; }
        ~tEnter() { Playing = Before; }
        cBXAudio* Before;
    };

    // Silent, and as at the start of a race.
    void reset();
    // A step of the course's time, a 60th of a second, heard from there: one for each player here, in the same order.
    void update(cWorldSound* world, const std::vector<tEar>& ears);

    // The game's.
    void WorldSound(tInstanceRecord* inst, int sound);
    void CollisionSound(const t4Vector& position, float speed, tInstanceRecord* inst);
    int SFX_Play2D(int Bank, int Patch);
    int PlayHistoryExists(int instance);
    void PlayHistoryUpdate();
    void PlayHistoryAdd(int instance, int handle, int time, int stop);
    int CameraInRange(const t4Vector& Pos, float Dist);
    float Calc3DPos(const cBankMonitorInstance* instance, int* azimuth);

    // sound/sndplayopts and banksys, one level at a time.
    void SFX_Begin(int bank, int patch)
    {
        Opts = cBankMonitorInstance();
        Opts.mBank = bank;
        Opts.mPatch = patch;
    }
    int SFX_End();
    void OPTS_Vol(int vol) { Opts.mBaseVol = vol; }
    void OPTS_VolControl(float* control) { Opts.mVolControl = control; }
    void OPTS_Position(const t4Vector* position) { Opts.mPosition = position; }
    void OPTS_StaticPos() { Opts.mPosStatic = true; }
    void OPTS_Radius(float radius, float vanish)
    {
        Opts.mRadius = radius;
        Opts.mVanish = vanish < 0.0f ? radius : vanish;
    }
    void OPTS_ExternalVol(bool external) { Opts.mExternalVol = external; }
    void OPTS_CloseOnEnd(bool close) { Opts.mCloseOnEnd = close; }
    void OPTS_Viewport(int) {}
    const t4Vector* OPTS_GetPos() const { return Opts.mPosition; }
    int OPTS_GetVol() const { return Opts.mBaseVol; }
    int OPTS_GetViewport() const { return 0; }
    float* GetCurrAppliedVolumePtr(int) { return &SfxVolume; }
    cBankMonitorInstance* BANKMONITOR_GetHandle(int handle, int type);
    void BANKMONITOR_StopHandle(int handle, float fadeTime, int type);

    // sound/crowdsys: one crowd, for the one view.
    void CROWD_Open() { Opts = cBankMonitorInstance(); }
    int CROWD_Play(int sound);
    void CROWD_SetVolume(int handle, int volume);
    void CROWD_Stop(int handle, float fadeTime);

    // The banks of the course's surroundings, of which one is loaded at a time.
    int FindBank(const char* name);
    int LoadAmbienceBank(int index);
    int SndRand() { return static_cast<int>(Random.random() >> 1); }

    cSoundLibrary* Library;
    cWorldTriggerManager Triggers;
    tCrowdInstance Crowd;
    std::vector<std::string> BankNames;
    int EverywhereSound = -1; // of the course: one that is equally loud from everywhere
    float SfxVolume = 1.0f; // of the course (audio.inf)

private:
    struct tPlayed { // mPlayHistory
        int Instance;
        int Handle;
        int Time;
        int Stop;
    };
    bool updateSound(cBankMonitorInstance& sound); // false once it is over

    cBankMonitorInstance Opts;
    std::map<int, cBankMonitorInstance> Sounds; // by handle
    int NextHandle = 1;
    std::deque<tPlayed> PlayHistory;
    int LoadedBank = -1;
    int mCounter = 0; // hundredths of a second
    float Ticks = 0.0f;
    std::vector<tEar> Ears = std::vector<tEar>(1); // never none
    const tEar& nearestEar(const t4Vector& at) const;
    cRandom Random; // what is heard must not change what the course does (BXrandom)
};

#define gpBXAudio (cBXAudio::Playing)

} // namespace ssx::online::tricky::game

#endif /* SOUND_BXAUDIO_H */
