// The game's audio system (sound/ssxaudio.h, with its bases from controller.h and banksys.h), as far as races need it. The
// declarations are ours, the code in ssxSFX.cpp, ssxMusic.cpp, ssxAudio.cpp and banksys.cpp is the game's.
//
// ONLINE: there is one rider, the player's own; what riders and the DJ say, challenges, the front end and the mixes of
// the world painter aren't here yet. What tells it of a ride is ../../sounds.cpp.
#ifndef SOUND_SSXAUDIO_H
#define SOUND_SSXAUDIO_H

#include "fe/fesound.h"
#include "sound/bankmonitor.h"
#include "sound/musicsys.h"
#include "sound/crowdsys.h"
#include "sound/speechsys.h"

#include <deque>

namespace ssx::online::ssx3::game {

// The volume controls (PSP names).
enum eVolumeControl {
    keVolumeControl_All = -1,
    keVolumeControl_Master = 0,
    keVolumeControl_Music = 1,
    keVolumeControl_DJ = 2,
    keVolumeControl_PA = 3,
    keVolumeControl_Character = 4,
    keVolumeControl_SFX = 5,
    keVolumeControl_Board = 6,
    keVolumeControl_Collision = 7,
    keVolumeControl_Ambient = 8,
    keVolumeControl_ArcadeSFX = 9,
    keVolumeControl_ArcadeSpeech = 10,
    keVolumeControl_Num = 11,
};
struct tSoundVolume {
    float setVolume, curVolume, duckedVolume, appliedVolume;
};

// A curve of five points for scaling a sound by a 0-1 value (PSP name and layout).
struct AudioTable {
    float x[5];
    float y[5];
};
float TABLE_Scale(AudioTable* table, float value);
float TABLE_Scale(int table, float value);

// A queue (sound/asyncsys.h). ONLINE: that takes whatever comes.
class cCircBuffer {
public:
    int Used() const { return static_cast<int>(Values.size()); }
    void Fit(int) {}
    void Push(int value) { Values.push_back(value); }
    int Pop()
    {
        int value = Values.front();
        Values.pop_front();
        return value;
    }
    int Peek(int index) const { return Values[index]; }

private:
    std::deque<int> Values;
};

class FileParser;

int GetSpeakerBit(int identity, int flag);
int GetGruntIdentity(int identity); // whose grunts somebody has
int GetRiderSpeakerBit(cSoundRider* rider);

class cSSXAudio : public cBankMonitor, public cMusicSys {
public:
    cSSXAudio();
    ~cSSXAudio();

    // Everything the game's bases are asked for through these is in this one class.
    cSSXAudio* GetStreamSys() { return this; }
    cSSXAudio* GetMusicSys() { return this; }
    static int SndRand();
    void Call(eSoundCallback callback, cBankMonitorInstance* instance, float value);
    int Call(eSoundCallback callback, cMonitorInstance* instance);

    // ---- cBankSys and cController
    void SFX_Begin(int bank, int patch)
    {
        OPTS_Open();
        mBank[mInst] = bank;
        mPatch[mInst] = patch;
    }
    int SFX_End();
    void MenuSound(eMenuSoundType type);
    int SFX_Play2D(int bank, int patch);
    int Play2DCallback(cMonitorInstance* instance);
    int Play2DCallbackWithPitchMult(cMonitorInstance* instance);
    void BANKMONITOR_Update(float dt);
    void MONITOR_Update(); // a hundred times a second

    // ---- The race
    void Update(float elapsed); // each frame
    void BeginAllRiderSound();
    void ResetAudioVariables();
    void OnFinishEvent(cSoundRider* rider);
    void CountdownBeep(int count);
    void CountdownGateDrop();
    void GateDropSFX(); // ONLINE: its sounds alone
    void PauseAudio();
    void ResumeAudio();
    void PauseSFX();
    void ResumeSFX();
    cSoundRider* GetFocusRider(int view);
    cSoundRider* GetMusicRider(); // ONLINE: whom the music goes by: GetFocusRider(-1), or who is watched
    int GetClosestCamera(const t4Vector* position);
    int GetClosestCamera(const cSoundRider* rider);
    void PanPlayer(const cSoundRider* rider);
    int CameraInRange(const t4Vector& position, float range);
    // The course's own sounds' swap bank (sound/ssxSFX.cpp): 1 once the named bank is there.
    int LoadTriggerBank(char* name, int& bank);
    void SwapBankStopped(char*) {}
    char mUsedBank[0x40] = {};
    float Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts);
    int GetCharacterLevel(cSoundRider* rider);

