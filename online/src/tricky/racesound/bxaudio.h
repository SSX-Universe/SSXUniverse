// Copied from SSX Tricky's decomp (sound/bxaudio.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_BXAUDIO_H
#define TRICKY_SOUND_SOUND_BXAUDIO_H

#include "controller.h"

namespace ssx::online::tricky::sound {
class cBoarder;
struct tSpokenSequence;
class cWipeOutMotion; // the rider's wipeout motion (RTTI name, ai/boarderhandler.h)

// SSX 3's enum with Tricky's controls; Jukebox and Uber are named after data/config/audio.inf.
enum eVolumeControl {
    keVolumeControl_Master = 0,
    keVolumeControl_Music = 1,
    keVolumeControl_PA = 2,
    keVolumeControl_Character = 3,
    keVolumeControl_SFX = 4,
    keVolumeControl_Jukebox = 5,
    keVolumeControl_Uber = 6,
    keVolumeControl_Num = 7
};

// The sound presets, after the options menu's texts (kFETastyMix and on); the debug menu has a table of them too.
enum tSoundPreset {
    kSoundPreset_TastyMix = 0,
    kSoundPreset_NoSpeech = 1,
    kSoundPreset_NoMusic = 2,
    kSoundPreset_SFXOnly = 3,
    kSoundPreset_MusicOnly = 4,
    kSoundPreset_NoSound = 5,
    kSoundPreset_Count = 6,
};

// Descriptive name: the sound banks. Up to TRICKY they have the words of data/config/banks.inf (TRACK is its "BANK").
enum tSoundBank {
    SOUND_BANK_MAIN = 0,
    SOUND_BANK_BOARD = 1,
    SOUND_BANK_TRACK = 2,
    SOUND_BANK_CROWD = 3,
    SOUND_BANK_AUX = 4,
    SOUND_BANK_TRICKY = 5,
    SOUND_BANK_SWAP = 6,
    SOUND_BANK_CHARACTER = 7,
    SOUND_BANK_MUSIC = 8,       // the beats of the event's first song; 9 to 11, the other songs', share its memory
    SOUND_BANK_MENU_MUSIC = 12,
    SOUND_BANK_LOADING = 13,
    SOUND_BANK_COUNT = 14
};

// Descriptive names, after what plays them: the sounds of a race's main bank.
enum tRaceBankSound {
    kRaceSound_Wind = 0x20,
    kRaceSound_Hit = 0x30, // the first of the hits, of which a wipeout takes one
    kRaceSound_WallHit = 0x31,
    kRaceSound_RiderHit = 0x32,
    kRaceSound_WipeoutSlide = 0x33,
    kRaceSound_PowderHit = 0x40,
    kRaceSound_TurboPress = 0x48, // the first of three, in the order of TurboHigh and on
    kRaceSound_PointsCount = 0x4D,
    kRaceSound_CountdownBeep = 0x4E,
    kRaceSound_Punch = 0x5A, // the first of the punches
    kRaceSound_TrickGoal = 0x5F,
    kRaceSound_MaxPower = 0x6B,
    kRaceSound_TurboDeny = 0x6C,
    kRaceSound_FirstPlace = 0x6D,
    kRaceSound_Menu = 0x70,
    kRaceSound_PointRefused = 0x71, // the smallest time bonus has the same sound
    kRaceSound_TimeBonus = 0x71,
    kRaceSound_TimeBonus5 = 0x72, // from 5 seconds
    kRaceSound_TimeBonus10 = 0x73, // from 10 seconds
    kRaceSound_TrickBoost = 0x72,
    kRaceSound_SpeedBoost = 0x73,
    kRaceSound_Multiplier = 0x74,
    kRaceSound_Multiplier3 = 0x75, // from 3
    kRaceSound_Multiplier5 = 0x76, // from 5
    kRaceSound_Tweak = 0x77,
    kRaceSound_TurboHigh = 0x78, // by how full the boost bar is
    kRaceSound_TurboMiddle = 0x79,
    kRaceSound_TurboLow = 0x7A,
    kRaceSound_Reset = 0x7B,
    kRaceSound_PointMove = 0x7C,
    kRaceSound_ReplayPanelMove = 0x7D,
    kRaceSound_Pause = 0x7E,
    kRaceSound_ReplayCameraChange = 0x7F
};

// Descriptive names: the sounds that the board's bank has for each surface, one after another.
enum tBoardSound {
    kBoardSound_PlayerLand = 1,
    kBoardSound_Lift = 2,
    kBoardSound_Carve = 3,
    kBoardSound_PlayerGlide = 4,
    kBoardSound_AILand = 5,
    kBoardSound_AIGlide = 6,
    kBoardSoundsPerSurface = 8,
    kBoardSound_BindingsOn = 0x50, // these two are the same on every surface
    kBoardSound_BindingsOff = 0x51
};

// Descriptive names: who speaks on the riders' channel besides the riders themselves (tRider).
enum tSpeaker {
    SPEAKER_ANSWER = 12, // the victim of a hit who answers; a cry of pain cuts it off. The cheat characters too
    SPEAKER_HURT = 13, // a cry of pain; the rider's next line doesn't cut it off
};

// Descriptive name: the mark of the narrator's lines that StopNarrator cuts off. The others have 0.
enum { NARRATOR_CAN_STOP = 1 };

// Descriptive names: what the narrator says in a lesson. Nothing asks for 3, 6 and 7.
enum tLessonLine {
    kLessonLine_Intro = 0,
    kLessonLine_Preview = 1,
    kLessonLine_Perform = 2,
    kLessonLine_TrickDone = 4,
    kLessonLine_TrickMissed = 5,
};

// Descriptive names: the recorded lines a lesson event can choose from, a bit each. The preview and the performance
// share theirs. Nothing asks for 0x4, 0x20 and 0x40.
enum tLessonSpeech {
    kLessonSpeech_Intro = 0x1,
    kLessonSpeech_BeforeTrick = 0x2,
    kLessonSpeech_TrickDone = 0x8,
    kLessonSpeech_TrickMissed = 0x10,
};

// Descriptive names, for DuckVolume: what the other sounds are turned down for. What each one leaves at its volume
// shows what it is (cBXAudio::UpdateDuck).
enum tDuckFor {
    DUCK_FOR_SFX = 0,
    DUCK_FOR_MUSIC = 1,
    DUCK_FOR_SPEECH = 2, // the announcer's and the riders'
    DUCK_FOR_PA = 3,
    DUCK_FOR_CHARACTER = 4,
    DUCK_FOR_NOTHING = 5
};

// Descriptive name: the streams, and the two speech channels that play on them.
enum tSoundStream {
    SOUND_STREAM_NARRATOR = 0,
    SOUND_STREAM_AMBIENCE = 2, // the jukebox's as well
    SOUND_STREAM_CHARACTER = 3,
    SOUND_STREAM_COUNT = 4,
    SOUND_STREAM_NONE = 4
};
enum tSpeechChannel {
    SPEECH_NARRATOR = 0,
    SPEECH_CHARACTER = 1
};

// Descriptive names: how many ambience banks a course can list, and the room for the name of each.
enum { MAX_AMBIENCE_BANKS = 200, BANK_NAME_SIZE = 0x40 };

// Descriptive names: the ambience that a stretch of a course asks for.
enum tTunnelSound { kTunnelSound_Tunnel = 0, kTunnelSound_SmallRiver = 1, kTunnelSound_Track = 2 };

// Descriptive names: the numbers of the character scripts' events. Below the board's sounds are the character's own.
enum {
    SCRIPT_BOARD_SOUNDS = 0x80, // with the number of a sound of the board's bank added
    SCRIPT_BOARD_SOUNDS_END = 0x100,
    SCRIPT_LINES = 1000 // the first line of speech
};

// Descriptive names: what cBXAudio::ScriptHandles has besides the handles.
enum { SCRIPT_NO_HANDLE = -1, SCRIPT_LINE_END = -2 };

// Descriptive names: what SayRelations tells of a rider: that there is nobody, their rivals or their friends.
enum tSayRelations { kSayRelations_None = 0, kSayRelations_Rivals = 1, kSayRelations_Friends = 2 };

// Descriptive name: the bits of cBXAudio::LinesSaid.
enum tLineSaid {
    LINE_SAID_RESULT = 0x1,
    LINE_SAID_LESSON_INTRO = 0x2,
    LINE_SAID_LESSON_PREVIEW = 0x4,
    LINE_SAID_LESSON_PERFORM = 0x8,
    LINE_SAID_RESULTS_SCREEN = 0x10
};

// One volume control's levels. Tricky's layout, not SSX 3's (tSoundVolume has no ducked level here). Size 0xC.
struct tSoundVolume {
    float setVolume;
    float curVolume;
    float appliedVolume;
};

// Descriptive name: the option for arcade sounds.
enum tArcadeSFX {
    kArcadeSFXOff,
    kArcadeSFXOn
};

// SSX 3's enum: what cBXAudio::Update has to do.
enum eUpdateState {
    DEFAULT_UPDATE = 0,
    FE_UPDATE = 1,
    MUSIC_UPDATE = 2,
    PREGAME_UPDATE = 3,
    PRERACE_UPDATE = 4,
    PRECOUNT_UPDATE = 5,
    INGAME_UPDATE = 6
};

// Descriptive name: a compiled program of the board sound's language (data/config/snow.inf), which gives the volume and
// the bend of a board's sound. "BoardProg" is the allocation's tag.
struct tBoardProg {
    tBoardProg() : Code(0), CodePos(0), StackDepth(0) {}
    ~tBoardProg() { delete[] Code; }
    void Free() { delete[] Code; Code = 0; }

