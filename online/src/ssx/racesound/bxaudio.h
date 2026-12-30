// Copied from SSX (2000)'s decomp (sound/bxaudio.h): changed only to run in SSX Online (// ONLINE:).
// This game's cBXAudio, written from sound/bxaudio (0x1F7420-0x2045F8). The SSX Tricky decomp's header
// (GlitcherOG/SSXTrickyDecomp, commit 14b0829) was the starting point: its class is a later one (0x7DE0 bytes on
// allocated tables; this one is 0xA4AA0 bytes with the tables inside), so nothing of its layout is kept. Names
// with an address are this game's addresses; the other names are Tricky's and SSX 3's, taken where this game's
// function does the same job (the arguments can differ).
#pragma once

#include "controller.h"

namespace ssx::online::ssx1::sound {
// Descriptive names: the sound banks. MAIN to SWAP are the words of data/config/banks.inf (TRACK is its "BANK").
enum tSoundBank {
    SOUND_BANK_FRONT_END = 0,
    SOUND_BANK_MAIN = 1,
    SOUND_BANK_TRACK = 2,
    SOUND_BANK_CROWD = 3,
    SOUND_BANK_SWAP = 4, // one of the course's ambience banks at a time
    SOUND_BANK_LOADING = SOUND_BANK_SWAP,
    SOUND_BANK_CHARACTER = 5, // the riders' voices in the menus, the lesson's rider in the lessons
    SOUND_BANK_MUSIC = 6, // the beats of the song
    SOUND_BANK_COUNT = 7
};

// Descriptive names: the streams, and the two speech channels, which play on the first and the last.
enum tSoundStream {
    SOUND_STREAM_NARRATOR = 0,
    SOUND_STREAM_AMBIENCE = 2,
    SOUND_STREAM_CHARACTER = 3,
    SOUND_STREAM_COUNT = 4
};
enum tSpeechChannel { SPEECH_NARRATOR = 0, SPEECH_CHARACTER = 1 };

// Descriptive names, after what plays them: the sounds of the main bank besides the board's (tBoardSound).
enum tRaceBankSound {
    kRaceSound_Chatter = 0x0,
    kRaceSound_TurboPress = 0x48, // the first of three, in the order of TurboHigh and on
    kRaceSound_PointsCount = 0x4D,
    kRaceSound_CountdownBeep = 0x4E,
    kRaceSound_WallHit = 0x51,
    kRaceSound_RiderHit = 0x52,
    kRaceSound_Punch = 0x5B,
    kRaceSound_TrickGoal = 0x5F,
    kRaceSound_BoostSectionFull = 0x69,
    kRaceSound_MaxPower = 0x6B, // the boost bar is full
    kRaceSound_TurboDeny = 0x6C,
    kRaceSound_TookLead = 0x6D,
    kRaceSound_FlipWindUp = 0x6E,
    kRaceSound_SpinWindUp = 0x6F,
    kRaceSound_Wind = 0x70,
    kRaceSound_TimeBonus = 0x71,
    kRaceSound_TimeBonus5 = 0x72, // from 5 seconds
    kRaceSound_TimeBonus10 = 0x73, // from 10 seconds
    kRaceSound_TrickBoost = 0x72,
    kRaceSound_SpeedBoost = 0x73,
    kRaceSound_Multiplier = 0x74,
    kRaceSound_Multiplier3 = 0x75, // from 3
    kRaceSound_Multiplier5 = 0x76, // from 5
    kRaceSound_TurboHigh = 0x78, // by how full the boost bar is
    kRaceSound_TurboMiddle = 0x79,
    kRaceSound_TurboLow = 0x7A,
    kRaceSound_Reset = 0x7B,
    kRaceSound_Menu = 0x7C,
    kRaceSound_ReplayPanelMove = 0x7D,
    kRaceSound_Pause = 0x7E,
    kRaceSound_ReplayCameraChange = 0x7F
};

// SSX 3's enum: what cBXAudio::Update has to do.
enum eUpdateState {
    DEFAULT_UPDATE = 0,
    FE_UPDATE = 1,
    MUSIC_UPDATE = 2, // until the ambience's first tracks are nearly over
    PREGAME_UPDATE = 3, // the announcer's introduction
    PRERACE_UPDATE = 4, // the same, while the riders are at the gate
    PRECOUNT_UPDATE = 5, // the ambience has got its last track
    INGAME_UPDATE = 6
};

// Descriptive names: the volume settings, by their items in the menus. The first item is the preset.
enum tVolumeSetting {
    kVolume_Preset = 1,
    kVolume_Master = 2,
    kVolume_Speech = 3,
    kVolume_SFX = 4,
    kVolume_Music = 5
};

// Descriptive names, after what each leaves on: the presets of SetPreset.
enum tSoundPreset {
    kSoundPreset_All = 0,
    kSoundPreset_NoSpeech = 1,
    kSoundPreset_NoMusic = 2,
    kSoundPreset_SFXOnly = 3,
    kSoundPreset_MusicOnly = 4,
    kSoundPreset_NoSound = 5,
    kSoundPreset_Count = 6
};

// Descriptive names (SSX Tricky's); only the values this game's code was seen to share.
enum tBoardSound {
    kBoardSound_PlayerLand = 1,
    kBoardSound_Lift = 2,
    kBoardSound_Carve = 3,
    kBoardSound_PlayerGlide = 4,
    kBoardSound_AILand = 5,
    kBoardSound_AIGlide = 6,
    kBoardSoundsPerSurface = 8,
};

class FileParser;

// An entry of the three tables at the end of cBXAudio (0x50 bytes, unnamed): a small program that sets a
// rider's sound volume and pitch. The layout is the one Tricky's has.
struct tBoardProg {
    tBoardProg() : Code(0), Stack(), CodePos(0), StackDepth(0), Value(0), Length(0) {}
    ~tBoardProg(); // 0x00204478
    void Free() { delete[] Code; Code = 0; Length = 0; }