    // ---- What the course's world painter asks for where the rider is
    void LoadMixes();
    float MixIntToFloat(int MixControl, int MixValue);
    void ChangeMixFinalAndStepValues(int MixControl, float MixValue, float time, bool ChangeStep);
    void MixVolume(int Parm);
    void UpdateMix();
    void ReactToWPMixEvent(int preset);
    void EnterMusicZone(int code, cSoundRider* rider);
    void ExitMusicZone(int code, cSoundRider* rider);
    bool ReleaseMusicZone(cSoundRider* rider);
    void ReactToWPMusicEvent(cSoundRider* rider, int type, int value);
    int mMusicZoneOwner = -1, mMusicZone = 0, mLastExitedMusicZone = 0;
    int mLastWPMusicType = -1, mLastWPMusicValue = -1;

    // ---- Volumes
    void InitSoundLevels(int state); // 0 for the front end, 1 for the mountain
    void SetCurrVolume(eVolumeControl control, float volume);
    float GetCurrSetVolume(eVolumeControl control);
    float GetCurrAppliedVolume(eVolumeControl control, int channel);
    float* GetCurrAppliedVolumePtr(eVolumeControl control, int channel);

    // ---- Music
    void UpdateMusic();
    void StartEventMusic(int unknown1);
    void PickRandomSong();
    int GetSongGroup();
    void UpdateMusicFadeIn();
    int ResetMusicLevel(cSoundRider* rider);
    void MUSIC_Event(int value);
    int MUSIC_EventIfChanged(int value);

    // ---- A rider's board
    int Surface(cSoundRider* rider);
    int GetBoardBank(int surface);
    void BeginWind();
    void EndWind();
    void BeginChatter(cSoundRider* rider);
    void BeginGlide(cSoundRider* rider, int surface);
    void BeginCarve(cSoundRider* rider, int surface);
    void BeginRiderSound(cSoundRider* rider);
    void StopAllRiderSounds();
    void HandleWind(cBankMonitorInstance* instance, float value);
    void HandleChatter(cBankMonitorInstance* instance, float value);
    void HandleGlide(cBankMonitorInstance* instance, float value);
    void HandleAIGlide(cBankMonitorInstance* instance, float value);
    void HandleCarve(cBankMonitorInstance* instance, float value);
    void HandleWipeoutSlide(cBankMonitorInstance* instance, float value);
    void HandleWipeoutTumble(cBankMonitorInstance* instance, float value);
    void ChatterProgram(cSoundRider* rider, int& vol, int& pitch);
    void GlideProgram(int surface, cSoundRider* rider, int& vol, int& pitch);
    void AIGlideProgram(int surface, cSoundRider* rider, int& vol, int& pitch);
    void CarveProgram(int surface, cSoundRider* rider, int& vol, int& pitch);
    int GetSurfaceProgramType(int surface, cSoundRider* rider);
    void HardGlideProgram(cSoundRider* rider, int& vol, int& pitch);
    void SoftGlideProgram(cSoundRider* rider, int& vol, int& pitch);
    void RailGlideProgram(cSoundRider* rider, int& vol, int& pitch);
    void AIHardGlideProgram(cSoundRider* rider, int& vol, int& pitch);
    void AISoftGlideProgram(cSoundRider* rider, int& vol, int& pitch);
    void AIRailGlideProgram(cSoundRider* rider, int& vol, int& pitch);
    void HardCarveProgram(cSoundRider* rider, int& vol, int& pitch);
    void SoftCarveProgram(cSoundRider* rider, int& vol, int& pitch);
    void RailCarveProgram(cSoundRider* rider, int& vol, int& pitch);