    // Descriptive name: The bytes of the compiled program.
    unsigned char* Code;
    // Descriptive name: The stack of the program while it runs.
    int Stack[16];
    // Descriptive name: The place in the program, its length once it is compiled.
    int CodePos;
    // Descriptive name: The number of values on the stack.
    int StackDepth;
    // Descriptive name: The value being worked on.
    int Value;
};

// Descriptive name: the raw surface code of the rail a rider is on.
enum tRailSurface { kRailSurfaceNone = -1, kRailSurface0 = 0 };

// The game's audio front end (RTTI: cBXAudio : cController), the earlier form of SSX 3's cSSXAudio
// (src/sound/ssxAudio.cpp, ssxSFX.cpp, ssxMusic.cpp, ssxSpeech.cpp) with another layout. Only what decompiled code uses
// is declared. Size 0x7DE0 as far as known.
class cBXAudio : public cController {
public:
    cBXAudio(int MaxBanks, int MaxStreams, eSOUNDDEF_MODE audioMode); // 0x0020DB18, not decompiled yet
    ~cBXAudio();
    // Descriptive name: sets the flag without which PlayScriptEvent does nothing.
    void EnableScriptEvents(int on) { ScriptEventsOn = on; }
    // Slot 1 of cSoundSys, kept in the primary vtable: sets the mode, remembers it when it was applied.
    virtual eSOUNDMANAGER_SETMODE SetMode(eSOUNDDEF_MODE mode);
    virtual unsigned int SndRand() { return BXrand(); }
    virtual int SFX_Play2D(int Bank, int Patch); // slot 12: plays it under volume control 4
    virtual int MusicBeatCallback(cMonitorInstance* cue); // slot 13
    virtual int PlayPositional(int stream, const char* name, int offset, t4vect* position, int priority, void* ptr,
                               float radius); // slot 14 (SSX 3's name)