    /* 0x00 */ unsigned char* Code; // the program's bytes ("BoardProg" is the allocation tag); descriptive name
    /* 0x04 */ int Stack[16]; // the stack of RunBoardProgram, which runs it; descriptive name
    /* 0x44 */ int CodePos; // the place in the program: its length once compiled; descriptive name
    /* 0x48 */ int StackDepth; // the stack's depth; descriptive name
    /* 0x4C */ int Value; // the value being worked on; descriptive name
    int Length; // ONLINE: of Code
};

// The raw surface code of the rail a rider is on.
typedef int tRailSurface;
enum { kRailSurfaceNone = -1 };

// The game's audio front end, on cController. Size 0xA4AA0 ("BXAudioSystem").
class cBXAudio : public cController {
public:
    int* getPresetAddress() { return &mPreset; } // descriptive name; for the option menu
    cBXAudio(int MaxBanks, int numStreams);
    ~cBXAudio();
    // Slot 2 of cSoundSys: the sound code's assertion handler, empty in this build.
    virtual void SndAssert(int passed, const char* test, const char* file, int line);
    virtual unsigned int SndRand(); // slot 3
    // Slots 6 to 10 (SSX 3's names): cBankMonitor's, cBankSys's, cMusicSys's, cSpeechSys's and cController's.
    virtual float Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts);
    virtual int SFX_Play2D(int Bank, int Patch);
    virtual int MusicBeatCallback(cMonitorInstance* cue);
    virtual int PlayPositional(int stream, const char* name, int offset, const t4vect* position);
    virtual void Update(float time);