    // ---- What happens to a rider
    int PlayHistoryExists(int instance, int mesh);
    void PlayHistoryUpdate();
    void PlayHistoryAdd(int instance, int handle, int time, int unknown, int mesh);
    void SetRailSurface(int surface) { mRailType = surface; }
    void Lift(cSoundRider* rider);
    void Land(cSoundRider* rider, float speed);
    void Wipeout(cSoundRider* rider, float boost);
    void WipeoutHit(cSoundRider* rider);
    void WipeoutSlideStart(cSoundRider* wipeout);
    void WipeoutSlideEnd(cSoundRider* rider);
    void WipeoutTumbleStart(cSoundRider* control);
    void WipeoutTumbleEnd(cSoundRider* rider);
    void ResetWipeoutRecoverHit(cSoundRider* rider);
    void PlayWipeoutRecoverHit(cSoundRider* rider, float percent);
    void PlayWipeoutRecoverFull(cSoundRider* rider);
    void Punch(cSoundRider* rider); // ONLINE: thrown by or at them
    void RiderCollision(cSoundRider* rider, float together); // ONLINE: how fast both were, added up
    void KnockdownSFX(cSoundRider* rider);
    void WallCollision(cSoundRider* rider);
    void HandPlantSound(cSoundRider* rider);
    void PlayerResetEvent(cSoundRider* rider);
    void PlayAniTag(cSoundRider* rider, int tag);
    void BindingsOn(cSoundRider* rider);
    void BindingsOff(cSoundRider* rider);
    void UndoBindings(cSoundRider* rider);
    int GetGruntVol(cSoundRider* rider);
    int GetGruntBank(cSoundRider* rider);
    void PlayGrunt(cSoundRider* rider, int kind, int force);
    void PlayBumpGrunt(cSoundRider* rider, int local);

    // ---- Boost, points and ubers
    int TurboUseCheck(cMonitorInstance* instance);
    void TurboOn(cSoundRider* rider, bool on);
    void TurboOff(cSoundRider* rider);
    void TurboDeny(cSoundRider* rider);
    void BoostBar(cSoundRider* rider, float bar, float amount);
    void UpdateBoostBar();
    void Tweak(cSoundRider* rider);
    void PointsEvent(cSoundRider* rider, int points);
    void MaxPowerEvent(cSoundRider* rider);
    void LoseMaxPowerEvent(cSoundRider* rider);
    void UberRailDeny(cSoundRider* rider);
    void StartUberSpin(cSoundRider* rider);
    void EndUberSpin(cSoundRider* rider);
    void LandedUberTrick(cSoundRider* rider, int numUbers, int totalUbers);
    // An avalanche's rumble: one loop while any is going, as loud as the nearest are near and big.
    void Avalanche(bool start);
    void PlayThunder(float distance);
    int GetAvalancheVolume(tAvalancheNear* avalancheData);
    void HandleAvalanche(cBankMonitorInstance* Inst, float Time);

    void LiftWithAirTime(cSoundRider* rider); // the crowd waits for the landing of a long flight
    void UpdateLift();

    // ---- cSpeechSys (sound/speechsys.cpp), one of the audio's bases in the game: speech channels, which the speech
    // library (lib/spch) tells what to say, and the events that are waiting to be said.
    cSSXAudio* GetSpeechSys() { return this; }
    void SPEECH_Begin(); // the constructor's
    void SPEECH_End();   // the destructor's
    void SPEECH_Init();
    void SPEECH_Deinit();
    void SPEECH_CreateChannel(int index, int stream, const char* unknown1, float* unknown2, int unknown3, int unknown4);
    int SPEECH_FindBank(const void* unknown);
    void SPEECH_Update();
    int SPEECH_IsReady(int index);
    void SPEECH_LoadConfig(int index, const char* unknown);
    void SPEECH_SetUnknown8C4(int index, int value);
    void SPEECH_SetPriority(int index, int value);
    int SPEECH_IsPlaying(int index);
    void SPEECH_Purge(int index);
    int SPEECH_GetStreamHandle(int index);
    void SPEECH_Choose(int index);
    void SPEECH_ClearEntries();
    int SPEECH_PlayEntry(int channel, int id);
    void SPEECH_RemoveEntry(int channel, int value);
    void SPEECH_UpdateEntries();
    int SPEECH_AddEntry(int channel, int id, cSoundRider* unknown3, int unknown4, float unknown5, int unknown6, bool refresh);
    int PlayPositional(int stream, const char* name, int offset, t4Vector* position, int priority, void* ptr, float radius, int pan, int side);
    int GetSpeechVolumeIdentifier(int channel, char* name);
    float* UpdateSpeechVolume(int channel, int identifier, int unknown2);
    void UpdateQueuedSpeech();
    // cStreamSys's, for the one stream speech has: the library's (soundworld.h).
    void STREAM_Create(int, float* volume, int, int) { mStreamVolume = volume; }
    void STREAM_Destroy(int) {} // what is said ends with the library
    void STREAM_SetBigFile(int, const char*) {}
    int STREAM_Queue(int, int, const char* name, int offset, int azimuth) { return SoundWorld->Library->STREAM_queue(name, offset, mStreamVolume ? *mStreamVolume : 1.0f, azimuth); }
    int STREAM_Requests(int) { return SoundWorld->Library->STREAM_requests(); }
    bool STREAM_Playing(int) { return SoundWorld->Library->STREAM_playing(); }
    float STREAM_TimeRemaining(int) { return SoundWorld->Library->STREAM_timeremaining(); }
    void STREAM_Purge(int) { SoundWorld->Library->STREAM_purge(); }
    void STREAM_SetVolControl(int, float* volume) { mStreamVolume = volume; }
    int STREAM_GetCurrActiveSampleHandle(int) { return SoundWorld->Library->STREAM_current(); }