    // Volume controls (SSX 3's names); Tricky has seven controls and no character channels.
    float GetCurrSetVolume(int control);
    float* GetCurrAppliedVolumePtr(int control);
    float* GetCurrSetVolumePtr(int control);
    void IncCurrVolume(int control);
    void DecCurrVolume(int control);
    void SetCurrVolume(int control, float volume);
    int ReplayMode(); // whether a replay is playing back
    int GetNumViews(); // one outside the game
    t4vect* GetCameraPos(int viewport);
    // Which view's camera is within Dist (in metres) of Pos, or -1.
    int CameraInRange(const t4Vector& Pos, float Dist);
    // Whether some view's camera is within Dist (in metres) of Pos with Pos below it.
    int InCameraView(const t4Vector& Pos, float Dist);
    // The view whose camera is nearer to Pos (not decompiled: needs the vector subtraction).
    int GetClosestCamera(t4vect* Pos);
    int GetClosestCamera(const cBoarder* rider);
    // Starts easing the duck level to finalLevel over time seconds (SSX 3 also applies it at once when time is 0).
    void DuckVolume(unsigned int duck, float finalLevel, float time);
    // Steps the duck level towards its target and applies it to the ducked controls (SSX 3's name).
    void UpdateDuck();
    // Sounds a rider causes (the rider is the one the sound is for).
    // Descriptive name: has the announcer say that a rider got angry at the player.
    void SayRiderAngry(cBoarder* rider, cBoarder* opponent);
    // Descriptive name: Sends the announcer's speech event for a player using the turbo.
    void SayTurboUse(cBoarder* rider);
    // Each picks one of three sounds by how big the value is (the first by 3 and 5, the second by 5 and 10).
    void TurboOff(cBoarder* rider);
    // Plays a sound three times, at 250, 500 and 750 ms.
    // Descriptive name: plays a sound three times, at 250, 500 and 750 ms, when a trick goal is done.
    void PlayTrickGoalSound();
    // Descriptive name: starts to follow the beat, for a full boost bar.
    void StartUberBeat(cBoarder* rider);
    // Descriptive name: says the line for a full boost bar.
    void SayUberStart(cBoarder* rider);
    virtual void Unknown_2(); // empty
    virtual float Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts); // SSX 3's name
    // Descriptive name: ends the music's change a second after a music event, unless another one has begun.
    int MusicEventCallback(cMonitorInstance* Inst);
    // Descriptive name: changes the music as a rider goes into or out of an event of their path.
    void RiderMusicEvent(cBoarder* rider, int* event, int start);
    // Descriptive name: has MusicEventCallback handle a music event after a second.
    void DelayMusicEvent(int* event);
    // Descriptive name: has the crowd cheer the rider who finishes.
    void CheerFinish(cBoarder* rider);
    void DuckToStream(int stream, float level);
    // Descriptive name: plays the sound for a trick multiplier, higher for 3 and for 5.
    void PlayMultiplierSound(float multiplier);
    // Descriptive name: plays the sound for a time bonus, higher for 5 and for 10 seconds.
    void PlayTimeBonusSound(float seconds);
    // Monitor callbacks (SSX 3's names, in the order StopAllRiderSounds passes them).
    void HandleChatter(cBankMonitorInstance* Inst, float Time);
    void HandleGlide(cBankMonitorInstance* Inst, float Time);
    void HandleAIGlide(cBankMonitorInstance* Inst, float Time);
    void HandleCarve(cBankMonitorInstance* Inst, float Time);
    void HandleWipeoutSlide(cBankMonitorInstance* Inst, float Time);
    int TurboUseCheck(cMonitorInstance* Inst);
    void PauseAudio();
    void ResumeAudio();
    void BeginWind(); // starts the wind sound under mWindVolume (SSX 3's name)
    void EndWind();
    void HandleWind(cBankMonitorInstance* Inst, float Time); // empty on the PS2
    int Surface(cBoarder* rider);
    void BeginRiderSound(cBoarder* rider);
    void BeginChatter(cBoarder* rider);
    void BeginGlide(cBoarder* rider, int snow);
    void BeginCarve(cBoarder* rider, int snow);
    void WipeoutSlideEnd(cBoarder* rider);
    // Descriptive name: silences the sounds of a rider's board while they are wiped out.
    void MuteBoardSounds(cBoarder* rider);
    // Descriptive name: lets the sounds of a rider's board come back.
    void UnmuteBoardSounds(cBoarder* rider);
    // Descriptive name: stops to follow the beat.
    void StopUberBeat();
    // Descriptive name: ends the beat and plays the sounds when the uber state runs out or its trick is landed.
    void UpdateUberBeat();
    // Descriptive name: the sound of the last seconds of the uber state.
    void PlayUberEnding();
    // Descriptive name: the sound of an uber state that has run out.
    void PlayUberExpired();
    // Descriptive name: the sound of an uber trick that is landed.
    void PlayUberLanded();
    void MaxPowerEvent(cBoarder* rider);
    void InGameDeInit();
    // Descriptive name: the audio system's update for a frame.
    void UpdateAudio(int inGame, float seconds);
    // Descriptive name: reads the names of the banks that LoadAmbienceBank loads.
    void LoadAmbienceNames(const char* path);
    // Descriptive name: called for every tick that a grab is held; empty in the finished game.
    void OnGrabHeld(cBoarder* rider);
    // Descriptive name: fades out the sound kept for the rider.
    void FadeRiderSound(cBoarder* rider);
    // Descriptive name: Writes the names of the sound banks.
    void FillBankNames(char* names);
    // Descriptive name: Returns the sound bank with this name.
    int FindBank(const char* name);
    // Loads the name'd bank 6 in the background: 1 once it is there, else -1.
    // Descriptive name: loads the bank with this index in the background: 1 once it is there, else -1.
    int LoadAmbienceBank(int index);
    // Descriptive name: drops the music stream's requests and pauses the sound.
    void PauseMusicAndSounds();
    void InGamePurge();
    // Descriptive name: closes the ambience stream and frees its buffer.
    void StopAmbience();
    // Descriptive name: Stops the tunnel ambience.
    void StopTunnelAmbience();
    // Descriptive name: sets, from 0 to 1, the value that ShouldSay weighs the announcer's lines with.
    void SetSpeechAmount(float amount);
    // Descriptive name: raises the amount of announcer speech by an eleventh, as IncCurrVolume does a volume.
    void IncSpeechAmount();
    // Descriptive name: lowers the amount of announcer speech by an eleventh, as DecCurrVolume does a volume.
    void DecSpeechAmount();
    // The rider the sounds follow: in a replay or for viewport -1 the first local one, else the viewport's (SSX 3's
    // GetFocusRider(int viewport), Tricky's version).
    cBoarder* GetFocusRider(int viewport);
    // Descriptive name: Stops the music and the speech.
    void StopMusicAndSpeech();
    // Descriptive name: whether the narrator has nothing left to say.
    int isNarratorDone();
    int GetPreset() { return mPreset; }
    // Descriptive name: returns the amount of announcer speech.
    float GetSpeechAmount() { return SpeechAmount; }
    // Descriptive name: whether the arcade sounds are on.
    int GetArcadeSFX() { return getArcadeSFXSetting(); }
    // Descriptive name: whether the arcade sounds are on; GetArcadeSFX gives the same.
    int getArcadeSFXSetting() { return mArcadeSFX; }
    int GetAudioMode() { return mAudioMode; }
    int GetAudioUpdateState() { return mAudioUpdateState; }
    void SetRailSurface(int surface) { RailSurface = static_cast<tRailSurface>(surface); }
    // Descriptive name: lets the next trick's name be said.
    void allowTrickSpeech()
    {
        NumTrickNamesSaid = 0;
        TrickSpeechAccepted = 1;
    }
    // Descriptive name: sets the course's section whose music plays.
    void setMusicSection(int section)
    {
        MusicSection = section;
        PhraseSection = section;
    }
    // Descriptive name: sets the section whose inner part was reached.
    void setMusicInnerSection(int section) { MusicInnerSection = section; }
    // Descriptive name: the course's section whose music plays.
    int getMusicSection() { return MusicSection; }
    // Descriptive name: turns the arcade sounds on or off (SSX 3's name).
    void SetArcadeSFX(int setting); // a tArcadeSFX
    // Descriptive name: turns the arcade sounds on or off for SetArcadeSFX.
    void setArcadeSFXSetting(int setting); // a tArcadeSFX
    // Descriptive name: goes on with the track's ambience until the start.
    void StartPreraceAmbience();
    void SetAudioUpdateState(int state); // an eUpdateState
    // Descriptive name: resumes what PauseMusicAndSounds paused.
    void ResumeMusicAndSounds();
    void PlayPauseSound();
    void CountdownBeep();
    // Descriptive name: the tick of the points that count up.
    void PlayPointsCount();
    // Descriptive name: Clears the table of used sound banks.
    void ClearBankUse();
    // Descriptive name: fades the music out over a second.
    void fadeOutMusic();
    void func_002191B8(); // empty
    // Descriptive name: ends the track's ambience with its last piece.
    void EndPreraceAmbience();
    // Descriptive name: Plays the music of the replay.
    void PlayReplayMusic();
    void StartEvent();
    void InGameLoad(); // the same for a course
    // ONLINE: of the two, only what the riders' speech needs.
    void VoicesLoad();
    void AnnouncerLoad(int course); // ONLINE: after it, the announcer of a course too
    void VoicesDeInit();
    // Descriptive name: has the crowd hold its breath while the rider of a view is in a long jump.
    void UpdateCrowdAnticipation(int viewport);
    // How strongly the crowd reacts to the trick of the rider in focus, an eCrowdIntensity.
    virtual int GetCrowdTrickLevel(int viewport, int* pitch, int* volume); // leaves the pitch and the volume alone
    // Descriptive name: starts the check that reminds the player to use the turbo, after three seconds.
    void StartTurboUseCheck(cBoarder* rider);
    void BeginAllRiderSound();
    void StopAllRiderSounds();
    // Applies one of the six fixed volume presets and remembers it (SSX 3's name).
    void SetPreset(int Preset);
    // Descriptive name: ends the music's change for an event, if one is on.
    void EndMusicEvent();
    // Descriptive name: asks for the ambience of a kind of tunnel, which StartTunnelAmbience starts.
    void RequestTunnelAmbience(int kind); // a tTunnelSound
    // Descriptive name: scales a value of one range to another.
    int ScaleByRatio(int value, int range, int newRange);
    // Called from the AI and the lessons with the sound system object.
    // Descriptive name: Stops the AI speech.
    void StopAISpeech();
    // Descriptive name: Stops the character scripts' speech and frees its queue.
    void PurgeScriptSpeech();
    // Descriptive name: Returns whether the queued line of a character script has loaded enough to play.
    bool IsScriptLineReady();
    // Descriptive name: Creates the queue for the sample handles of the character scripts' speech.
    void InitScriptSpeech();
    // Descriptive name: Requests a character script's line ahead of time and holds it.
    void QueueScriptLine(int line);
    // Descriptive name: loads the breakpoints of the narrator's sentences.
    void LoadNarratorBreakpoints(const char* name);
    // Descriptive name: Stops the narrator's speech.
    void StopNarrator();
    // Descriptive name: does nothing. Called with the category of each animation that a rider starts.
    void OnAnimStarted(int category);
    // Descriptive name: Plays the sound, music event or speech line of a character script event.
    void PlayScriptEvent(cBoarder* rider, int id);
    // Sounds of a rider (called by the rider with the sound system object).
    void TurboOn(cBoarder* rider, int isPressed); // or held
    void TurboDeny(cBoarder* rider);
    // Descriptive name: counts the rider's checkpoints and says the line for one.
    void SayCheckpoint(cBoarder* rider);
    // The announcer (in sound/ssxSpeech).
    // Descriptive name: has the narrator say the player's rank.
    void SayPlayerRank(int rank);
    // Descriptive name: Plays the narrator's lines for the race results screen once.
    void SayResultsScreen();
    // Descriptive name: Sends the announcer's speech events for a player's trick, by its points and parts.
    void SayTrick(cBoarder* rider, const tTrickNameDef* trick, int points);
    // Descriptive name: has the announcer comment a big jump of the path, path event 22.
    void SayPathBigJump(cBoarder* rider);
    // Descriptive name: says the player's change of the ranking.
    void SayRankingChange(cBoarder* rider, int previous, int current);
    // Descriptive name: Sends the announcer's speech event for the time running out in a showoff.
    void SayTimeUp();
    // Descriptive name: has the announcer comment the start of a shortcut, path event 19 (0) or 20 (1).
    void SayShortcutStart(cBoarder* rider, int shortcut);
    // Descriptive name: has the announcer comment a shortcut that is done, path event 21.
    void SayShortcutComplete(cBoarder* rider, int);
    // Called by the in-game overlays with the sound system object.
    // Descriptive name: Plays the menu's select sound.
    void PlayMenuSelect();
    // Descriptive name: Plays the menu's move sound.
    void PlayMenuMove();
    // Descriptive name: Plays the menu's back sound.
    void PlayMenuBack();
    void RestartEvent();
    void InGameInit();
    // Descriptive name: opens the stream of the ambience file listed for the current track, and queues its first
    // pieces.
    void StartAmbience(int restart);
    // Descriptive name: Loads the sound programs of the boards.
    void LoadBoardPrograms();
    // Descriptive name: fades the music out, and the wind in, while the focused rider is on a long jump.
    void UpdateJumpFade();
    // Descriptive name: Starts the ambience sound of the tunnel or river.
    void StartTunnelAmbience();
    // The history of sounds that shouldn't repeat yet, four values per entry in mPlayHistory (SSX 3's names).
    int PlayHistoryExists(int instance);
    void PlayHistoryUpdate();
    void PlayHistoryAdd(int instance, int handle, int time, int stop);
    void PlayHistoryTimeout(int instance);
    // Sounds of riders (SSX 3's names).
    void RiderCollision(cBoarder* rider, cBoarder* other);
    void WallCollision(cBoarder* rider);
    void Punch(cBoarder* puncher, cBoarder* victim);
    void Wipeout(cBoarder* rider, float trickPower);
    void WipeoutHit(cBoarder* rider);
    void WipeoutSlideStart(cWipeOutMotion* wipeout);
    void BindingsOff(cBoarder* rider);
    void BindingsOn(cBoarder* rider);
    // Descriptive name: reads the volume scale factors from a section, then from the named one within it, and applies
    // them.
    void ReadVolumeScaling(FileParser* parser, const char* section, const char* name); // unnamed
    void Land(cBoarder* rider, float trickPower);
    // Descriptive name: the rider cries out when they are hit.
    void SayHurt(cBoarder* rider);
    void Tweak(cBoarder* rider);
    void ChangePosition(cBoarder* rider1, cBoarder* rider2, cBoarder* rider3, int from, int to);
    // Descriptive name: Sends the announcer's speech events for the focused player's wipeout.
    void SayWipeout(cBoarder* rider);
    // Descriptive name: Lets one of two riders speak when one passes the other.
    void PositionChangeSpeech(cBoarder* rider, cBoarder* other);
    // Descriptive name: the sound and the line for a player who is put back on the path.
    void PlayReset(cBoarder* rider);
    // Descriptive name: has the announcer comment that the rider is put back on the path.
    void SayReset(cBoarder* rider);
    // Descriptive name: has the announcer comment a fast take-off for a long jump.
    void SayBigJump(cBoarder* rider, int isNaturalAir);
    // Descriptive name: the rider's own remark on a long jump.
    void SayJumpRemark(cBoarder* rider, int isNaturalAir);
    // Descriptive name: the surface's sound of the player's take-off, as at the end of Lift.
    void PlayLiftSound(cBoarder* rider);
    void Lift(cBoarder* rider, int isNaturalAir);
    // Descriptive name: says the line for a boost that is refused.
    void SayTurboDeny(cBoarder* rider);