    // The rider the sounds follow: in a replay the one the replay shows, else the first local one (SSX 3's
    // GetFocusRider(int viewport); this game's takes no view).
    cBoarder* GetFocusRider();
    void fadeOutMusic(); // gives the current song one second (cMusicSys::MUSIC_FadeOut)
    int isNarratorDone(); // whether stream 0 has no request
    void FrontEndPurge(); // stops the music and the speech and unloads banks 6, 5 and 0
    void BeginWind(); // starts the wind sound under mWindVolume (SSX 3's name)
    int Surface(cBoarder* rider); // the surface sound type of the ground the rider is on
    void SetAudioUpdateState(int value); // an eUpdateState (SSX 3's name); does what entering it needs
    // Whether some view's camera is within Dist (in metres) of Pos (Tricky's returns the view).
    int CameraInRange(const t4Vector& Pos, float Dist);
    // The same, with Pos below the camera.
    int InCameraView(const t4Vector& Pos, float Dist);
    int GetClosestCamera(t4vect* Pos); // which view's camera is nearest to Pos
    int GetClosestCamera(const cBoarder* rider);
    void BeginChatter(cBoarder* rider);
    void BeginGlide(cBoarder* rider, int surface);
    void BeginCarve(cBoarder* rider, int surface);
    void BeginAllRiderSound();
    void BeginRiderSound(cBoarder* rider);
    void StopAllRiderSounds();
    void LoadBoardPrograms(); // loads the board sound programs
    void InGamePurge();
    void RestartEvent();
    // The four volume settings, each kept between 0 and 1.
    void SetMasterVolume(float value);
    void SetMusicVolume(float value);
    void SetSpeechVolume(float value);
    void SetSFXVolume(float value);
    // Each setting a step of 1/11 up, then a step down.
    void IncMasterVolume();
    void IncMusicVolume();
    void IncSpeechVolume();
    void IncSFXVolume();
    void DecMasterVolume();
    void DecMusicVolume();
    void DecSpeechVolume();
    void DecSFXVolume();
    // Each plays one sound of bank 0 through slot 7.
    void PlayFrontEndSelect();
    void PlayFrontEndForward();
    void PlayFrontEndBack();
    void PlayCharacterMove();
    void PlayValueLimit();
    void PlayValueChange();
    void PlayListMove();
    float GetCurrSetVolume(int which); // one of the four settings, by the menu's number for it
    void PlayVolumeSample(int which);
    void PlayVolumeTick(int which);
    void StartPreraceAmbience();
    void EndPreraceAmbience();
    void StopAmbience();
    void StartMusic();
    void StartEvent();
    void StopCharacterSound();
    void PauseAudio();
    void PlayPauseSound();
    void ResumeAudio();
    // The history of sounds that shouldn't repeat yet, four values per entry in mPlayHistory (SSX 3's names).
    int PlayHistoryExists(int instance);
    void PlayHistoryUpdate();
    void PlayHistoryAdd(int instance, int handle, int time, int stop);
    void PlayHistoryTimeout(int instance);
    void func_001FDF10(int value); // sends the music its event 7 for 7; nothing calls it
    void func_001FDF58(int value); // sends the music an event from 1 to 7; nothing calls it
    void CountdownBeep();
    void GateOpens(); // ONLINE: where the course has no such sound
    // A sound for a rider at a world object (unnamed; object/railmannode calls it).
    void CollisionSound(cBoarder* rider); // ONLINE: the course's own sounds play the thing
    void FadeRiderSound(cBoarder* rider); // fades the rider's sound out
    void PlayTrickGoalSound(); // plays a sound three times, at 250, 500 and 750 ms
    void StartTurboUseCheck(cBoarder* rider); // starts the turbo check after 3 s
    int TurboUseCheck(cMonitorInstance* Inst);
    void TurboOff(cBoarder* rider);
    void ClearBankUse();
    // Monitor callbacks (SSX 3's names, in the order StopAllRiderSounds passes them).
    void HandleWind(cBankMonitorInstance* Inst, float Time);
    void HandleChatter(cBankMonitorInstance* Inst, float Time);
    void HandleGlide(cBankMonitorInstance* Inst, float Time);
    void HandleAIGlide(cBankMonitorInstance* Inst, float Time);
    void HandleCarve(cBankMonitorInstance* Inst, float Time);
    void UpdateJumpFade();
    // In sound/bxspeech.
    void SayEventStart();
    void SaySpeedBoost(cBoarder* rider);
    void SayTrickBoost(cBoarder* rider);
    void SayTurboUse(cBoarder* rider);
    void SayEventIntro();
    void PrevPreset(); // the previous of the six presets
    void NextPreset(); // the next of them
    void SetPreset(int mode); // applies a preset (SSX 3's SetPreset)
    int ReplayMode(); // whether a replay is playing back
    void allowTrickSpeech();
    void SetRailSurface(int value);
    // The copies of inline accessors at the file's end.
    int GetAudioUpdateState();
    int* GetPresetPtr();
    float* GetSFXVolumePtr();
    float* GetSpeechVolumePtr();
    float* GetMusicVolumePtr();
    float* GetMasterVolumePtr();
    float GetSFXVolume();
    float GetSpeechVolume();
    float GetMusicVolume();
    float GetMasterVolume();
    int GetPreset();
    void PlayMenuSelect();
    void PlayMenuMove();
    void PlayMenuBack();
    void PlayReplayPanelMove();
    void PlayReplayCameraChange();
    void func_001FDFA0(int value); // nothing calls it
    void PlayRiderPatch(cBoarder* rider, unsigned char sound);
    void RiderCollision(cBoarder* rider, cBoarder* other);
    void WallCollision(cBoarder* rider);
    void Punch(cBoarder* puncher, cBoarder* victim);
    void SayBumped(cBoarder* rider, float value); // in sound/bxspeech
    void SayCollision(cBoarder* rider); // in sound/bxspeech
    void PlayLiftSound(cBoarder* rider);
    void Land(cBoarder* rider);
    void PlayFlipWindUp(cBoarder* rider);
    void PlaySpinWindUp(cBoarder* rider);
    void Lift(cBoarder* rider);
    void PlayBoostSectionFull();
    void PlayReset();
    void PlayTrickLandedSound();
    void PlayFlipbookOpen();
    void TurboOn(cBoarder* rider, int flag);
    void TurboDeny(cBoarder* rider);
    void PlayTookLeadSound(cBoarder* rider);
    void PlayMultiplierSound(float value);
    void PlayTimeBonusSound(float value);
    void PlayPointsCount();
    void SayTurboDeny(); // in sound/bxspeech
    void SayHugeAir(cBoarder* rider); // in sound/bxspeech
    void FreeBoardPrograms(); // an inline (descriptive name)
    void OnAnimStarted(int category); // empty; the riders' animation passes the category of the animation it starts
    void Tweak(cBoarder* rider); // empty
    void func_00200AA8(int piece); // empty; the display passes the piece of its bar that lit
    void CheerFinish(cBoarder* rider); // empty
    void StartAmbience(int flag);
    void SayRoundIntro(); // in sound/bxspeech
    void SayTrackIntro(); // in sound/bxspeech
    void SayFrontEndLine(int list, int line); // in sound/bxspeech
    void SayCombo();
    void SayRepeatedTrick();
    void SayPunch(cBoarder* rider);
    void SayWipeout(cBoarder* rider);
    void SayTenSecondsLeft();
    void SayTimeUp();
    void SayTrick(const tTrickNameDef* trick, int points); // in sound/bxspeech: announces a trick
    void VoicesLoad(); // ONLINE: only what the riders say, for another game's race
    void AnnouncerLoad(const char* track); // ONLINE: after it, the announcers of a course too
    void VoicesDeInit();
    void InGameInit(); // starts a course's sound
    void SayRiderWipeout(cBoarder* rider);
    void SayRankingChange(cBoarder* rider, int previous, int ranking); // in sound/bxspeech, as the next five
    void SayCheckpoint();
    void SayResultsScreen();
    void SaySuccessfulTrick(cBoarder* rider);
    void SayPostWipeout(cBoarder* rider);
    void SayLessonLine(int line);
    void SayPathRemark(int kind); // in sound/speechintros