    // ---- What the announcers say (sound/ssxSpeech.cpp)
    int IsArcadeSpeechOn();
    int IsPASpeechOn();
    int GetSpeechLanguageMask();
    int GetLocationBit(int location, int unknown);
    int GetRiderSubjectBit(cSoundRider* rider);
    int GetSubjectBit(int identity, int flag);
    int GetRiderPlaceBit(cSoundRider* rider);
    void PlayPAVenueIntro();
    bool FinishPASpeech(cSoundRider* rider, bool flag, int viewPort);
    void PlayPAFinishLine(cSoundRider* rider);
    void PlayBoostSpeech(cSoundRider* rider, int value);
    void PlayFinishSpeech(cSoundRider* rider, int value);
    void PlayCheckpointSpeech(cSoundRider* rider, int value);
    void ArcadeUberSpeech(cSoundRider* rider, int value);
    void ArcadeIconSpeech(cSoundRider* rider, int value);
    void UpdateLandedUber();
    void LandedMonsterCombo(cSoundRider* rider);
    void PlayIconSound(int type, cSoundRider* rider, float multiplier);
    // What the DJ says, and what gets quieter while he does.
    int IsDJSpeechOn();
    int IsSpeechPlaying(int value);
    int IsDJTalking(); // ONLINE: or has more to say of what he began
    void PlayDJHubWeather();
    void PlayDJHubMtnHistory();
    void PlayDJHubCharStories();
    void PlayDJHubGoingOns();
    void PlayDJHubLocalStories();
    void PlayDJHubTerrainInfo(int location);
    void PlayDJEventIntro(int value);
    void PlayDJRadioBigIntro(int arg1, int arg2);
    void PlayDJRadioBigOutro();
    void PlayDJArtistIntro(int index);
    void PlayDJBanter();
    void StartGateDropSpeech();
    void ApplyDuck(int control, float level);
    void DuckVolume(unsigned int duck, float finalLevel, float time);
    void UpdateDuck();
    void DuckToStream(int stream, float duckTime, float duckScale);
    int StartRandomSong(int unknown);
    int TryStartRandomSong(cMonitorInstance* instance);
    int MusicRequestCallback(cMonitorInstance* instance);
    int DJIntroCallback(cMonitorInstance* instance);
    void ReactToRadioEvent(int value);
    int mPlayDJGateDrop = 0; // ONLINE: what StartGateDropSpeech has yet to say
    int mPlayDJArtistIntro = 0, mArtistIntroSEDValue = -1;
    int mPlayDJBanter = 0, mPlayDJZoneBanter = 0, mPlayDJEventIntro = 0, mDJEventIntroCode = 0, mPlayDJRadioBigOutro = 0;
    int mDJBanterPlayedMask = 0;
    int mMusicState = 18; // ONLINE: a ride starts on a course, with its song: the gates' own call for one (18) comes after a lodge
    int mRadioReady = 1; // Unknown6270: the last trigger was left
    bool mDucking = false, mStreamIsDucked = false, mDuckedStreamHasStarted = false;
    int mDuckStream = 3;
    unsigned int mCurDuck = 0;
    float mDuckCurValue = 1.0f, mDuckFinalValue = 1.0f, mDuckStep = 0.0f, mDuckScale = 1.0f;
    float mDuckLevel[keVolumeControl_Num] = {};
    // What riders say.
    int IsCharacterSpeechOn();
    int GetRiderRelationship(cSoundRider* rider, cSoundRider* other);
    int GetLocationPeak(int index);
    bool IsHubLocation(int location);
    bool IsBackcountryLocation(int location);
    void BigAirSpeech(cSoundRider* rider);
    void PlayReactionSpeech(cSoundRider* rider, int flag);
    void PlayWipeoutEndSpeech(cSoundRider* rider);
    void PositionChangeSpeech(cSoundRider* rider, cSoundRider* other);
    void PlayBumpSpeech(cSoundRider* attacker, cSoundRider* victim, int arg3, int knockdown);
    void PlayBoardPressWipeoutSpeech(cSoundRider* rider);
    void ChangePosition(cSoundRider* rider1, cSoundRider* rider2, cSoundRider* rider3, int unknown1, int unknown2);