    // The members without a note about SSX 3 have names of our own.
    bool mAudioPaused; // SSX 3's name
    int mPreset; // SSX 3's name
    int mAudioMode; // SSX 3's name
    float SpeechAmount; // how much the announcer talks, 0 to 1 (the option "MC verbosity")
    bool Unknown3840; // set to true by the constructor; nothing reads it
    tArcadeSFX mArcadeSFX; // the option for arcade sounds (SSX 3's name)
    tSoundVolume mSoundVolume[keVolumeControl_Num];
    float BeatVolume; // the volume control of the music's beats
    float mWindVolume; // zeroed by EndWind
    bool mWindPlaying;
    float mDuckLevel[keVolumeControl_Num];
    bool mDucking; // SSX 3's names
    unsigned int mCurDuck;
    float mDuckStep;
    float mDuckFinalValue;
    float mDuckCurValue;
    void* AmbienceMem; // descriptive name; StopAmbience frees it, but nothing allocates it
    int NumBankNames;
    char BankNames[MAX_AMBIENCE_BANKS][BANK_NAME_SIZE]; // the ambience banks' files
    int BankLoaded[MAX_AMBIENCE_BANKS]; // which of BankNames is in bank 6
    int NumTrickNamesSaid; // how many trick names were said since the takeoff
    int TrickSpeechAccepted; // what the speech library made of the last trick name; 1 at a takeoff
    int ScriptSoundHandle; // the last sound PlayScriptEvent played
    int RiderSoundHandles[kMaxSoundRiders]; // a sound per rider, -1 for none
    cCircBuffer mPlayHistory; // four ints per sound: instance, handle, time, stop (SSX 3's name)
    int mAudioUpdateState; // an eUpdateState (SSX 3's name)
    int mTurboHandle; // the turbo's sound (SSX 3's name)
    int mTurboRef; // how many local riders have the turbo on (SSX 3's name)
    tRailSurface RailSurface; // what the rail under a rider is made of
    int NextAmbiencePiece; // the next piece of the track's stream
    int IntroWait = 0; // ONLINE: updates since "Go!" on Untracked, whose introduction comes after it; 0: none is to come
    int MenuSoundHandle;
    int Unknown6E4C; // the handle of a sound that nothing starts, so always -1; func_00212378 would stop it
    int MusicSection; // the section (1 to 3) whose music plays, 0 for none
    int MusicInnerSection; // the section whose inner part was reached
    cBoarder* MusicSectionRider;
    int SectionEntered; // the section the rider is in
    int InnerSectionEntered; // the section whose inner part the rider is in
    int ScriptSpeechReady; // set between InitScriptSpeech and PurgeScriptSpeech
    int SpeechAmountLimit; // from the riders' ranks; lines are chosen by the lower of it and SpeechAmount
    int NumCheckpoints[4]; // the checkpoints each view's rider has passed
    cBoarder* UberBeatRider; // the rider the uber beat plays for
    cBoarder* MaxPowerRider; // the rider whose boost bar is full
    int UberBeatVolume;
    int UberExpirePending; // set while the end of the uber time has yet to be heard
    bool UberEndingPending; // set while the warning before the end has yet to be heard
    int UberLandedPending; // set while the first uber trick has yet to be landed
    int NumUberTricks; // MaxPowerRider's uber tricks when last looked at
    int NumJukeboxSongs;
    char JukeboxSongs[22][0x40];
    char Unknown741C[0x4]; // nothing uses it
    int TunnelSoundRequested;
    int TunnelSoundHandle;
    int TunnelSoundKind; // a tTunnelSound
    int PointsCountHandle;
    int CharacterMoveHandle;
    int FrontEndMoveHandle;
    int PanelSoundHandle;
    int mDuckStream;
    float mDuckScale;
    int mStreamIsDucked;
    int AmbiencePlaying;
    int LoadingSoundHandle;
    int TransitionSoundHandle; // the sound of moving to another part of the front end
    int PanelOpenWanted; // lets the next panel be heard on the title screen
    int UberEndingHandle;
    // The programs of HandleGlide, HandleAIGlide and HandleCarve, one per surface type.
    // Descriptive name: the programs for a player's glide, by surface.
    tBoardProg GlidePrograms[10];
    // Descriptive name: the programs for a computer rider's glide, by surface.
    tBoardProg AIGlidePrograms[10];
    // Descriptive name: the programs for the carving, by surface.
    tBoardProg CarvePrograms[10];
    cCircBuffer* NarratorHandles; // the narrator's lines that wait to be played, -1 for a break
    tSpokenSequence* NarratorSentences;
    int NumNarratorSentences;
    int LastNarratorHandle;
    unsigned int LinesSaid; // a bit for each announcement that is made only once
    int ScriptEventsOn;
    cCircBuffer* ScriptHandles; // the queued lines of the script, -2 after each group
    int ScriptHandleStored; // set when a line came with a handle
    int EventStartTick; // the AI's tick when the event started
};

// Descriptive name: Sends the announcer's speech event for ten seconds left in a showoff.
void SayTenSecondsLeft(cBXAudio* audio, cBoarder* rider);

// Descriptive name: the pointer to the game's cBXAudio object.
extern cBXAudio* gpBXAudio;

// Creates the audio system object (gpBXAudio) in a speaker mode, if it doesn't exist (SSX 3's name).
void SSXAUDIO_Init(int mode);
// Deletes the audio system object (SSX 3's name).
void SSXAUDIO_DeInit();

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_BXAUDIO_H */