    // (cSpeechSys ends at 0x8B6C8; the class is aligned to 16 bytes.)
    /* 0x8B6D0 */ bool mAudioPaused; // set while the audio is paused
    /* 0x8B6D4 */ int mPreset; // one of six presets, 0 to 5, applied by SetPreset (SSX 3's mPreset)
    /* 0x8B6D8 */ float MasterVolume; // the four volume settings: all sound,
    /* 0x8B6DC */ float MusicVolume; // the music,
    /* 0x8B6E0 */ float SpeechVolume; // the speech
    /* 0x8B6E4 */ float SFXVolume; // and the sound effects
    /* 0x8B6E8 */ float BeatVolume; // the volume control of the music's beats
    /* 0x8B6EC */ float mWindVolume; // SSX 3's name
    /* 0x8B6F0 */ void* AmbienceMem; // freed by StopAmbience; descriptive name
    /* 0x8B6F4 */ int NumBankNames; // how many names BankNames holds
    /* 0x8B6F8 */ char BankNames[16][0x40];
    /* 0x8BAF8 */ int BankLoaded[16];
    /* 0x8BB38 */ int NumTrickNamesSaid; // since the last allowTrickSpeech; at most one is
    /* 0x8BB3C */ int MaySayTrickName; // cleared once the speech library has refused a trick's name; descriptive name
    /* 0x8BB40 */ int CharacterSoundHandle; // the last sound of the character bank; descriptive name
    /* 0x8BB44 */ int RiderSoundHandles[kMaxSoundRiders]; // ONLINE: for as many as race; // a handle per rider (-1 for none)
    /* 0x8BB5C */ cCircBuffer mPlayHistory; // 0x50 ints (SSX 3's name for the buffer Tricky has in this place)
    /* 0x8BB6C */ int mAudioUpdateState; // the update state (SSX 3's audio update state)
    /* 0x8BB70 */ int mTurboHandle; // the turbo's sound (SSX 3's name)
    /* 0x8BB74 */ int mTurboRef; // how many riders use their turbo (the name is in an assertion)
    /* 0xA4218 */ tRailSurface RailSurface; // the surface a rail sounds as (SSX 3's SetRailSurface sets it)
    /* 0xA421C */ int NextAmbienceTrack; // Untracked plays its sixteen in order; descriptive name
    int IntroWait = 0; // ONLINE: updates since "Go!" on Untracked, whose introduction comes after it; 0: none is to come
    /* 0xA4220 */ int MenuSoundHandle; // the pause menu's last sound; descriptive name
    /* 0xA4224 */ int CharacterMoveHandle; // the front end's last PlayCharacterMove; descriptive name
    // The programs of HandleGlide, HandleAIGlide and HandleCarve, one per surface type.
    /* 0xA4228 */ tBoardProg GlidePrograms[9]; // descriptive name
    /* 0xA44F8 */ tBoardProg AIGlidePrograms[9]; // descriptive name
    /* 0xA47C8 */ tBoardProg CarvePrograms[9]; // ends at 0xA4A98; descriptive name
};

// The sound system object, made by SSXAUDIO_Init.
extern cBXAudio* gpBXAudio;

void SSXAUDIO_Init();
void SSXAUDIO_DeInit();

inline void cBXAudio::FreeBoardPrograms()
{
    for (int i = 0; i < 9; i++) {
        GlidePrograms[i].Free();
        AIGlidePrograms[i].Free();
        CarvePrograms[i].Free();
    }
}

extern float gMusicVolumeScale; // the music volume scale

} // namespace ssx::online::ssx1::sound