    // ---- The course's things that sound (sound/ssxSFX.cpp). ONLINE: by their resource ids, where the ride says they are.
    // A thing's key in the play history, apart from the small numbers the game's other sounds use there.
    static int ThingKey(unsigned int id) { return static_cast<int>(id | 0x80000000u); }
    void WorldSound(unsigned int inst, const t4Vector& at, int sound);
    void AttachSound(unsigned int inst, const t4Vector& at, int sound, int mesh);
    void DetachSound(unsigned int inst, int soundId, int mesh);
    // UpdateAttachedSounds's part: the thing a sound is attached to moved.
    void MoveAttachedSound(unsigned int inst, const t4Vector& at, int sound)
    {
        for (tAttachSoundStruct& a : AttachedSounds) {
            if (a.used && a.inst == inst && a.patch == sound) {
                a.pos = at;
            }
        }
    }
    void CollisionSound(const cSoundRider* rider, unsigned int inst, int mesh, bool own);
    // The sections' banks (sound/ssxAudio.cpp), by the bank's resource id.
    void AttachAudioBank(unsigned int id);
    void UnAttachAudioBank(unsigned int id);
    void UpdateTrackBanks();
    void StartTone();
    void UpdateTone();
    void StopTone(float fadeTime);
    struct tAttachSoundStruct {
        bool used = false;
        unsigned int inst = 0;
        int mesh = 0;
        t4Vector pos;
        int patch = 0;
        int handle = -1;
    };
    // ONLINE: as many as it takes (the game has 30). A deque, as the monitors keep where each one is.
    std::deque<tAttachSoundStruct> AttachedSounds;
    int mTrackBankLoaded[2] = {};
    int mTrackBankLoadedSection[2] = {-1, -1};
    int mLastPatchSection = -1; // ONLINE: the section the first rider was last on (mLastPatchRID's)
    int mToneHandle = -1;
    int mPlayingTone = 0;
    int Unknown62A8 = -1; // a DJ cue that plays (sound/ssxMusic.cpp), which keeps the course's things quiet: not copied

    // ---- cCrowdSys (sound/crowdsys.cpp): the crowds' loops where the course's crowds are, and how they react.
    int GetCrowdTrickLevel(int view, int* pitch, int* volume);
    void CROWD_Init(const char* configName, const char* level, int numInstances, int bank);
    void CROWD_ReadSection(FileParser& file);
    void CROWD_Free();
    void CROWD_StopAll();
    void UpdateSwellCallback(cBankMonitorInstance* monitor, float delta);
    tCrowdLevelData* CROWD_GetData(eCrowdIntensity intensity) { return &CrowdData[intensity]; }
    void CROWD_Update();
    void CROWD_Open();
    int CROWD_Play(int unknown);
    tCrowdInstance* CrowdOf(int view); // ONLINE
    void CROWD_SplitHandle(int handle, int* instance, int* slot);
    void CROWD_Stop(int handle, float fadeTime);
    void CROWD_SetVolume(int handle, int value);
    void CROWD_PlayTrick(int intensity, int instance);
    void CROWD_PlayFall(int intensity, int instance);
    void CROWD_StartAnticipate(int instance);
    void CROWD_StopAnticipate(int instance);
    int GetInstanceIntensity(int instance);
    void MIDI_Open(int bank, char* data);
    int MIDI_Play();
    struct tMidiBankEntry {
        int bank;
        char* data;
    } mMidiBanks[4] = {}; // cMidiSys's MIDIBANKS: one for each level of play options (cSndPlayOpts::mCurrent)
    void clearData()
    {
        for (int i = 0; i < 3; i++) {
            CrowdData[i].mAttack = 0.0f;
            CrowdData[i].mDecay = 0.0f;
            CrowdData[i].mMaxBend = 0.0f;
            CrowdData[i].mAnticipate.Purge();
            CrowdData[i].mFall.Purge();
            CrowdData[i].mTrick.Purge();
        }
    }

    int mBank[4] = {}, mPatch[4] = {};
    int Unknown5734 = 0;
    float mWindVolume = 0.0f;
    bool mWindPlaying = false;
    cCircBuffer mPlayHistory;
    int mRailType = 0;
    float mLastCarveEdging[PORT_MAX_RIDERS] = {};
    float mLastGlide[PORT_MAX_RIDERS] = {};
    int mTurboHandle = -1, mTurboRef = 0;
    int mPointsLastValue = 0, mPointsEventHandle = -1;
    int mCharLiftHandle = -1;
    int mUberSpinHandle = -1;
    int mAvalancheInstanceCount = 0, mpAvalancheRiderIndex = 0, mAvalancheLoopHandle = -1, mThunderHandle = -1;
    int mAvalancheHitHandles[3] = { -1, -1, -1 };
    float mCurTrickPower[kMostViews] = {};
    int mNumInstances = 0;
    tCrowdInstance* mpCrowdInstances = 0;
    tCrowdLevelData CrowdData[3];
    tAvalancheNear mAvalancheData;
    int mBoostBarPreviousValue[kMostViews] = {};
    unsigned short mBoostBarPitchMult[kMostViews] = { 0x1000, 0x1000, 0x1000, 0x1000 };
    int mUberSecPreviousValue[kMostViews] = {};
    float mLastWipeoutRecoverPercent[kMostViews] = {};
    float Unknown60A0 = 0.0f;
    float Unknown6244 = 0.0f, Unknown6248 = 0.0f, Unknown624C = 0.0f;
    int Unknown627C = 1;
    int Unknown6288 = 0, Unknown628C = 0;
    int Unknown62A4 = -1; // the last song
    int gLongJumpPredicted = 0, gLongJumpActive = 0;
    bool mSFXPaused = false, mAudioPaused = false;
    tSoundVolume mSoundVolume[keVolumeControl_Num] = {};
    // The mixes (data/config/mix.inf), levels from 0 to 100 and -1 to leave one alone.
    struct tAudioMix {
        int musicLevel, djLevel, paLevel, characterLevel, boardLevel, collisionLevel, ambientLevel, arcadeSFXLevel, arcadeSpeechLevel;
        float time; // seconds
    };
    tAudioMix mAudioMixes[25] = {};
    int mNumAudioMixes = 0, mLastMix = 0;
    bool mMixing = false;
    float mMixLevel[keVolumeControl_Num] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    float mMixFinalValue[keVolumeControl_Num] = {}, mMixStep[keVolumeControl_Num] = {};
    float mCharacterAppliedVolume[10] = {};
    // cSpeechSys's
    cSpeechInstance** mSpeechInstance = 0;
    void* mBankMem = 0;
    void (*mQueueSpeechCallback)(int) = 0;
    int mCallbackIndex = -1;
    tSpeechEntry mEntries[10] = {};
    char mBigFiles[5][20] = {};
    float* mStreamVolume = 0; // cStreamSys's volume control
    float Unknown5730 = 0.0f; // the DJ's in the front end
    int mSpeechVolumeID = 4;      // what the speech that plays is (GetSpeechVolumeIdentifier)
    int mLastUberView = 0, mLastUberState = 0;
};

} // namespace ssx::online::ssx3::game

#endif /* SOUND_SSXAUDIO_H */
