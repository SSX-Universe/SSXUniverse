// Copied from SSX Tricky's decomp (sound/bxaudio.cpp): changed only to run in SSX Online (// ONLINE:).
#include "ssxSpeech.h"

namespace ssx::online::tricky::sound {
// Descriptive file name (the real one isn't known).

// Descriptive names, after what plays them: the sounds of the front end's main bank. A race loads another main bank, so
// the same number is another sound there.
enum tFrontEndBankSound {
    kFrontEndSound_TitleTransition = 0,
    kFrontEndSound_CharacterTransition = 1,
    kFrontEndSound_VenueTransition = 2,
    kFrontEndSound_CharacterMove = 0x10,
    kFrontEndSound_Move = 0x11,
    kFrontEndSound_LetterMove = 0x12,
    kFrontEndSound_PanelClose = 0x20,
    kFrontEndSound_PanelOpen = 0x21,
    kFrontEndSound_Back = 0x30,
    kFrontEndSound_Refused = 0x31,
    kFrontEndSound_Select = 0x32,
    kFrontEndSound_VoiceSample = 0x40
};

// Descriptive names, after what plays them: the sounds of the Tricky bank.
enum tUberSound { kUberSound_Landed = 0, kUberSound_Ending = 1, kUberSound_Expired = 2 };

// Descriptive names, after what plays them: the sounds of the loading screens' bank.
enum tLoadingSound { kLoadingSound_Course = 0, kLoadingSound_FrontEnd = 1, kLoadingSound_TextTyping = 16 };

// Descriptive name: the steps that a sound setting has in the menus.
enum { VOLUME_STEPS = 11 };

// Descriptive name: how far away, in metres, a camera hears the riders.
static const float kRiderSoundRadius = 40.0f;

// Descriptive name: how long the same rider or object makes no second sound, in hundredths of a second.
enum { SOUND_REPEAT_DELAY = 50 };

// The volume controls' scale factors.
extern float gSFXScaling;
extern float gCharSpchScaling;
extern float gPASpchScaling;
// Descriptive name: Scales the volume of the jukebox.
extern float gJukeboxScaling;
// Descriptive name: Scales the volume that the sound settings call uber.
extern float gUberScaling;
// Descriptive name: the path of the sound levels' .INF file.
extern const char* kpAudioConfigFilename;
extern const char* kpSoundBankConfigFilename;
// Descriptive name: Set while the wind of a long jump fades the music.
extern int gWindFadesMusic;
// Descriptive name: the application tick of the last punch sound.
extern int gLastPunchSoundTick;
// Descriptive name: The level the music goes down to during the introduction.
extern float gIntroDuckLevel;
// The board sound's language, as data/config/snow.inf explains it: a small assembler with one value and a stack.
// The instructions and game values have the file's words.
enum tBoardOp {
    BOARD_OP_LOAD, BOARD_OP_LOAD_CONST, BOARD_OP_MAP, BOARD_OP_SQUARE, BOARD_OP_SQRT, BOARD_OP_LOG, BOARD_OP_ADD,
    BOARD_OP_SUB, BOARD_OP_MUL, BOARD_OP_DIV, BOARD_OP_NEG, BOARD_OP_ABS, BOARD_OP_BOUND, BOARD_OP_PUSH,
    BOARD_OP_POP, BOARD_OP_SADD, BOARD_OP_SSUB, BOARD_OP_SMUL, BOARD_OP_SDIV, BOARD_OP_ASSIGN_VOL,
    BOARD_OP_ASSIGN_BEND, BOARD_OP_END = 0x7F
};
enum tBoardInput {
    BOARD_INPUT_SLIP, BOARD_INPUT_DIG, BOARD_INPUT_LEAN, BOARD_INPUT_BOARD, BOARD_INPUT_BEND
};
// The surfaces that snow.inf has sections for, in the order of the programs.
enum tSoundSurface {
    SOUND_SURFACE_PACK, SOUND_SURFACE_POWDER, SOUND_SURFACE_LOOSE, SOUND_SURFACE_ICE, SOUND_SURFACE_METAL,
    SOUND_SURFACE_WOOD, SOUND_SURFACE_RAIL, SOUND_SURFACE_ROCK, SOUND_SURFACE_GLASS, SOUND_SURFACE_CHUTE
};

// Descriptive name: compiles the surface's section for a sound into the byte program that RunBoardProgram runs.
tBoardProg* CompileBoardProgram(tBoardProg* program, FileParser* file, const char* surface,
    const char* sound);
// Descriptive name: the size of the rider's speed along their slip direction, as a whole number.
int GetSlipSpeed(cBoarder* rider);
// Descriptive name: runs a surface's sound program for the rider and gives the volume and the bend.
void RunBoardProgram(tBoardProg* program, cBoarder* rider, int* vol, int* pitch);

// Descriptive name: frees the sound programs of the boards.
static inline void freeBoardPrograms(cBXAudio* audio)
{
    for (int i = 0; i < 10; i++) {
        audio->GlidePrograms[i].Free();
        audio->AIGlidePrograms[i].Free();
        audio->CarvePrograms[i].Free();
    }
}

// Sets one control's duck level and applies it (SSX 3's ApplyDuck, a member there).
static inline void applyDuck(cBXAudio* audio, int control, float level)
{
    audio->mDuckLevel[control] = level;
    audio->mSoundVolume[control].appliedVolume = audio->mSoundVolume[control].curVolume * level;
}

// A curve of four points, in rising order of input.
struct tSoundCurve {
    short In[4];
    short Out[4];
};
// Descriptive names, after what uses them: the curves of kSoundCurves. They turn a speed into a volume or a bend.
enum tSoundCurveId {
    kSoundCurve_PlayerLand = 0,
    kSoundCurve_AILand = 1,
    kSoundCurve_Collision = 2,
    kSoundCurve_RiderHit = 3,
    kSoundCurve_ChatterVolume = 5,
    kSoundCurve_ChatterBend = 6,
    kSoundCurve_Wipeout = 7
};

// Descriptive name: The curves that turn a value into a volume.
extern tSoundCurve kSoundCurves[];

cBXAudio* gpBXAudio = 0;
float gSFXScaling = 1.0f;
float gMusicScaling = 1.0f;
float gCharSpchScaling = 1.0f;
float gPASpchScaling = 1.0f;
float gJukeboxScaling = 1.0f;
float gUberScaling = 1.0f;
float gIntroDuckLevel = 0.75f;
const char* kpAudioConfigFilename = "data/config/audio.inf";
const char* kpSoundBankConfigFilename = "data/config/banks.inf";
const char* kpTrackAmbienceFilename = "data/config/intromus.inf";
const char* kpBoardSoundFilename = "data/config/snow.inf";
const char* kpCrowdConfigFilename = "data/config/crowd.inf";
const char* kpChantConfigFilename = "data/config/chant.inf";
const char* kpJukeboxConfigFilename = "data/config/jukebox.inf";

// Descriptive name: a sound curve's output for an input, interpolated between its four points and held at the ends.
int interpolateSoundCurve(int curve, int input)
{
    tSoundCurve* points = &kSoundCurves[curve];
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
    if (input > points->In[3]) {
        return points->Out[3];
    }
    return 0;
}

// What everything else is ducked for while the stream plays (SSX 3's name).
int StreamToDuckVolumeControl(int stream)
{
    int duck = DUCK_FOR_NOTHING;
    switch (stream) {
    case SOUND_STREAM_NARRATOR:
        duck = DUCK_FOR_PA;
        break;
    case 1: // no stream is made with this number
        duck = DUCK_FOR_PA;
        break;
    case SOUND_STREAM_AMBIENCE:
        duck = DUCK_FOR_MUSIC;
        break;
    case SOUND_STREAM_CHARACTER:
        duck = DUCK_FOR_CHARACTER;
        break;
    }
    return duck;
}

void SSXAUDIO_Init(int mode)
{
    if (!gpBXAudio) {
        // ONLINE: in zeroed memory, as the game's allocator gives it.
        gpBXAudio = new (calloc(1, sizeof(cBXAudio))) cBXAudio(SOUND_BANK_COUNT, SOUND_STREAM_COUNT, static_cast<eSOUNDDEF_MODE>(mode));
    }
}

void SSXAUDIO_DeInit()
{
    if (gpBXAudio) {
        gpBXAudio->~cBXAudio();
        free(gpBXAudio);
    }
    gpBXAudio = 0;
}

cBXAudio::cBXAudio(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode)
    : cController(MaxBanks, numStreams, audioMode),
      mAudioPaused(0),
      Unknown3840(1),
      mArcadeSFX(kArcadeSFXOn),
      mWindPlaying(0),
      mDucking(0),
      mDuckCurValue(1.0f),
      AmbienceMem(0),
      mPlayHistory(80),
      mAudioUpdateState(0),
      mTurboRef(0),
      MusicSection(0),
      ScriptSpeechReady(0),
      SpeechAmountLimit(10),
      MaxPowerRider(0),
      NumJukeboxSongs(0),
      TunnelSoundRequested(0),
      TunnelSoundHandle(-1),
      PointsCountHandle(0),
      CharacterMoveHandle(0),
      FrontEndMoveHandle(0),
      PanelSoundHandle(0),
      mDuckStream(SOUND_STREAM_NONE),
      mDuckScale(1.0f),
      mStreamIsDucked(0),
      AmbiencePlaying(0),
      LoadingSoundHandle(0),
      TransitionSoundHandle(0),
      PanelOpenWanted(0),
      NarratorHandles(0),
      NarratorSentences(0),
      NumNarratorSentences(0),
      LinesSaid(0),
      ScriptEventsOn(0),
      ScriptHandles(0)
{
    for (int i = 0; i < keVolumeControl_Num; i++) {
        mDuckLevel[i] = 1.0f;
    }
    SetCurrVolume(keVolumeControl_Master, 10.0f / VOLUME_STEPS);
    mAudioMode = audioMode;
    mPreset = kSoundPreset_TastyMix;
    SetPreset(kSoundPreset_TastyMix);
    SetCurrVolume(keVolumeControl_Jukebox, 1.0f);
    SetCurrVolume(keVolumeControl_Uber, 1.0f);
    for (int i = 0; i < 4; i++) {
        NumCheckpoints[i] = 0;
    }
}

cBXAudio::~cBXAudio()
{
    freeBoardPrograms(this);
    FreeNarratorBreakpoints(this);
    PurgeScriptSpeech();
}

// Plays the next beat of the current phrase from the song's loop bank.
int cBXAudio::MusicBeatCallback(cMonitorInstance* cue)
{
    int* beatIndex = &cue->mData2;
    int phraseStart = cue->mData1;
    int beatLength = cue->mData3;
    cMusicStream* song = static_cast<cMusicStream*>(cue->mPtr);
    int beats = song->mBeatsPerPhrase;
    int bank = song->mBank;
    int level = song->mAsyncLevel;
    if (*beatIndex >= beats) {
        if (!BeatTracking) {
            *beatIndex = 0;
        } else if (BeatRestart || gWindFadesMusic) {
            *beatIndex = 0;
            BeatRestart = 0;
        } else {
            StopUberBeat();
        }
    }
    if (*beatIndex < beats) {
        int beat = *beatIndex;
        while (beat < 0) {
            beat += beats;
        }
        float scale = 1.0f; // never anything else
        SFX_Begin(bank, phraseStart + beat);
        if (BeatTracking) {
            OPTS_Vol(UberBeatVolume);
        }
        OPTS_VolControl(&BeatVolume);
        OPTS_ScaleVol(level / 100.0f * scale);
        applySongDelay();
        SFX_End();
        (*beatIndex)++;
        cue->mCountReset = beatLength;
    }
    return 0;
}

// Queues a file on a stream and plays it at a position; returns its handle, or what the queue gave if it failed.
int cBXAudio::PlayPositional(int stream, const char* name, int offset, t4vect* position, int priority, void* ptr,
                             float radius)
{
    int handle = STREAM_Queue(stream, priority, name, offset);
    if (handle < 0) {
        return handle;
    }
    OPTS_Open();
    if (radius <= 0.0f) {
        OPTS_Radius(30.0f, -1.0f);
    } else {
        OPTS_Radius(radius, -1.0f);
    }
    OPTS_Ptr(ptr);
    if (position) {
        OPTS_Position(position);
        OPTS_Viewport(GetClosestCamera(position));
    }
    cBankMonitorInstance* instance = BANKMONITOR_Create(handle, 127, MONITOR_STREAM);
    if (instance) {
        instance->SetStream(STREAM_GetInstance(stream), name, offset);
    }
    OPTS_Close();
    return handle;
}

// Gives the sound its direction as its view's camera hears it, and returns the square of its distance in metres.
float cBXAudio::Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts)
{
    cGame* game = cAppMan::TheAppMan->Game;
    if (game == 0) {
        return 1.0f;
    }
    // ONLINE: a player's own are heard from their view and all else from the nearest, not from the one that was it as they
    // began.
    int view = 0;
    if (game->NumViews > 1) {
        while (view < game->NumViews && instance->mPosition != &game->getView(view)->Boarder->Position) {
            view++;
        }
        if (view == game->NumViews) {
            view = GetClosestCamera(const_cast<t4vect*>(static_cast<const t4vect*>(instance->mPosition)));
        }
    }
    t3Vector pos = asVector3(game->getView(view)->View.Matrix *
                             t4Vector(asVector3(static_cast<const t4Vector&>(*instance->mPosition)), 1.0f));
    pos.Vector.Z += -100.0f;
    pos.Vector.Y += 25.0f;
    pos *= 0.01f;
    if (gGameData.Options.Settings.SoundMode == 0) {
        opts->azimuth = 0;
        opts->elevation = 0;
    } else {
        opts->azimuth = EA::Math::floatToInt(EA::Math::fATan2(pos.Vector.X, pos.Vector.Z) * (32768.0f / EA::Math::kPi));
        opts->elevation = static_cast<int>(
            EA::Math::fATan2(pos.Vector.Y, EA::Math::fSqrt(pos.Vector.X * pos.Vector.X + pos.Vector.Z * pos.Vector.Z)) *
            (32768.0f / EA::Math::kPi));
    }
    return pos.Vector.X * pos.Vector.X + pos.Vector.Y * pos.Vector.Y + pos.Vector.Z * pos.Vector.Z;
}

int cBXAudio::GetCrowdTrickLevel(int viewport, int* pitch, int* volume)
{
    int level = keCrowdIntensity_Num;
    cBoarder* rider = GetFocusRider(viewport);
    float power = rider->RiderMetrix.getCurTrickPower();
    if (rider->AirPredictor.AirTimeLeft <= 2.0f && 0.0f < power) {
        if (power < 0.25f) {
            level = keCrowdIntensity_Low;
        } else if (power < 0.5f) {
            level = keCrowdIntensity_Medium;
        } else {
            level = keCrowdIntensity_High;
        }
    }
    return level;
}

int cBXAudio::SFX_Play2D(int Bank, int Patch)
{
    SFX_Begin(Bank, Patch);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    return SFX_End();
}

cBoarder* cBXAudio::GetFocusRider(int viewport)
{
    int replay = ReplayMode();
    if (replay || viewport == -1) {
        for (int i = 0; i < cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated; i++) {
            if (replay) {
                cGame* game = cAppMan::TheAppMan->Game;
                if (game->Replay->isCameraTarget(game->getRider(i))) {
                    return cAppMan::TheAppMan->Game->getRider(i);
                }
            } else if (cAppMan::TheAppMan->Game->isFocusRider(i)) {
                return cAppMan::TheAppMan->Game->getRider(i);
            }
        }
    } else {
        return cAppMan::TheAppMan->Game->getView(viewport)->Boarder;
    }
    return cAppMan::TheAppMan->Game->getRider(0);
}

// The audio system's update: the ducking for a playing stream, the tunnel and wind sounds, then the state's own work.
void cBXAudio::UpdateAudio(int inGame, float seconds)
{
    Update(seconds);
    if (!inGame) {
        return;
    }
    if (mDuckStream != SOUND_STREAM_NONE) {
        if (STREAM_Playing(mDuckStream)) {
            if (!mStreamIsDucked) {
                DuckVolume(StreamToDuckVolumeControl(mDuckStream), mDuckScale, 1.0f);
                mStreamIsDucked = 1;
            }
        } else if (mStreamIsDucked) {
            DuckVolume(StreamToDuckVolumeControl(mDuckStream), 1.0f, 1.0f);
            mStreamIsDucked = 0;
        }
    }
    UpdateDuck();
    if (!cAppMan::TheAppMan->Game) {
        return;
    }
    UpdateJumpFade();
    UpdateUberBeat();
    StartTunnelAmbience();
    switch (mAudioUpdateState) {
    case MUSIC_UPDATE:
        DuckToStream(SOUND_STREAM_NARRATOR, gIntroDuckLevel);
        if (STREAM_Requests(SOUND_STREAM_AMBIENCE) < 4) {
            SetAudioUpdateState(PREGAME_UPDATE);
        }
        break;
    case PREGAME_UPDATE:
    case PRERACE_UPDATE:
        if (STREAM_Requests(SOUND_STREAM_AMBIENCE) < 2) {
            int piece = (SndRand() & 0x7FFF) * 8 / 0x7FFF + 8;
            if (gGameData.Roster.Course == kVenueUntracked || gGameData.Roster.Course == kVenueMesablanca ||
                gGameData.Roster.Course == kVenueTokyoMegaplex || gGameData.Roster.Course == kVenueAlaska) {
                piece = NextAmbiencePiece++;
                if (NextAmbiencePiece >= 16) {
                    NextAmbiencePiece = 8;
                }
            }
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 0, piece, 0);
        }
        break;
    case PRECOUNT_UPDATE:
        break;
    case INGAME_UPDATE: {
        SayWaitingIntro(this); // ONLINE
        // The music follows the rider's place in the race, or the boost bar if they ride alone.
        int numRiders = cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated;
        if (numRiders >= 2) {
            int level = 99 - (GetFocusRider(-1)->RaceRanking - 1) * 99 / (numRiders - 1);
            level = SNDOPTS_MAX(SNDOPTS_MIN(level, 99), 0);
            SetControl(level);
        } else if (gGameData.Roster.Course != kVenueTrickTutorial) {
            float boost = GetFocusRider(-1)->BoostPowerBar * 1.5f;
            float level = SNDOPTS_FMAX(SNDOPTS_MIN(boost, 1.0f), 0.0f);
            SetControl(EA::Math::floatToInt(level * 99.0f));
        }
        PlayHistoryUpdate();
        break;
    }
    }
}

// Descriptive name: loads the sound bank that the entry `key` of the bank list names, if the entry just read, id, is
// that one. The loads of a race and of the front end use it 8 times.
#define LOAD_LISTED_BANK(banks, id, key, base, name, file, bank) \
    if (!stricmp_(id, key)) { \
        banks.AssignString(key, name); \
        sprintf(file, "%s%s", base, name); \
        BANK_SyncLoad(bank, file, 0); \
    }

void cBXAudio::fadeOutMusic()
{
    MUSIC_FadeOut(1.0f);
}

int cBXAudio::isNarratorDone()
{
    return STREAM_Requests(SOUND_STREAM_NARRATOR) == 0;
}

void cBXAudio::StopMusicAndSpeech()
{
    MUSIC_Pause();
    ASYNCSYS_CancelAll();
    ClearAndPurge(SPEECH_NARRATOR);
    LinesSaid = 0;
    ScriptEventsOn = 1;
}

void cBXAudio::BeginWind()
{
    if (!mWindPlaying) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Wind);
        OPTS_VolControl(&mWindVolume);
        OPTS_CloseOnEnd(false);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleWind));
        SFX_End();
        mWindPlaying = 1;
    }
}

void cBXAudio::EndWind()
{
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleWind));
    mWindVolume = 0.0f;
    mWindPlaying = 0;
}

// The sound of the surface that the rider is on, a tSoundSurface. The surfaces 6, 7, 8, 11 and 20 have no name.
int cBXAudio::Surface(cBoarder* rider)
{
    int surface;
    if (rider->MotionState == MS_Railslide) {
        surface = RailSurface;
    } else {
        surface = rider->SurfaceType;
    }
    switch (surface) {
    case eST_Reset:
    case eST_Snow_Powder:
    case eST_Snow_DeepPowder:
        return SOUND_SURFACE_POWDER;
    case eST_Undefined:
    case eST_Snow_Packed:
    case 7:
    case 8:
    case 20:
        return SOUND_SURFACE_PACK;
    case eST_Snow_Loose:
        return SOUND_SURFACE_LOOSE;
    case eST_Ice_Surface:
    case 6:
        return SOUND_SURFACE_ICE;
    case eST_Rock_Surface:
    case eST_Rock_WipeOut:
    case 11:
        return SOUND_SURFACE_ROCK;
    case eST_Wood_Surface:
        return SOUND_SURFACE_WOOD;
    case eST_Metal_Surface:
        return SOUND_SURFACE_METAL;
    case eST_Glass_Surface:
        return SOUND_SURFACE_GLASS;
    case eST_Chute:
    case eST_Chute_Plain:
        return SOUND_SURFACE_CHUTE;
    }
    return SOUND_SURFACE_PACK;
}

void cBXAudio::SetAudioUpdateState(int state)
{
    if (mAudioUpdateState != state) {
        mAudioUpdateState = state;
    }
}

int cBXAudio::CameraInRange(const t4Vector& Pos, float Dist)
{
    float rangeSq = Dist * 100.0f;
    rangeSq *= rangeSq;
    for (int view = 0; view < GetNumViews(); view++) {
        t4vect* camera = GetCameraPos(view);
        t3Vector offset(camera->Vector.X - Pos.Vector.X, camera->Vector.Y - Pos.Vector.Y,
                        camera->Vector.Z - Pos.Vector.Z);
        if (offset.Vector.X * offset.Vector.X + offset.Vector.Y * offset.Vector.Y + offset.Vector.Z * offset.Vector.Z <
            rangeSq) {
            return view;
        }
    }
    return -1;
}

int cBXAudio::InCameraView(const t4Vector& Pos, float Dist)
{
    float rangeSq = Dist * 100.0f;
    rangeSq *= rangeSq;
    for (int view = 0; view < GetNumViews(); view++) {
        t4vect* camera = GetCameraPos(view);
        t3Vector offset(camera->Vector.X - Pos.Vector.X, camera->Vector.Y - Pos.Vector.Y,
                        camera->Vector.Z - Pos.Vector.Z);
        if (offset.Vector.X * offset.Vector.X + offset.Vector.Y * offset.Vector.Y + offset.Vector.Z * offset.Vector.Z <
                rangeSq &&
            offset.Vector.Z > 0.0f) {
            return 1;
        }
    }
    return 0;
}

int cBXAudio::GetClosestCamera(t4vect* Pos)
{
    if (GetNumViews() == 1) {
        return 0; // ONLINE: there is no other
    }
    const t4Vector& pos = *static_cast<t4Vector*>(Pos);
    int closest = 0;
    float best = 0.0f;
    for (int view = 0; view < GetNumViews(); view++) { // ONLINE: of any number, where the game has two
        t3Vector to = asVector3(*static_cast<t4Vector*>(GetCameraPos(view)) - pos);
        float distance = to.Vector.X * to.Vector.X + to.Vector.Y * to.Vector.Y + to.Vector.Z * to.Vector.Z;
        if (view == 0 || distance < best) {
            closest = view;
            best = distance;
        }
    }
    return closest;
}

int cBXAudio::GetClosestCamera(const cBoarder* rider)
{
    if (cAppMan::TheAppMan->Game == 0) {
        return 0;
    }
    if (rider->Driver == kDriver_Player) {
        return rider->ViewIndex;
    }
    if (GetNumViews() == 1) {
        return 0;
    }
    return GetClosestCamera(const_cast<t4vect*>(static_cast<const t4vect*>(&rider->Position)));
}

void cBXAudio::BeginChatter(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_BOARD, 0);
        OPTS_Vol(0);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleChatter));
        OPTS_Ptr(rider);
        OPTS_Viewport(GetClosestCamera(rider));
        OPTS_Radius(kRiderSoundRadius, -1.0f);
        OPTS_CloseOnEnd(false);
        SFX_End();
    }
}

void cBXAudio::BeginGlide(cBoarder* rider, int surface)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_BOARD, surface * kBoardSoundsPerSurface + kBoardSound_PlayerGlide);
        OPTS_Vol(0);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleGlide));
        OPTS_Ptr(rider);
        OPTS_Viewport(GetClosestCamera(rider));
        OPTS_CloseOnEnd(false);
        OPTS_Radius(kRiderSoundRadius, -1.0f);
        SFX_End();
    } else {
        SFX_Begin(SOUND_BANK_BOARD, surface * kBoardSoundsPerSurface + kBoardSound_AIGlide);
        OPTS_Vol(0);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleAIGlide));
        OPTS_CloseOnEnd(false);
        OPTS_Ptr(rider);
        OPTS_Radius(50.0f, -1.0f);
        SFX_End();
    }
}

void cBXAudio::BeginCarve(cBoarder* rider, int surface)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_BOARD, surface * kBoardSoundsPerSurface + kBoardSound_Carve);
        OPTS_Vol(0);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleCarve));
        OPTS_CloseOnEnd(false);
        OPTS_Ptr(rider);
        OPTS_Viewport(GetClosestCamera(rider));
        OPTS_Radius(kRiderSoundRadius, -1.0f);
        SFX_End();
    }
}

void cBXAudio::BeginAllRiderSound()
{
    StopAllRiderSounds();
    for (int i = 0; i < cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated; i++) {
        BeginRiderSound(cAppMan::TheAppMan->Game->getRider(i));
    }
    mWindVolume = 0.0f;
}

void cBXAudio::BeginRiderSound(cBoarder* rider)
{
    int state = rider->MotionState;
    int surface = Surface(rider);
    rider->SoundMotionState = state;
    rider->GlideSurface = surface;
    rider->CarveSurface = surface;
    BeginChatter(rider);
    BeginGlide(rider, surface);
    BeginCarve(rider, surface);
}

void cBXAudio::StopAllRiderSounds()
{
    EndWind();
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleChatter));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleGlide));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleAIGlide));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleCarve));
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleWipeoutSlide));
    UberEndingPending = 0;
    UberExpirePending = 0;
    UberLandedPending = 0;
    MaxPowerRider = 0;
}

// Descriptive name: the path of the board sound programs' .inf file.
extern const char* kpBoardSoundFilename;

// Loads the programs of the glide, AI glide and carve sounds for each of the ten surfaces.
void cBXAudio::LoadBoardPrograms()
{
    FileParser file(kpBoardSoundFilename, MEMF_FROMTOP);
    freeBoardPrograms(this);
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_PACK], &file, "PACK", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_POWDER], &file, "POWDER", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_LOOSE], &file, "LOOSE", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_ICE], &file, "ICE", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_METAL], &file, "METAL", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_WOOD], &file, "WOOD", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_RAIL], &file, "RAIL", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_ROCK], &file, "ROCK", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_GLASS], &file, "GLASS", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_CHUTE], &file, "CHUTE", "GLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_PACK], &file, "PACK", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_POWDER], &file, "POWDER", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_LOOSE], &file, "LOOSE", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_ICE], &file, "ICE", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_METAL], &file, "METAL", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_WOOD], &file, "WOOD", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_RAIL], &file, "RAIL", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_ROCK], &file, "ROCK", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_GLASS], &file, "GLASS", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_CHUTE], &file, "CHUTE", "AIGLIDE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_PACK], &file, "PACK", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_POWDER], &file, "POWDER", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_LOOSE], &file, "LOOSE", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_ICE], &file, "ICE", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_METAL], &file, "METAL", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_WOOD], &file, "WOOD", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_RAIL], &file, "RAIL", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_ROCK], &file, "ROCK", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_GLASS], &file, "GLASS", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_CHUTE], &file, "CHUTE", "CARVE");
}

// Descriptive name: the path of the crowd sounds' .INF file, as SSX 3's kpCrowdConfigFilename.
extern const char* kpCrowdConfigFilename;
// Descriptive name: The path of the crowd chants' .INF file.
extern const char* kpChantConfigFilename;

// Descriptive name: a letter in upper case.
static inline char toUpper(char c)
{
    if (c >= 'a' && c <= 'z') {
        return c - 0x20;
    }
    return c;
}

// Sets a course's sound up: its volume levels, the riders' speech and the announcer, the music, the banks its section
// of the bank list names and the crowd.
void cBXAudio::InGameLoad()
{
    if (ScriptSpeechReady) {
        PurgeScriptSpeech();
    }
    char track[0x40];
    strcpy(track,
        getModelEntryName(&cAppMan::TheAppMan->ModelNames, cAppMan::TheAppMan->Game->CourseIndex));
    int i;
    for (i = 0; track[i]; i++) {
        track[i] = toUpper(track[i]);
    }
    FileParser levels(kpAudioConfigFilename, MEMF_FROMTOP);
    ReadVolumeScaling(&levels, "IGLEVELSCALING", track);
    i = kMaxSoundRiders - 1; // ONLINE: 5 in the game
    MenuSoundHandle = -1;
    ClearBankUse();
    while (i >= 0) {
        RiderSoundHandles[i] = -1;
        i--;
    }
    SPEECH_Init();
    SPEECH_CreateChannel(SPEECH_CHARACTER, SOUND_STREAM_CHARACTER, "CHARSPCH",
                         GetCurrAppliedVolumePtr(keVolumeControl_Character), -1);
    SPEECH_LoadConfig(SPEECH_CHARACTER, "ANIM");
    ASYNCSYS_Init(0, 0);
    SPEECH_CreateChannel(SPEECH_NARRATOR, SOUND_STREAM_NARRATOR, "NARR",
                         GetCurrAppliedVolumePtr(keVolumeControl_PA), 2);
    switch (gGameData.Roster.Course) {
    case kVenueGaribaldi:
    case kVenueSnowdream:
    case kVenueElysiumAlps:
    case kVenueMesablanca:
    case kVenueMerquryCity:
    case kVenueAlohaIceJam:
    case kVenuePipedream:
    case kVenueTokyoMegaplex:
    case kVenueBigAirDome:
    case kVenueTrickTutorial:
    case kVenueAlaska:
    default: // ONLINE: other games' courses
        SPEECH_LoadConfig(SPEECH_NARRATOR, "MC");
        break;
    case kVenueUntracked:
        // ONLINE: raced here, which it never is in the game
        if (gGameData.Roster.Mode != kGameModePracticeFreeride) {
            SPEECH_LoadConfig(SPEECH_NARRATOR, "MC");
            SPEECH_LoadConfig(SPEECH_NARRATOR, "FE"); // the course's introduction, see SayEventStart
        }
        break;
    }
    LoadBoardPrograms();
    SetSectionSongs(track);

    char path[0x60];
    NumBankNames = 0;
    FileParser banks(kpSoundBankConfigFilename, MEMF_FROMTOP);
    banks.rewind();
    if (banks.FindSection("GLOBAL")) {
        while (!banks.IsEOF()) {
            banks.GetName();
            banks.AssignString("BASEPATH", path);
        }
    }
    banks.rewind();
    char* section;
    while ((section = banks.FindNextSection()) != 0) {
        if (strstr(section, track)) {
            char base[0x80];
            char name[0x60];
            char file[0x100]; // ONLINE: 0x40 in the game, here and in the two below
            strcpy(base, path);
            while (!banks.IsEOF()) {
                char* id = banks.GetName();
                banks.AssignString("BASEPATH", base);
                LOAD_LISTED_BANK(banks, id, "MAIN", base, name, file, SOUND_BANK_MAIN)
                else LOAD_LISTED_BANK(banks, id, "BOARD", base, name, file, SOUND_BANK_BOARD)
                else LOAD_LISTED_BANK(banks, id, "BANK", base, name, file, SOUND_BANK_TRACK)
                else LOAD_LISTED_BANK(banks, id, "CROWD", base, name, file, SOUND_BANK_CROWD)
                else LOAD_LISTED_BANK(banks, id, "AUX", base, name, file, SOUND_BANK_AUX)
                else LOAD_LISTED_BANK(banks, id, "TRICKY", base, name, file, SOUND_BANK_TRICKY)
                else if (!stricmp_(id, "SWAP")) {
                    banks.AssignString("SWAP", name);
                    sprintf(file, "%s%s", base, name);
                    if (NumBankNames < MAX_AMBIENCE_BANKS) {
                        snprintf(BankNames[NumBankNames++], BANK_NAME_SIZE, "%s", file);
                    }
                }
            }
        }
    }
    BANK_AllocMem(SOUND_BANK_SWAP, 100 * 1024, 0, 0);
    BANK_AllocMem(SOUND_BANK_MUSIC, 550 * 1024, 0, 0);
    BANK_ShareBank(SOUND_BANK_MUSIC + 1, SOUND_BANK_MUSIC);
    BANK_ShareBank(SOUND_BANK_MUSIC + 2, SOUND_BANK_MUSIC);
    BANK_ShareBank(SOUND_BANK_MUSIC + 3, SOUND_BANK_MUSIC);
    CROWD_Init(kpCrowdConfigFilename, track, GetNumViews(), 3);
    LoadAmbienceNames(kpChantConfigFilename);
    LoadNarratorBreakpoints(track);
}

// ONLINE: for a race by another game's rules, where only the riders' voices are from here: InGameLoad's and InGameDeInit's
// parts for them.
void cBXAudio::VoicesLoad()
{
    FileParser levels(kpAudioConfigFilename, MEMF_FROMTOP);
    ReadVolumeScaling(&levels, "IGLEVELSCALING", "");
    MenuSoundHandle = -1;
    for (int i = 0; i < kMaxSoundRiders; i++) {
        RiderSoundHandles[i] = -1;
    }
    SPEECH_Init();
    SPEECH_CreateChannel(SPEECH_CHARACTER, SOUND_STREAM_CHARACTER, "CHARSPCH",
                         GetCurrAppliedVolumePtr(keVolumeControl_Character), -1);
    SPEECH_LoadConfig(SPEECH_CHARACTER, "ANIM");
    ASYNCSYS_Init(0, 0);
}

void cBXAudio::AnnouncerLoad(int course) // ONLINE: of InGameLoad and InGameInit
{
    SPEECH_CreateChannel(SPEECH_NARRATOR, SOUND_STREAM_NARRATOR, "NARR", GetCurrAppliedVolumePtr(keVolumeControl_PA), 2);
    SPEECH_LoadConfig(SPEECH_NARRATOR, "MC");
    if (course == kVenueUntracked) {
        SPEECH_LoadConfig(SPEECH_NARRATOR, "FE");
    }
    SpeechAmountLimit = 9;
    LinesSaid = 0;
}

void cBXAudio::VoicesDeInit()
{
    MONITOR_DestroyAll();
    BANKMONITOR_DestroyAll();
    ASYNCSYS_CancelAll();
    ASYNCSYS_DeInit();
    SPEECH_Deinit();
}

void cBXAudio::InGameInit()
{
    ScriptEventsOn = 1;
    DuckToStream(SOUND_STREAM_NONE, 1.0f);
    ResumeAudio();
    // Outside of a replay it skips up to 21 songs, so that the music isn't the same every time.
    if (cAppMan::TheAppMan->Game->Replay && cAppMan::TheAppMan->Game->Replay->Loaded) {
        SetAudioUpdateState(INGAME_UPDATE);
    } else if (gGameData.Roster.Mode == kGameModeLesson) {
        int numSkipped = (SndRand() & 0x7FFF) * 21 / 0x7FFF;
        for (int i = 0; i < numSkipped; i++) {
            MUSIC_NextSong();
        }
        PlayReplayMusic();
        SetControl(BXrand() % 100);
        SetAudioUpdateState(INGAME_UPDATE);
    } else {
        int numSkipped = (SndRand() & 0x7FFF) * 21 / 0x7FFF;
        for (int i = 0; i < numSkipped; i++) {
            MUSIC_NextSong();
        }
        PlayReplayMusic();
        MUSIC_Pause();
        StartAmbience(0);
        SetAudioUpdateState(MUSIC_UPDATE);
    }
    SpeechAmountLimit = 10;
    for (int i = 0; i < cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated; i++) {
        cBoarder* rider = cAppMan::TheAppMan->Game->getRider(i);
        if (rider->Driver == kDriver_Player) {
            int rank = rider->Entry->Rank;
            if (rank < SpeechAmountLimit) {
                SpeechAmountLimit = 10 - rank;
            }
        }
    }
    LinesSaid = 0;
    SpeechAmountLimit--;
    for (int i = 0; i < 4; i++) {
        NumCheckpoints[i] = 0;
    }
    EventStartTick = 0;
    STREAM_Update();
}

void cBXAudio::InGameDeInit()
{
    SetAudioUpdateState(DEFAULT_UPDATE);
    StopAmbience();
    MUSIC_Stop();
    StopAllRiderSounds();
    MONITOR_DestroyAll();
    BANKMONITOR_DestroyAll();
    STREAM_Destroy(SOUND_STREAM_AMBIENCE);
    ASYNCSYS_CancelAll();
    if (mBusy) {
        TIMER_waitticks(2);
        ASYNCSYS_CancelAll();
    }
    if (MenuSoundHandle >= 0) {
        BANKMONITOR_StopHandle(MenuSoundHandle, 0.0f, MONITOR_BANK); // ONLINE: nobody waits for it
    }
    int bank;
    for (bank = 0; bank < SOUND_BANK_COUNT; bank++) {
        if (bank != SOUND_BANK_LOADING) {
            BANK_UnLoad(bank);
        }
    }
    BANK_DeallocMem(SOUND_BANK_SWAP);
    for (bank = 1; bank < MAX_ACTIVE_SONGS; bank++) {
        BANK_UnshareBank(SOUND_BANK_MUSIC + bank);
    }
    BANK_DeallocMem(SOUND_BANK_MUSIC);
    BANK_UnLoad(SOUND_BANK_MAIN);
    ASYNCSYS_DeInit();
    SPEECH_Deinit();
    ResumeAudio();
    StopAllRiderSounds();
    freeBoardPrograms(this);
    FreeNarratorBreakpoints(this);
    LinesSaid = 0;
    ScriptEventsOn = 0;
}

void cBXAudio::InGamePurge()
{
    CROWD_Free();
    if (ScriptSpeechReady) {
        PurgeScriptSpeech();
    }
    ResumeAudio();
}

void cBXAudio::RestartEvent()
{
    DuckToStream(SOUND_STREAM_NONE, 1.0f);
    SetAudioUpdateState(PRECOUNT_UPDATE);
    StopAllRiderSounds();
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBankSys::Play2DCallback));
    BANKMONITOR_DestroyAll();
    StopAmbience();
    gpBXAudio->STREAM_Purge(SOUND_STREAM_AMBIENCE);
    gpBXAudio->ClearAndPurge(SPEECH_NARRATOR);
    gpBXAudio->ClearAndPurge(SPEECH_CHARACTER);
    gpBXAudio->STREAM_SetBaseVolume(SOUND_STREAM_AMBIENCE, 127);
    gpBXAudio->STREAM_SetBaseVolume(SOUND_STREAM_NARRATOR, 127);
    gpBXAudio->STREAM_SetBaseVolume(SOUND_STREAM_CHARACTER, 127);
    EndMusicEvent();
    StopTunnelAmbience();
    ResumeAudio();
    if (gGameData.Roster.Mode != kGameModeLesson) {
        MUSIC_Stop();
        int count = (SndRand() & 0x7FFF) * 21 / 0x7FFF;
        for (int i = 0; i < count; i++) {
            MUSIC_NextSong();
        }
        PlayReplayMusic();
        MUSIC_Pause();
    }
    switch (gGameData.Roster.Mode) {
    case kGameModeCircuitRace:
    case kGameModeCircuitShowoff:
        SetAudioUpdateState(MUSIC_UPDATE);
        StartAmbience(1);
        break;
    }
    if (mTurboRef > 0) {
        BANKMONITOR_StopHandle(mTurboHandle, 0.0f, MONITOR_BANK);
    }
    mTurboRef = 0;
    PlayHistoryTimeout(1);
    PlayHistoryAdd(1, 0, mCounter + 3000, 0);
    LinesSaid &= ~(LINE_SAID_RESULT | LINE_SAID_RESULTS_SCREEN);
    for (int i = 0; i < 4; i++) {
        NumCheckpoints[i] = 0;
    }
}

// Sets a control's volume (0 to 1) and reapplies it.
void cBXAudio::SetCurrVolume(int control, float volume)
{
    volume = SNDOPTS_MIN(volume, 1.0f) < 0.0f ? 0.0f : SNDOPTS_MIN(volume, 1.0f);
    tSoundVolume& pCurrVolume = mSoundVolume[control];
    switch (control) {
    case keVolumeControl_Master:
        pCurrVolume.setVolume = volume;
        pCurrVolume.curVolume = volume;
        SNDmastervol(static_cast<char>(pCurrVolume.appliedVolume * 127.0f));
        break;
    case keVolumeControl_Music:
        pCurrVolume.setVolume = volume;
        pCurrVolume.curVolume = volume * gMusicScaling;
        updateVolume();
        break;
    case keVolumeControl_PA:
        pCurrVolume.setVolume = volume;
        pCurrVolume.curVolume = volume * gPASpchScaling;
        break;
    case keVolumeControl_Character:
        pCurrVolume.setVolume = volume;
        pCurrVolume.curVolume = volume * gCharSpchScaling;
        break;
    case keVolumeControl_SFX:
        pCurrVolume.setVolume = volume;
        pCurrVolume.curVolume = volume * gSFXScaling;
        break;
    case keVolumeControl_Jukebox:
        pCurrVolume.setVolume = volume;
        pCurrVolume.curVolume = volume * gJukeboxScaling;
        break;
    case keVolumeControl_Uber:
        pCurrVolume.setVolume = volume;
        pCurrVolume.curVolume = volume * gUberScaling;
        break;
    }
    pCurrVolume.appliedVolume = pCurrVolume.curVolume * mDuckLevel[control];
}

float cBXAudio::GetCurrSetVolume(int control)
{
    return mSoundVolume[control].setVolume;
}

float* cBXAudio::GetCurrAppliedVolumePtr(int control)
{
    return &mSoundVolume[control].appliedVolume;
}

float* cBXAudio::GetCurrSetVolumePtr(int control)
{
    return &mSoundVolume[control].setVolume;
}

void cBXAudio::IncCurrVolume(int control)
{
    SetCurrVolume(control, mSoundVolume[control].setVolume + 1.0f / VOLUME_STEPS);
}

void cBXAudio::DecCurrVolume(int control)
{
    SetCurrVolume(control, mSoundVolume[control].setVolume - 1.0f / VOLUME_STEPS);
}

void cBXAudio::DuckVolume(unsigned int duck, float finalLevel, float time)
{
    if (time != 0.0f) {
        mCurDuck = duck;
        mDuckFinalValue = finalLevel;
        mDuckStep = (finalLevel - mDuckCurValue) / time / 60.0f;
        if (mDuckStep != 0.0f) {
            mDucking = 1;
        }
    }
}

void cBXAudio::UpdateDuck()
{
    if (mDucking) {
        mDuckCurValue += mDuckStep;
        if (mDuckStep < 0.0f) {
            if (mDuckCurValue < mDuckFinalValue) {
                mDuckCurValue = mDuckFinalValue;
                mDucking = 0;
            }
        } else {
            if (mDuckFinalValue < mDuckCurValue) {
                mDuckCurValue = mDuckFinalValue;
                mDucking = 0;
            }
        }
        if (mCurDuck == DUCK_FOR_SFX) {
            applyDuck(this, keVolumeControl_Music, mDuckCurValue);
            applyDuck(this, keVolumeControl_PA, mDuckCurValue);
            applyDuck(this, keVolumeControl_Character, mDuckCurValue);
            applyDuck(this, keVolumeControl_Jukebox, mDuckCurValue);
        } else if (mCurDuck == DUCK_FOR_MUSIC) {
            applyDuck(this, keVolumeControl_PA, mDuckCurValue);
            applyDuck(this, keVolumeControl_Character, mDuckCurValue);
            applyDuck(this, keVolumeControl_SFX, mDuckCurValue);
            applyDuck(this, keVolumeControl_Jukebox, mDuckCurValue);
        } else if (mCurDuck == DUCK_FOR_SPEECH) {
            applyDuck(this, keVolumeControl_Music, mDuckCurValue);
            applyDuck(this, keVolumeControl_SFX, mDuckCurValue);
            applyDuck(this, keVolumeControl_Jukebox, mDuckCurValue);
            applyDuck(this, keVolumeControl_Uber, mDuckCurValue);
        } else if (mCurDuck == DUCK_FOR_PA) {
            applyDuck(this, keVolumeControl_Music, mDuckCurValue);
            applyDuck(this, keVolumeControl_Character, mDuckCurValue);
            applyDuck(this, keVolumeControl_SFX, mDuckCurValue);
            applyDuck(this, keVolumeControl_Jukebox, mDuckCurValue);
            applyDuck(this, keVolumeControl_Uber, mDuckCurValue);
        } else if (mCurDuck == DUCK_FOR_CHARACTER) {
            applyDuck(this, keVolumeControl_Music, mDuckCurValue);
            applyDuck(this, keVolumeControl_PA, mDuckCurValue);
            applyDuck(this, keVolumeControl_SFX, mDuckCurValue);
            applyDuck(this, keVolumeControl_Jukebox, mDuckCurValue);
            applyDuck(this, keVolumeControl_Uber, mDuckCurValue);
        }
    }
}

void cBXAudio::SetSpeechAmount(float amount)
{
    SpeechAmount = SNDOPTS_MIN(amount, 1.0f) < 0.0f ? 0.0f : SNDOPTS_MIN(amount, 1.0f);
}

void cBXAudio::SetArcadeSFX(int setting)
{
    setArcadeSFXSetting(setting);
}

void cBXAudio::setArcadeSFXSetting(int setting)
{
    mArcadeSFX = static_cast<tArcadeSFX>(setting);
}

eSOUNDMANAGER_SETMODE cBXAudio::SetMode(eSOUNDDEF_MODE mode)
{
    eSOUNDMANAGER_SETMODE result = cSoundSys::SetMode(mode);
    if (result == keSOUNDMANAGER_SETMODE_SUCCESS) {
        mAudioMode = mode;
    }
    return result;
}

void cBXAudio::IncSpeechAmount()
{
    SetSpeechAmount(SpeechAmount + 1.0f / VOLUME_STEPS);
}

void cBXAudio::DecSpeechAmount()
{
    SetSpeechAmount(SpeechAmount - 1.0f / VOLUME_STEPS);
}

void cBXAudio::PlayMenuSelect()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Bend(SOUND_BEND_NONE + 28);
    MenuSoundHandle = SFX_End();
}

void cBXAudio::PlayMenuMove()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    MenuSoundHandle = SFX_End();
}

void cBXAudio::PlayMenuBack()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Bend(SOUND_BEND_NONE - 40);
    MenuSoundHandle = SFX_End();
}

void cBXAudio::StartPreraceAmbience()
{
    SetAudioUpdateState(PRERACE_UPDATE);
}

void cBXAudio::EndPreraceAmbience()
{
    if (AmbiencePlaying) {
        STREAM_Purge(SOUND_STREAM_AMBIENCE);
        STREAM_Queue(SOUND_STREAM_AMBIENCE, 1000, 16, 0);
        AmbiencePlaying = 0;
    }
    SetAudioUpdateState(PRECOUNT_UPDATE);
}

// Descriptive name: the path of the track ambience .inf file.
extern const char* kpTrackAmbienceFilename;

// Descriptive name: a letter in lower case.
static inline char toLower(char c)
{
    if (static_cast<unsigned int>(c - 'A') < 26) {
        return c + 0x20;
    }
    return c;
}

// Opens the stream of the ambience file listed for the current track, and queues its first pieces.
void cBXAudio::StartAmbience(int restart)
{
    int i;
    char trackName[0x40];
    strcpy(trackName,
        getModelEntryName(&cAppMan::TheAppMan->ModelNames, cAppMan::TheAppMan->Game->CourseIndex));
    for (i = 0; trackName[i]; i++) {
        trackName[i] = toLower(trackName[i]);
    }
    FileParser file(kpTrackAmbienceFilename, MEMF_FROMTOP);
    char path[0x60];
    char value[0x40];
    int found = 0;
    char* section;
    while ((section = file.FindNextSection()) != 0) {
        for (i = 0; section[i]; i++) {
            section[i] = toLower(section[i]);
        }
        if (strstr(trackName, section) && !file.IsEOF()) {
            if (stricmp_(file.GetName(), "SONG") == 0) {
                found = 1;
                file.AssignString("SONG", value);
                snprintf(path, sizeof(path), "data/audio/%s", value);
            }
            break;
        }
    }
    if (!found) {
        return;
    }
    STREAM_Create(SOUND_STREAM_AMBIENCE, GetCurrAppliedVolumePtr(keVolumeControl_Music), MEMF_FROMTOP, 220 * 1024);
    STREAM_SetBigFile(SOUND_STREAM_AMBIENCE, path);
    NextAmbiencePiece = 0;
    if (gGameData.Roster.Course != kVenueUntracked && gGameData.Roster.Course != kVenueMesablanca &&
        gGameData.Roster.Course != kVenueTokyoMegaplex &&
        gGameData.Roster.Course != kVenueAlaska) {
        // The opening (0), one of the pieces 1 to 3 and two of 4 to 7. UpdateAudio goes on with 8 to 15 until the race.
        if (!restart) {
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 1000, 0, 0);
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 1000, (SndRand() & 0x7FFF) * 3 / 0x7FFF + 1, 0);
            for (i = 0; i < 2; i++) {
                STREAM_Queue(SOUND_STREAM_AMBIENCE, 1000, (SndRand() & 0x7FFF) * 4 / 0x7FFF + 4, 0);
            }
        } else {
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 1000, (SndRand() & 0x7FFF) * 4 / 0x7FFF + 4, 0);
        }
    }
    AmbiencePlaying = 1;
}

void cBXAudio::StopAmbience()
{
    STREAM_Destroy(SOUND_STREAM_AMBIENCE);
    SPEECH_SetSync(SPEECH_NARRATOR, 0);
    if (AmbienceMem) {
        REAL__MEM_free(AmbienceMem);
    }
    AmbienceMem = 0;
    AmbiencePlaying = 0;
}

void cBXAudio::PlayReplayMusic()
{
    int bank = getCurrentSongIndex() + SOUND_BANK_MUSIC;
    MUSIC_Play(0, bank, GetCurrAppliedVolumePtr(keVolumeControl_Music));
    sendUrgentEvent(RACE_MUSIC_START);
    SetControl(80);
}

void cBXAudio::StartEvent()
{
    mAudioPaused = 0;
    DuckToStream(SOUND_STREAM_NONE, 1.0f);
    SetAudioUpdateState(INGAME_UPDATE);
    StopAllRiderSounds();
    StopAmbience();
    if (gGameData.Roster.Mode == kGameModeLesson) {
        SetControl(BXrand() % 100);
    } else {
        if (ReplayMode()) {
            PlayReplayMusic();
        }
        MUSIC_Resume();
    }
    BeginAllRiderSound();
    SayEventStart(this);
    EventStartTick = cAppMan::TheAppMan->Game->AI->Tick;
}

void cBXAudio::UpdateCrowdAnticipation(int viewport)
{
    CROWD_StopAnticipate(viewport);
    cBoarder* rider = GetFocusRider(viewport);
    if (rider->MotionState == MS_Air && rider->AirPredictor.getTotalAirTime() > 2.0f) {
        CROWD_StartAnticipate(viewport);
    }
}

void cBXAudio::PauseAudio()
{
    if (!mAudioPaused) {
        mAudioPaused = 1;
        MenuSoundHandle = -1;
        cMonitor::mPaused = 1;
        BANKMONITOR_Pause();
        MUSIC_Pause();
        STREAM_Pause();
    }
}

void cBXAudio::PlayPauseSound()
{
    SFX_Play2D(SOUND_BANK_MAIN, kRaceSound_Pause);
}

void cBXAudio::ResumeAudio()
{
    if (mAudioPaused) {
        mAudioPaused = 0;
        STREAM_Resume();
        MUSIC_Resume();
        BANKMONITOR_Resume();
        cMonitor::mPaused = 0;
        BANKMONITOR_CameraChange();
    }
}

int cBXAudio::PlayHistoryExists(int instance)
{
    int used = mPlayHistory.Used();
    for (int i = 0; i < used; i += 4) {
        if (instance == mPlayHistory.Peek(i)) {
            int handle = mPlayHistory.Peek(i + 1);
            if (handle == 0 || BANKMONITOR_GetHandle(handle, MONITOR_BANK)) {
                return 1;
            }
        }
    }
    return 0;
}

void cBXAudio::PlayHistoryUpdate()
{
    int count = mPlayHistory.Used() >> 2;
    for (int i = 0; i < count; i++) {
        int instance = mPlayHistory.Pop();
        int handle = mPlayHistory.Pop();
        int time = mPlayHistory.Pop();
        int stop = mPlayHistory.Pop();
        if (handle < 0) {
            continue;
        }
        if (handle != 0 && !BANKMONITOR_GetHandle(handle, MONITOR_BANK)) {
            continue;
        }
        if (mCounter < time) {
            mPlayHistory.Push(instance);
            mPlayHistory.Push(handle);
            mPlayHistory.Push(time);
            mPlayHistory.Push(stop);
        } else if (stop) {
            BANKMONITOR_StopHandle(handle, 0.0f, MONITOR_BANK);
        }
    }
}

void cBXAudio::PlayHistoryAdd(int instance, int handle, int time, int stop)
{
    if (mPlayHistory.Full()) {
        mPlayHistory.Pop();
        BANKMONITOR_StopHandle(mPlayHistory.Pop(), 0.0f, MONITOR_BANK);
        mPlayHistory.Pop();
        mPlayHistory.Pop();
    }
    mPlayHistory.Push(instance);
    mPlayHistory.Push(handle);
    mPlayHistory.Push(time);
    mPlayHistory.Push(stop);
}

void cBXAudio::PlayHistoryTimeout(int instance)
{
    int count = mPlayHistory.Used(); // counts words, not entries of 4 words, as in the original
    for (int i = 0; i < count; i++) {
        int entryInstance = mPlayHistory.Pop();
        int handle = mPlayHistory.Pop();
        int time = mPlayHistory.Pop();
        int stop = mPlayHistory.Pop();
        if (instance == entryInstance) {
            if (stop) {
                BANKMONITOR_StopHandle(handle, 0.0f, MONITOR_BANK);
            }
        } else {
            mPlayHistory.Push(entryInstance);
            mPlayHistory.Push(handle);
            mPlayHistory.Push(time);
            mPlayHistory.Push(stop);
        }
    }
}

// Two riders bump into each other: louder the faster they go together.
void cBXAudio::RiderCollision(cBoarder* rider, cBoarder* other)
{
    const t4Vector& pos = rider->Position;
    if (CameraInRange(pos, kRiderSoundRadius) >= 0 && InCameraView(pos, kRiderSoundRadius) &&
        !PlayHistoryExists(rider->AIIndex + 100)) {
        t3Vector speed(rider->Velocity.x() + other->Velocity.x(), rider->Velocity.y() + other->Velocity.y(),
                       rider->Velocity.z() + other->Velocity.z());
        int vol = interpolateSoundCurve(kSoundCurve_RiderHit, static_cast<int>(~speed));
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_RiderHit);
        OPTS_Vol(vol);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Radius(kRiderSoundRadius, -1.0f);
        OPTS_Viewport(GetClosestCamera(&rider->Position));
        OPTS_Position(&rider->Position);
        int handle = SFX_End();
        PlayHistoryAdd(rider->AIIndex + 100, handle, mCounter + SOUND_REPEAT_DELAY, 0);
    }
}

void cBXAudio::WallCollision(cBoarder* rider)
{
    if (!PlayHistoryExists(rider->AIIndex + 100)) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_WallHit);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Radius(kRiderSoundRadius, -1.0f);
        OPTS_Viewport(GetClosestCamera(&rider->Position));
        OPTS_Position(&rider->Position);
        int handle = SFX_End();
        PlayHistoryAdd(rider->AIIndex + 100, handle, mCounter + SOUND_REPEAT_DELAY, 0);
    }
}

void cBXAudio::CountdownBeep()
{
    SFX_Play2D(SOUND_BANK_MAIN, kRaceSound_CountdownBeep);
}

void cBXAudio::Punch(cBoarder* puncher, cBoarder* victim)
{
    if (puncher->Driver == kDriver_Player || victim->Driver == kDriver_Player) {
        int now = cAppMan::TheAppMan->TimerTick;
        if (now - gLastPunchSoundTick > 30) {
            int patch = (SndRand() & 0x7FFF) * 2 / 0x7FFF + kRaceSound_Punch;
            SFX_Begin(SOUND_BANK_MAIN, patch);
            OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
            OPTS_Position(&puncher->Position);
            OPTS_Viewport(GetClosestCamera(puncher));
            SFX_End();
            gLastPunchSoundTick = now;
        }
    }
}

#define BXAUDIO_CLAMP(value, low, high) SNDOPTS_FMAX(SNDOPTS_MIN(value, high), low)
// Descriptive name: value of range, on a volume's scale of 0 to 127.
#define BXAUDIO_SCALE(value, range) \
    BXAUDIO_CLAMP(EA::Math::floatToInt(static_cast<float>((value) * 127 / (range))), 0, 127)

// Louder the harder the board digs in.
void cBXAudio::PlayLiftSound(cBoarder* rider)
{
    if (rider->Driver != kDriver_Player) {
        return;
    }
    int vol = BXAUDIO_CLAMP(BXAUDIO_SCALE(GetSlipSpeed(rider), 1000), 64, 127);
    SFX_Begin(SOUND_BANK_BOARD, Surface(rider) * kBoardSoundsPerSurface + kBoardSound_Lift);
    OPTS_Vol(vol);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Position(&rider->Position);
    OPTS_Viewport(GetClosestCamera(rider));
    SFX_End();
}

// The rider takes off: the speech's remarks and the crowd for a long jump, then the surface's sound.
void cBXAudio::Lift(cBoarder* rider, int isNaturalAir)
{
    float airTime = rider->AirPredictor.getTotalAirTime();
    if (airTime > 5.0f) {
        SayBigJump(rider, isNaturalAir);
    }
    SayJumpRemark(rider, isNaturalAir);
    int view = -1;
    if (ReplayMode()) {
        view = 0;
    } else if (rider->Driver == kDriver_Player) {
        view = rider->ViewIndex;
    }
    if (GetFocusRider(view) != rider) {
        return;
    }
    if (airTime > 2.0f) {
        CROWD_StartAnticipate(view);
    }
    if (airTime > 1.5f) {
        MUSIC_StartBeatMonitor(0);
    }
    int vol = BXAUDIO_CLAMP(BXAUDIO_SCALE(GetSlipSpeed(rider), 1000), 64, 127);
    SFX_Begin(SOUND_BANK_BOARD, Surface(rider) * kBoardSoundsPerSurface + kBoardSound_Lift);
    OPTS_Vol(vol);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Position(&rider->Position);
    OPTS_Viewport(GetClosestCamera(rider));
    SFX_End();
}

void cBXAudio::Land(cBoarder* rider, float trickPower)
{
    int view = -1;
    if (ReplayMode()) {
        view = 0;
    } else if (rider->Driver == kDriver_Player) {
        view = rider->ViewIndex;
    }
    if (GetFocusRider(view) == rider) {
        if (trickPower <= 0.0f) {
            CROWD_StopAnticipate(view);
        } else if (trickPower < 0.25f) {
            CROWD_PlayTrick(keCrowdIntensity_Low, view);
        } else if (trickPower < 0.65f) {
            CROWD_PlayTrick(keCrowdIntensity_Medium, view);
        } else {
            CROWD_PlayTrick(keCrowdIntensity_High, view);
        }
    }
    if (rider->Driver != kDriver_Player &&
        CameraInRange(rider->Position, kRiderSoundRadius) < 0) {
        return;
    }
    int curve = kSoundCurve_PlayerLand;
    if (rider->Driver != kDriver_Player) {
        curve = kSoundCurve_AILand;
    }
    int vol = interpolateSoundCurve(curve, static_cast<int>(rider->LastLandSpeed));
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    int patch;
    if (rider->Driver == kDriver_Player) {
        patch = Surface(rider) * kBoardSoundsPerSurface + kBoardSound_PlayerLand;
    } else {
        patch = Surface(rider) * kBoardSoundsPerSurface + kBoardSound_AILand;
    }
    SFX_Begin(SOUND_BANK_BOARD, patch);
    OPTS_Vol(vol);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Position(&rider->Position);
    OPTS_Viewport(GetClosestCamera(rider));
    SFX_End();
}

void cBXAudio::Wipeout(cBoarder* rider, float trickPower)
{
    int view = -1;
    if (ReplayMode()) {
        view = 0;
    } else if (rider->Driver == kDriver_Player) {
        view = rider->ViewIndex;
    }
    if (GetFocusRider(view) == rider) {
        if (trickPower <= 0.0f) {
            CROWD_StopAnticipate(view);
        } else if (trickPower < 0.25f) {
            CROWD_PlayFall(keCrowdIntensity_Low, view);
        } else if (trickPower < 0.65f) {
            CROWD_PlayFall(keCrowdIntensity_Medium, view);
        } else {
            CROWD_PlayFall(keCrowdIntensity_High, view);
        }
        SayWipeout(rider);
    }
}

void cBXAudio::MuteBoardSounds(cBoarder* rider)
{
    rider->setBoardSoundsMuted(1);
}

void cBXAudio::WipeoutHit(cBoarder* rider)
{
    SayHurt(rider);
    if (rider->Driver != kDriver_Player &&
        CameraInRange(rider->Position, kRiderSoundRadius) < 0) {
        return;
    }
    int vol = interpolateSoundCurve(kSoundCurve_Wipeout, static_cast<int>(rider->LastLandSpeed));
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    int patch;
    if (rider->WipeoutSurfaceType == eST_Snow_Powder || rider->WipeoutSurfaceType == eST_Snow_DeepPowder) {
        patch = kRaceSound_PowderHit;
    } else {
        patch = (SndRand() & 0x7FFF) * 3 / 0x7FFF + kRaceSound_Hit;
    }
    SFX_Begin(SOUND_BANK_MAIN, patch);
    OPTS_Vol(vol);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Position(&rider->Position);
    OPTS_Viewport(GetClosestCamera(rider));
    SFX_End();
}

void cBXAudio::WipeoutSlideStart(cWipeOutMotion* wipeout)
{
    if (wipeout->mWipeoutSlideHandle >= 0) {
        return;
    }
    if (wipeout->Driver != kDriver_Player &&
        CameraInRange(wipeout->Position, kRiderSoundRadius) < 0) {
        return;
    }
    int vol = interpolateSoundCurve(kSoundCurve_Wipeout, static_cast<int>(wipeout->LastLandSpeed));
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    wipeout->WipeoutSlideVol = vol;
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_WipeoutSlide);
    OPTS_Vol(vol);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    OPTS_Position(&wipeout->Position);
    OPTS_Viewport(GetClosestCamera(wipeout));
    OPTS_Ptr(wipeout);
    OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleWipeoutSlide));
    OPTS_CloseOnEnd(false);
    wipeout->mWipeoutSlideHandle = SFX_End();
}

// Silences the slide while the rider is off the ground, and lets it go once the rider has no slide sound.
void cBXAudio::HandleWipeoutSlide(cBankMonitorInstance* Inst, float Time)
{
    cWipeOutMotion* wipeout = static_cast<cWipeOutMotion*>(Inst->mPtr);
    if (wipeout->mWipeoutSlideHandle < 0) {
        Inst->Reset();
    } else if (wipeout->InAirSec > 0.1f) {
        Inst->mBaseVol = 0;
    } else {
        Inst->mBaseVol = wipeout->WipeoutSlideVol;
    }
}

void cBXAudio::WipeoutSlideEnd(cBoarder* rider)
{
    if (rider->mWipeoutSlideHandle >= 0) {
        gpBXAudio->BANKMONITOR_StopHandle(rider->mWipeoutSlideHandle, 0.75f, MONITOR_BANK);
        rider->mWipeoutSlideHandle = -1;
    }
}

void cBXAudio::UnmuteBoardSounds(cBoarder* rider)
{
    rider->setBoardSoundsMuted(0);
}

void cBXAudio::Tweak(cBoarder* rider)
{
    if (GetArcadeSFX() && rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Tweak);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Position(&rider->Position);
        OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

void cBXAudio::OnGrabHeld(cBoarder* rider)
{
}

void cBXAudio::FadeRiderSound(cBoarder* rider)
{
    int handle = RiderSoundHandles[rider->AIIndex];
    if (handle != -1) {
        cBankMonitorInstance* instance = BANKMONITOR_GetHandle(handle, MONITOR_BANK);
        if (instance) {
            instance->Fade(0.1f, -1, false);
        }
        RiderSoundHandles[rider->AIIndex] = -1;
    }
}

void cBXAudio::PlayReset(cBoarder* rider)
{
    SayReset(rider);
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Reset);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    SFX_End();
    STREAM_Purge(SOUND_STREAM_CHARACTER);
    EndMusicEvent();
    StopTunnelAmbience();
}

void cBXAudio::PlayTrickGoalSound()
{
    MONITOR_Create(250, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback),
                   GetCurrAppliedVolumePtr(keVolumeControl_SFX), SOUND_BANK_MAIN, kRaceSound_TrickGoal, 127, 0);
    MONITOR_Create(500, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback),
                   GetCurrAppliedVolumePtr(keVolumeControl_SFX), SOUND_BANK_MAIN, kRaceSound_TrickGoal, 127, 0);
    MONITOR_Create(750, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback),
                   GetCurrAppliedVolumePtr(keVolumeControl_SFX), SOUND_BANK_MAIN, kRaceSound_TrickGoal, 127, 0);
}

void cBXAudio::func_002191B8()
{
}

void cBXAudio::StartTurboUseCheck(cBoarder* rider)
{
    if (ReplayMode()) {
        return;
    }
    if (rider->Driver == kDriver_Player) {
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
        if (mTurboRef == 0) {
            MONITOR_Create(3000, static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck), rider, 0, 0, 0, 0);
        }
    }
}

int cBXAudio::TurboUseCheck(cMonitorInstance* Inst)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    if (mTurboRef == 0 && rider->BoostPowerBar > 0.875f) {
        SayTurboUse(rider);
    }
    return 1;
}

void cBXAudio::TurboOn(cBoarder* rider, int isPressed)
{
    if (!ReplayMode() && rider->Driver == kDriver_Player) {
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
        int patch = kRaceSound_TurboLow;
        if (rider->BoostPowerBar > kBoostLevelHigh) {
            patch = kRaceSound_TurboHigh;
        } else if (rider->BoostPowerBar > kBoostLevelMedium) {
            patch = kRaceSound_TurboMiddle;
        }
        if (mTurboRef == 0) {
            SFX_Begin(SOUND_BANK_MAIN, patch);
            OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
            mTurboHandle = SFX_End();
        }
        if (isPressed) {
            SFX_Begin(SOUND_BANK_MAIN, patch - kRaceSound_TurboHigh + kRaceSound_TurboPress);
            OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
            SFX_End();
        }
        mTurboRef++;
    }
}

void cBXAudio::TurboOff(cBoarder* rider)
{
    if (!ReplayMode() && rider->Driver == kDriver_Player) {
        if (--mTurboRef <= 0) {
            if (mTurboRef == 0) {
                BANKMONITOR_StopHandle(mTurboHandle, 0.0f, MONITOR_BANK);
            }
            mTurboRef = 0;
        }
    }
}

void cBXAudio::TurboDeny(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_TurboDeny);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        SFX_End();
        SayTurboDeny(rider);
    }
}

void cBXAudio::ChangePosition(cBoarder* rider1, cBoarder* rider2, cBoarder* rider3, int from, int to)
{
    if (rider1->Driver != kDriver_Player && GetFocusRider(-1) != rider1) {
        return;
    }
    if (to == 0 && !PlayHistoryExists(0)) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_FirstPlace);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        int handle = SFX_End();
        PlayHistoryAdd(0, handle, mCounter + 200, 0);
    }
    if (to < from) {
        PositionChangeSpeech(rider1, rider2);
        return;
    }
    PositionChangeSpeech(rider3, rider1);
}

void cBXAudio::PlayMultiplierSound(float multiplier)
{
    int patch = kRaceSound_Multiplier;
    if (multiplier >= 3.0f) {
        patch = kRaceSound_Multiplier3;
    }
    if (multiplier >= 5.0f) {
        patch = kRaceSound_Multiplier5;
    }
    SFX_Begin(SOUND_BANK_MAIN, patch);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    SFX_End();
}

void cBXAudio::PlayTimeBonusSound(float seconds)
{
    int patch = kRaceSound_TimeBonus;
    if (seconds >= 5.0f) {
        patch = kRaceSound_TimeBonus5;
    }
    if (seconds >= 10.0f) {
        patch = kRaceSound_TimeBonus10;
    }
    SFX_Begin(SOUND_BANK_MAIN, patch);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    SFX_End();
}

void cBXAudio::PlayPointsCount()
{
    SNDSYS_entercritical();
    int over = SNDover(PointsCountHandle) != 0;
    SNDSYS_leavecritical();
    if (!over) {
        BANKMONITOR_StopHandle(PointsCountHandle, 0.0f, MONITOR_BANK);
    }
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_PointsCount);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
    PointsCountHandle = SFX_End();
}

void cBXAudio::ClearBankUse()
{
    for (int i = MAX_AMBIENCE_BANKS - 1; i >= 0; i--) {
        BankLoaded[i] = 0;
    }
}

void cBXAudio::FillBankNames(char* names)
{
    int i;
    for (i = 0; i < NumBankNames; i++) {
        strcpy(names + i * BANK_NAME_SIZE, BankNames[i]);
    }
    for (i = NumBankNames; i < MAX_AMBIENCE_BANKS; i++) {
        sprintf(&names[i * BANK_NAME_SIZE], "Unused bank %d", i);
    }
}

int cBXAudio::LoadAmbienceBank(int index)
{
    int bank = SOUND_BANK_SWAP;
    if (!BankLoaded[index]) {
        switch (BANK_Status(bank)) {
        case EMPTY:
        case USED:
            ClearBankUse();
            BANK_UnLoad(bank);
            break;
        case LOADING:
            return -1;
        }
    }
    switch (BANK_Status(bank)) {
    case USED:
        return 1;
    case LOADING:
        return -1;
    case EMPTY:
        BankLoaded[index] = 1;
        BANK_AsyncLoad(bank, BankNames[index], MEMF_FROMTOP);
        return -1;
    }
    return -1;
}

int cBXAudio::FindBank(const char* name)
{
    for (int i = 0; i < MAX_AMBIENCE_BANKS; i++) {
        if (strcmp(name, BankNames[i]) == 0) {
            return i;
        }
    }
    return -1;
}

int GetSlipSpeed(cBoarder* rider)
{
    int speed = EA::Math::floatToInt(rider->SlipDir.x() * rider->Velocity.x() + rider->SlipDir.y() * rider->Velocity.y() +
                                     rider->SlipDir.z() * rider->Velocity.z());
    return speed < 0 ? -speed : speed;
}

// Descriptive name: the size of the rider's dig force as a whole number.
int GetDigForce(cBoarder* rider)
{
    int force = EA::Math::floatToInt(rider->DigForce);
    return force < 0 ? -force : force;
}

// Descriptive name: how far the rider leans, from 0 to 127.
int GetLeanAmount(cBoarder* rider)
{
    int lean = EA::Math::floatToInt(rider->Lean.X * 127.0f);
    return lean < 0 ? -lean : lean;
}

// Descriptive name: the slip and the dig together.
int GetBoardAmount(cBoarder* rider)
{
    int slip = GetSlipSpeed(rider);
    int dig = GetDigForce(rider);
    return (slip >> 2) + (dig << 1);
}

// Descriptive name: the board value plus the slip.
int GetBendAmount(cBoarder* rider)
{
    int board = GetBoardAmount(rider);
    return board + GetSlipSpeed(rider);
}

// Descriptive name: appends a byte to a sound program.
#define EMIT(program, byte) program->Code[program->CodePos++] = byte

// Descriptive name: appends an int to a sound program, low byte first.
static inline void emitInt(tBoardProg* program, int value)
{
    for (int i = 0; i < 4; i++) {
        program->Code[program->CodePos++] = value;
        value >>= 8;
    }
}

// Compiles the surface's section for the given sound into a byte program (RunBoardProgram runs it).
tBoardProg* CompileBoardProgram(tBoardProg* program, FileParser* file, const char* surface, const char* sound)
{
    unsigned char code[0x400];
    program->CodePos = 0;
    program->StackDepth = 0;
    file->rewind();
    program->Code = code;
    file->FindSection(surface);
    file->FindSection(sound);
    while (!file->IsEOF() && program->CodePos < static_cast<int>(sizeof(code)) - 32) { // ONLINE: as much as there is room for
        char* name = file->GetName();
        if (stricmp_("LOAD", name) == 0) {
            EMIT(program, BOARD_OP_LOAD);
            name = file->GetName();
            if (stricmp_("SLIP", name) == 0) {
                EMIT(program, BOARD_INPUT_SLIP);
            } else if (stricmp_("DIG", name) == 0) {
                EMIT(program, BOARD_INPUT_DIG);
            } else if (stricmp_("LEAN", name) == 0) {
                EMIT(program, BOARD_INPUT_LEAN);
            } else if (stricmp_("BOARD", name) == 0) {
                EMIT(program, BOARD_INPUT_BOARD);
            } else if (stricmp_("BEND", name) == 0) {
                EMIT(program, BOARD_INPUT_BEND);
            }
        } else if (stricmp_("LOADCONST", name) == 0) {
            EMIT(program, BOARD_OP_LOAD_CONST);
            emitInt(program, file->GetInt());
        } else if (stricmp_("MAP", name) == 0) {
            EMIT(program, BOARD_OP_MAP);
            emitInt(program, file->GetInt());
        } else if (stricmp_("SQUARE", name) == 0) {
            EMIT(program, BOARD_OP_SQUARE);
        } else if (stricmp_("SQRT", name) == 0) {
            EMIT(program, BOARD_OP_SQRT);
        } else if (stricmp_("LOG", name) == 0) {
            EMIT(program, BOARD_OP_LOG);
        } else if (stricmp_("ADD", name) == 0) {
            EMIT(program, BOARD_OP_ADD);
            emitInt(program, file->GetInt());
        } else if (stricmp_("SUB", name) == 0) {
            EMIT(program, BOARD_OP_SUB);
            emitInt(program, file->GetInt());
        } else if (stricmp_("MUL", name) == 0) {
            EMIT(program, BOARD_OP_MUL);
            emitInt(program, file->GetInt());
        } else if (stricmp_("DIV", name) == 0) {
            EMIT(program, BOARD_OP_DIV);
            emitInt(program, file->GetInt());
        } else if (stricmp_("NEG", name) == 0) {
            EMIT(program, BOARD_OP_NEG);
        } else if (stricmp_("ABS", name) == 0) {
            EMIT(program, BOARD_OP_ABS);
        } else if (stricmp_("BOUND", name) == 0) {
            EMIT(program, BOARD_OP_BOUND);
            emitInt(program, file->GetInt());
            emitInt(program, file->GetInt());
        } else if (stricmp_("PUSH", name) == 0) {
            EMIT(program, BOARD_OP_PUSH);
        } else if (stricmp_("POP", name) == 0) {
            EMIT(program, BOARD_OP_POP);
        } else if (stricmp_("SADD", name) == 0) {
            EMIT(program, BOARD_OP_SADD);
        } else if (stricmp_("SSUB", name) == 0) {
            EMIT(program, BOARD_OP_SSUB);
        } else if (stricmp_("SMUL", name) == 0) {
            EMIT(program, BOARD_OP_SMUL);
        } else if (stricmp_("SDIV", name) == 0) {
            EMIT(program, BOARD_OP_SDIV);
        } else if (stricmp_("ASSIGNVOL", name) == 0) {
            EMIT(program, BOARD_OP_ASSIGN_VOL);
        } else if (stricmp_("ASSIGNBEND", name) == 0) {
            EMIT(program, BOARD_OP_ASSIGN_BEND);
        }
    }
    for (int i = 0; i < 10; i++) { // ONLINE: more than once, for a last command that takes them as its own
        EMIT(program, BOARD_OP_END);
    }
    unsigned char* block = new unsigned char[program->CodePos];
    memcpy(block, code, program->CodePos);
    program->Code = block;
    return program;
}

// Descriptive name: reads the int emitInt wrote.
static inline int readInt(tBoardProg* program)
{
    int value = 0;
    for (int i = 0; i < 4; i++) {
        value |= program->Code[program->CodePos++] << (i * 8);
    }
    return value;
}

// Descriptive name: puts a value on the program's stack.
static inline void push(tBoardProg* program, int value)
{
    if (program->StackDepth < static_cast<int>(sizeof(program->Stack) / sizeof(program->Stack[0]))) { // ONLINE
        program->Stack[program->StackDepth++] = value;
    }
}

// Descriptive name: takes the last value off the program's stack.
static inline int pop(tBoardProg* program)
{
    return program->StackDepth > 0 ? program->Stack[--program->StackDepth] : 0; // ONLINE
}

// Runs a surface's sound program (CompileBoardProgram compiles it) for the rider, giving the volume and the bend.
void RunBoardProgram(tBoardProg* program, cBoarder* rider, int* vol, int* bend)
{
    bool done = false;
    program->CodePos = 0;
    program->StackDepth = 0;
    if (!program->Code) {
        return; // ONLINE
    }
    const auto over = [](int a, int b) { return b == 0 || b == -1 ? (b ? -a : 0) : a / b; }; // ONLINE: whatever it is told
    while (!done) {
        switch (program->Code[program->CodePos++]) {
        case BOARD_OP_LOAD:
            switch (program->Code[program->CodePos++]) {
            case BOARD_INPUT_SLIP:
                program->Value = GetSlipSpeed(rider);
                break;
            case BOARD_INPUT_DIG:
                program->Value = GetDigForce(rider);
                break;
            case BOARD_INPUT_LEAN:
                program->Value = GetLeanAmount(rider);
                break;
            case BOARD_INPUT_BOARD:
                program->Value = GetBoardAmount(rider);
                break;
            case BOARD_INPUT_BEND:
                program->Value = GetBendAmount(rider);
                break;
            }
            break;
        case BOARD_OP_LOAD_CONST:
            program->Value = readInt(program);
            break;
        case BOARD_OP_MAP: {
            int range = readInt(program);
            program->Value = BXAUDIO_SCALE(program->Value, range);
            break;
        }
        case BOARD_OP_SQUARE:
            program->Value = program->Value * program->Value;
            break;
        case BOARD_OP_SQRT:
            program->Value = EA::Math::floatToInt(EA::Math::fSqrt(static_cast<float>(program->Value)));
            break;
        case BOARD_OP_LOG:
            break;
        case BOARD_OP_ADD:
            program->Value += readInt(program);
            break;
        case BOARD_OP_SUB:
            program->Value -= readInt(program);
            break;
        case BOARD_OP_MUL:
            program->Value *= readInt(program);
            break;
        case BOARD_OP_DIV:
            program->Value = over(program->Value, readInt(program));
            break;
        case BOARD_OP_NEG:
            program->Value = -program->Value;
            break;
        case BOARD_OP_ABS:
            if (program->Value < 0) {
                program->Value = -program->Value;
            }
            break;
        case BOARD_OP_BOUND: {
            int low = readInt(program);
            int high = readInt(program);
            program->Value = BXAUDIO_CLAMP(program->Value, low, high);
            break;
        }
        case BOARD_OP_PUSH:
            push(program, program->Value);
            break;
        case BOARD_OP_POP:
            program->Value = pop(program);
            break;
        case BOARD_OP_SADD: {
            int a = pop(program);
            int b = pop(program);
            push(program, a + b);
            break;
        }
        case BOARD_OP_SSUB: {
            int a = pop(program);
            int b = pop(program);
            push(program, a - b);
            break;
        }
        case BOARD_OP_SMUL: {
            int a = pop(program);
            int b = pop(program);
            push(program, a * b);
            break;
        }
        case BOARD_OP_SDIV: {
            int a = pop(program);
            int b = pop(program);
            push(program, over(a, b));
            break;
        }
        case BOARD_OP_ASSIGN_VOL:
            *vol = program->Value;
            break;
        case BOARD_OP_ASSIGN_BEND:
            *bend = program->Value;
            break;
        case BOARD_OP_END:
            done = true;
            break;
        }
    }
}

// Empty on the PS2.
void cBXAudio::HandleWind(cBankMonitorInstance* Inst, float Time)
{
}

void cBXAudio::HandleChatter(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int vol = 0;
    int bend = SOUND_BEND_NONE;
    if (rider->MotionState == MS_Ground) {
        int speed = GetSlipSpeed(rider);
        vol = interpolateSoundCurve(kSoundCurve_ChatterVolume, speed);
        bend = interpolateSoundCurve(kSoundCurve_ChatterBend, speed);
    }
    if (rider->BoardSoundsMuted != 0) {
        vol = 0;
        bend = 0;
    }
    int step = rider->takeBoardSoundStep();
    if (step > 0) {
        vol /= step;
    }
    Inst->UpdateVol(vol);
    Inst->SetPitchBend(bend);
}

void cBXAudio::HandleGlide(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int state = rider->MotionState;
    if (state != rider->SoundMotionState) {
        rider->SoundMotionState = state;
        if (state != MS_Air) {
            MUSIC_StopBeatMonitor(0);
        }
    }
    int vol = 0;
    int bend = SOUND_BEND_NONE;
    if (state != MS_Air) {
        int surface = Surface(rider);
        if (surface != rider->GlideSurface) {
            rider->GlideSurface = surface;
            Inst->Reset();
            BeginGlide(rider, surface);
        } else {
            RunBoardProgram(&GlidePrograms[surface], rider, &vol, &bend);
        }
    }
    if (rider->BoardSoundsMuted != 0) {
        vol = 0;
        bend = 0;
    }
    int step = rider->takeBoardSoundStep();
    if (step > 0) {
        vol /= step;
    }
    Inst->UpdateVol(vol);
    Inst->SetPitchBend(bend);
}

void cBXAudio::HandleAIGlide(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int state = rider->MotionState;
    if (state != rider->SoundMotionState) {
        rider->SoundMotionState = state;
    }
    int vol = 0;
    int bend = SOUND_BEND_NONE;
    if (state < MS_Static) {
        if (state >= MS_Ground) {
            int surface = Surface(rider);
            if (surface != rider->GlideSurface) {
                rider->GlideSurface = surface;
                Inst->Reset();
                BeginGlide(rider, Surface(rider));
            }
            RunBoardProgram(&AIGlidePrograms[Surface(rider)], rider, &vol, &bend);
        }
    }
    Inst->UpdateVol(vol);
    Inst->SetPitchBend(bend);
}

void cBXAudio::HandleCarve(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int vol = 0;
    int bend = SOUND_BEND_NONE;
    if (rider->MotionState != MS_Air) {
        int surface = Surface(rider);
        if (surface != rider->CarveSurface) {
            rider->CarveSurface = surface;
            Inst->Reset();
            BeginCarve(rider, Surface(rider));
        } else {
            RunBoardProgram(&CarvePrograms[Surface(rider)], rider, &vol, &bend);
        }
    }
    if (rider->BoardSoundsMuted != 0) {
        vol = 0;
        bend = 0;
    }
    int step = rider->takeBoardSoundStep();
    if (step > 0) {
        vol /= step;
    }
    Inst->UpdateVol(vol);
    Inst->SetPitchBend(bend);
}

// Descriptive name: gWindFadesMusic as it was in the last update.
extern int gWindFadedMusic;

// Fades the music out, and the wind in, while the focused rider is on a long jump.
void cBXAudio::UpdateJumpFade()
{
    cBoarder* rider = GetFocusRider(-1);
    float airTime = rider->MotionState == MS_Air ? rider->AirPredictor.getTotalAirTime() : 0.0f;
    if (!BeatTracking) {
        BeatVolume = 0.0f;
    } else {
        BeatVolume = *GetCurrAppliedVolumePtr(keVolumeControl_Uber);
    }
    gWindFadedMusic = gWindFadesMusic;
    gWindFadesMusic = 0;
    if (!ReplayMode() && airTime > 1.5f) {
        // The longer the jump, the quieter the music gets. It gets there at the top.
        int lowest = 16;
        if (gGameData.Roster.Course == kVenueUntracked) {
            lowest = 50;
        }
        cAirPredictor* jump = &rider->AirPredictor;
        float time = jump->CurAirTime;
        float fadeEnd = jump->ApexTimeLeft * 0.5f;
        fadeEnd += time;
        gWindFadesMusic = 1;
        float level = (1.0f - (1.0f - lowest / 127.0f) * airTime * 0.5f) * 127.0f;
        level = BXAUDIO_CLAMP(level, lowest, 127.0f);
        if (time < fadeEnd) {
            float part = time / fadeEnd;
            float fade = 127.0f - (127 - lowest) * part;
            signed char vol = static_cast<signed char>(BXAUDIO_CLAMP(fade, lowest, 127.0f));
            if (!BeatTracking) {
                BeatVolume = (127 - (vol - lowest)) / 127.0f * *GetCurrAppliedVolumePtr(keVolumeControl_Music);
            }
            fade = 127.0f - (127.0f - level) * part;
            vol = static_cast<signed char>(BXAUDIO_CLAMP(fade, level, 127.0f));
            mWindVolume = (127 - vol) / 127.0f;
            MUSIC_SetVolume(vol);
        } else {
            mWindVolume = (127.0f - level) / 127.0f;
            MUSIC_SetVolume(static_cast<signed char>(level));
            if (!BeatTracking) {
                BeatVolume = *GetCurrAppliedVolumePtr(keVolumeControl_Music);
            }
        }
        mWindVolume *= *GetCurrAppliedVolumePtr(keVolumeControl_SFX);
        if (!gWindFadedMusic) {
            BeginWind();
        }
    } else {
        MUSIC_SetVolume(127);
        if (gWindFadedMusic == 1) {
            EndWind();
        }
    }
}

void cBXAudio::Unknown_2()
{
}

void cBXAudio::SetPreset(int Preset)
{
    const float kLevel = 10.0f / 11.0f;
    mPreset = Preset;
    switch (Preset) {
    case kSoundPreset_TastyMix:
        SetCurrVolume(keVolumeControl_Music, kLevel);
        SetCurrVolume(keVolumeControl_SFX, kLevel);
        SetCurrVolume(keVolumeControl_PA, kLevel);
        SetCurrVolume(keVolumeControl_Character, kLevel);
        SetArcadeSFX(1);
        SetSpeechAmount(kLevel);
        break;
    case kSoundPreset_NoSpeech:
        SetCurrVolume(keVolumeControl_Music, kLevel);
        SetCurrVolume(keVolumeControl_SFX, kLevel);
        SetCurrVolume(keVolumeControl_PA, 0.0f);
        SetCurrVolume(keVolumeControl_Character, 0.0f);
        SetSpeechAmount(0.0f);
        SetArcadeSFX(1);
        break;
    case kSoundPreset_NoMusic:
        SetCurrVolume(keVolumeControl_Music, 0.0f);
        SetCurrVolume(keVolumeControl_SFX, kLevel);
        SetCurrVolume(keVolumeControl_PA, kLevel);
        SetCurrVolume(keVolumeControl_Character, kLevel);
        SetSpeechAmount(kLevel);
        SetArcadeSFX(1);
        break;
    case kSoundPreset_SFXOnly:
        SetCurrVolume(keVolumeControl_Music, 0.0f);
        SetCurrVolume(keVolumeControl_SFX, kLevel);
        SetCurrVolume(keVolumeControl_PA, 0.0f);
        SetCurrVolume(keVolumeControl_Character, 0.0f);
        SetSpeechAmount(0.0f);
        SetArcadeSFX(1);
        break;
    case kSoundPreset_MusicOnly:
        SetCurrVolume(keVolumeControl_Music, kLevel);
        SetCurrVolume(keVolumeControl_SFX, 0.0f);
        SetCurrVolume(keVolumeControl_PA, 0.0f);
        SetCurrVolume(keVolumeControl_Character, 0.0f);
        SetSpeechAmount(0.0f);
        SetArcadeSFX(1);
        break;
    case kSoundPreset_NoSound:
        SetCurrVolume(keVolumeControl_Music, 0.0f);
        SetCurrVolume(keVolumeControl_SFX, 0.0f);
        SetCurrVolume(keVolumeControl_PA, 0.0f);
        SetCurrVolume(keVolumeControl_Character, 0.0f);
        SetSpeechAmount(0.0f);
        SetArcadeSFX(0);
        break;
    }
}

int cBXAudio::ReplayMode()
{
    return 0; // ONLINE: there are none
}

t4vect* cBXAudio::GetCameraPos(int viewport)
{
    return &cAppMan::TheAppMan->Game->getView(viewport)->View.Position;
}

int cBXAudio::GetNumViews()
{
    cGame* game = cAppMan::TheAppMan->Game;
    if (game) {
        return game->NumViews;
    }
    return 1;
}

// Descriptive name: the rider comes into one of the course's three music sections; its music starts if none is on.
#define ENTER_MUSIC_SECTION(entered, section, phraseSection, number, startEvent) \
    entered = number; \
    if (section == 0) { \
        section = number; \
        phraseSection = number; \
        MUSIC_Event(startEvent); \
    }

// Descriptive name: ends the music of one of the three sections if the rider is still out of it.
#define LEAVE_MUSIC_SECTION(isOut, section, phraseSection, endEvent) \
    if (isOut) { \
        section = 0; \
        phraseSection = 0; \
        MUSIC_Event(endEvent); \
    }

void cBXAudio::RiderMusicEvent(cBoarder* rider, int* event, int start)
{
    if (start) {
        if (rider == GetFocusRider(-1)) {
            MusicSectionRider = rider;
            switch (*event) {
            case PE_MusicSection1:
                ENTER_MUSIC_SECTION(SectionEntered, MusicSection, PhraseSection, 1, RACE_MUSIC_SECTION1_START)
                break;
            case PE_MusicInnerSection1:
                InnerSectionEntered = 1;
                if (MusicSection == 1) {
                    MusicInnerSection = 1;
                }
                break;
            case PE_MusicSection2:
                ENTER_MUSIC_SECTION(SectionEntered, MusicSection, PhraseSection, 2, RACE_MUSIC_SECTION2_START)
                break;
            case PE_MusicInnerSection2:
                InnerSectionEntered = 2;
                if (MusicSection == 2) {
                    MusicInnerSection = 2;
                }
                break;
            case PE_MusicSection3:
                ENTER_MUSIC_SECTION(SectionEntered, MusicSection, PhraseSection, 3, RACE_MUSIC_SECTION3_START)
                break;
            case PE_MusicInnerSection3:
                InnerSectionEntered = 3;
                if (MusicSection == 3) {
                    MusicInnerSection = 3;
                }
                break;
            }
        }
    } else if (rider == MusicSectionRider) {
        switch (*event) {
        case PE_MusicSection1:
            if (MusicSection == 1) {
                SectionEntered = 0;
                DelayMusicEvent(event);
            }
            break;
        case PE_MusicInnerSection1:
            if (MusicInnerSection == 1) {
                InnerSectionEntered = 0;
                DelayMusicEvent(event);
            }
            break;
        case PE_MusicSection2:
            if (MusicSection == 2) {
                SectionEntered = 0;
                DelayMusicEvent(event);
            }
            break;
        case PE_MusicInnerSection2:
            if (MusicInnerSection == 2) {
                InnerSectionEntered = 0;
                DelayMusicEvent(event);
            }
            break;
        case PE_MusicSection3:
            if (MusicSection == 3) {
                SectionEntered = 0;
                DelayMusicEvent(event);
            }
            break;
        case PE_MusicInnerSection3:
            if (MusicInnerSection == 3) {
                InnerSectionEntered = 0;
                DelayMusicEvent(event);
            }
            break;
        }
    }
}

void cBXAudio::DelayMusicEvent(int* event)
{
    MONITOR_Create(1000, static_cast<tMonitorCallback>(&cBXAudio::MusicEventCallback), 0, *event, 0, 0, 0);
}

int cBXAudio::MusicEventCallback(cMonitorInstance* Inst)
{
    switch (Inst->mData1) {
    case PE_MusicSection1:
        LEAVE_MUSIC_SECTION(SectionEntered != 1 && MusicInnerSection == 0, MusicSection, PhraseSection,
                            RACE_MUSIC_SECTION1_END)
        break;
    case PE_MusicInnerSection1:
        if (InnerSectionEntered != 1) {
            MusicSection = 0;
            PhraseSection = 0;
            MusicInnerSection = 0;
            MUSIC_Event(RACE_MUSIC_SECTION1_END);
        }
        break;
    case PE_MusicSection2:
        LEAVE_MUSIC_SECTION(SectionEntered != 2 && MusicInnerSection == 0, MusicSection, PhraseSection,
                            RACE_MUSIC_SECTION2_END)
        break;
    case PE_MusicInnerSection2:
        if (InnerSectionEntered != 2) {
            MusicSection = 0;
            PhraseSection = 0;
            MusicInnerSection = 0;
            MUSIC_Event(RACE_MUSIC_SECTION2_END);
        }
        break;
    case PE_MusicSection3:
        LEAVE_MUSIC_SECTION(SectionEntered != 3 && MusicInnerSection == 0, MusicSection, PhraseSection,
                            RACE_MUSIC_SECTION3_END)
        break;
    case PE_MusicInnerSection3:
        if (InnerSectionEntered != 3) {
            MusicSection = 0;
            PhraseSection = 0;
            MusicInnerSection = 0;
            MUSIC_Event(RACE_MUSIC_SECTION3_END);
        }
        break;
    }
    return 1;
}

void cBXAudio::EndMusicEvent()
{
    if (MusicSection > 0) {
        MUSIC_Event(MusicSection * 2); // RACE_MUSIC_SECTION1_END and the other two
        MusicSection = 0;
        PhraseSection = 0;
        MusicInnerSection = 0;
    }
}

void cBXAudio::LoadAmbienceNames(const char* path)
{
    char name[0x40];
    FileParser file(path, MEMF_FROMTOP);
    if (file.FindSection("GLOBAL")) {
        while (!file.IsEOF()) {
            file.AssignString(file.GetName(), name);
            if (NumBankNames < MAX_AMBIENCE_BANKS) { // ONLINE
                strcpy(BankNames[NumBankNames++], name);
            }
        }
    }
}

int cBXAudio::ScaleByRatio(int value, int range, int newRange)
{
    return value * newRange / range;
}

void cBXAudio::StartUberBeat(cBoarder* rider)
{
    if (mArcadeSFX && mSongInstance && mSongPlaying) {
        if (ReplayMode()) {
            return;
        }
        if (rider->FinishTime < 0 && GetFocusRider(-1) == rider) {
            UberBeatRider = rider;
            if (MusicSection == 0) {
                UberBeatVolume = 127;
            } else {
                UberBeatVolume = 90;
            }
            startBeatTracking(rider);
            SayUberStart(rider);
        }
    }
}

void cBXAudio::StopUberBeat()
{
    UberBeatRider = 0;
    stopBeatTracking();
}

void cBXAudio::UpdateUberBeat()
{
    if (BeatTracking) {
        int done = UberBeatRider->UberStateSec <= 0.0f;
        if (done) {
            StopUberBeat();
        }
    }
    if (!MaxPowerRider) {
        return;
    }
    if (UberLandedPending && NumUberTricks < MaxPowerRider->RiderMetrix.Totals.NumUberTricks) {
        StopUberBeat();
        PlayUberLanded();
        NumUberTricks = MaxPowerRider->RiderMetrix.Totals.NumUberTricks;
        UberExpirePending = 0;
        UberLandedPending = 0;
        UberEndingPending = 0;
        MaxPowerRider = 0;
    }
    if (UberExpirePending && MaxPowerRider->UberStateSec <= 0.0f) {
        PlayUberExpired();
        UberEndingPending = 0;
        UberExpirePending = 0;
        MaxPowerRider = 0;
    }
    if (UberEndingPending && MaxPowerRider->UberStateSec < 2.7f) {
        StopUberBeat();
        PlayUberEnding();
        UberEndingPending = 0;
    }
}

// Reads the volume scale factors (percentages) from a section, then from the named one within it, and applies them.
void cBXAudio::ReadVolumeScaling(FileParser* parser, const char* section, const char* name)
{
    int sfx = -1;
    int music = -1;
    int charSpeech = -1;
    int paSpeech = -1;
    int jukebox = -1;
    int uber = -1;
    int introDuck = -1;
    gSFXScaling = 1.0f;
    gMusicScaling = 1.0f;
    gCharSpchScaling = 1.0f;
    gPASpchScaling = 1.0f;
    gJukeboxScaling = 1.0f;
    gUberScaling = 1.0f;
    gIntroDuckLevel = 0.75f;
    if (parser->FindSection(section)) {
        while (!parser->IsEOF()) {
            parser->GetName();
            parser->AssignInt("SFXLEVEL", &sfx);
            parser->AssignInt("MUSICLEVEL", &music);
            parser->AssignInt("CHARSPCHLEVEL", &charSpeech);
            parser->AssignInt("PASPCHLEVEL", &paSpeech);
            parser->AssignInt("JUKEBOXLEVEL", &jukebox);
            parser->AssignInt("UBERLEVEL", &uber);
            parser->AssignInt("INTRODUCK", &introDuck);
        }
    }
    if (parser->FindSection(name)) {
        while (!parser->IsEOF()) {
            parser->GetName();
            parser->AssignInt("SFXLEVEL", &sfx);
            parser->AssignInt("MUSICLEVEL", &music);
            parser->AssignInt("CHARSPCHLEVEL", &charSpeech);
            parser->AssignInt("PASPCHLEVEL", &paSpeech);
            parser->AssignInt("JUKEBOXLEVEL", &jukebox);
            parser->AssignInt("UBERLEVEL", &uber);
            parser->AssignInt("INTRODUCK", &introDuck);
        }
    }
    if (sfx >= 0 && sfx <= 200) {
        gSFXScaling = sfx / 100.0f;
    }
    if (music >= 0 && music <= 200) {
        gMusicScaling = music / 100.0f;
    }
    if (charSpeech >= 0 && charSpeech <= 200) {
        gCharSpchScaling = charSpeech / 100.0f;
    }
    if (paSpeech >= 0 && paSpeech <= 200) {
        gPASpchScaling = paSpeech / 100.0f;
    }
    if (jukebox >= 0 && jukebox <= 200) {
        gJukeboxScaling = jukebox / 100.0f;
    }
    if (uber >= 0 && uber <= 200) {
        gUberScaling = uber / 100.0f;
    }
    if (introDuck >= 0 && introDuck <= 100) {
        gIntroDuckLevel = introDuck / 100.0f;
    }
    SetCurrVolume(keVolumeControl_Master, GetCurrSetVolume(keVolumeControl_Master));
    SetCurrVolume(keVolumeControl_Music, GetCurrSetVolume(keVolumeControl_Music));
    SetCurrVolume(keVolumeControl_PA, GetCurrSetVolume(keVolumeControl_PA));
    SetCurrVolume(keVolumeControl_Character, GetCurrSetVolume(keVolumeControl_Character));
    SetCurrVolume(keVolumeControl_SFX, GetCurrSetVolume(keVolumeControl_SFX));
    SetCurrVolume(keVolumeControl_Jukebox, GetCurrSetVolume(keVolumeControl_Jukebox));
    SetCurrVolume(keVolumeControl_Uber, GetCurrSetVolume(keVolumeControl_Uber));
}

void cBXAudio::RequestTunnelAmbience(int kind)
{
    TunnelSoundKind = kind;
    TunnelSoundRequested = 1;
}

// Starts the tunnel or river sound that was asked for, once its bank is there.
void cBXAudio::StartTunnelAmbience()
{
    if (!TunnelSoundRequested) {
        return;
    }
    int bank;
    if (TunnelSoundKind == kTunnelSound_Tunnel) {
        bank = FindBank("|data\\audio\\Tunnel1.bnk");
    } else if (TunnelSoundKind == kTunnelSound_SmallRiver) {
        bank = FindBank("|data\\audio\\RiverSmall.bnk");
    } else if (TunnelSoundKind == kTunnelSound_Track) {
        SFX_Begin(SOUND_BANK_TRACK, 9);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        TunnelSoundHandle = SFX_End();
        TunnelSoundRequested = 0;
        return;
    } else {
        bank = FindBank("|data\\audio\\Tunnel1.bnk");
    }
    if (LoadAmbienceBank(bank) == 1) {
        SFX_Begin(SOUND_BANK_SWAP, 0);
        OPTS_Vol(35);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        TunnelSoundHandle = SFX_End();
        TunnelSoundRequested = 0;
    }
}

void cBXAudio::StopTunnelAmbience()
{
    if (TunnelSoundHandle >= 0) {
        gpBXAudio->BANKMONITOR_StopHandle(TunnelSoundHandle, 2.0f, MONITOR_BANK);
    }
    TunnelSoundHandle = -1;
}

void cBXAudio::DuckToStream(int stream, float level)
{
    if (stream == SOUND_STREAM_NONE) {
        if (mStreamIsDucked) {
            DuckVolume(StreamToDuckVolumeControl(mDuckStream), 1.0f, 1.0f);
            mStreamIsDucked = 0;
        }
    } else {
        mDuckScale = level;
    }
    mDuckStream = stream;
}

void cBXAudio::BindingsOff(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_BOARD, kBoardSound_BindingsOff);
        OPTS_Vol(127);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Position(&rider->Position);
        OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

void cBXAudio::BindingsOn(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_BOARD, kBoardSound_BindingsOn);
        OPTS_Vol(127);
        OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX));
        OPTS_Position(&rider->Position);
        OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

void cBXAudio::MaxPowerEvent(cBoarder* rider)
{
    if (!ReplayMode()) {
        if (rider->FinishTime < 0) {
            cBoarder* focus = GetFocusRider(-1);
            if (focus == rider) {
                UpdateUberBeat();
                MaxPowerRider = focus;
                NumUberTricks = focus->RiderMetrix.Totals.NumUberTricks;
                MONITOR_Create(500, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback),
                               GetCurrAppliedVolumePtr(keVolumeControl_SFX), SOUND_BANK_MAIN, kRaceSound_MaxPower,
                               127, 0);
                if (mArcadeSFX) {
                    // Not once all six letters of TRICKY are lit.
                    if (NumUberTricks < 6) {
                        UberExpirePending = 1;
                        UberEndingPending = 1;
                    }
                    UberLandedPending = 1;
                }
            }
        }
    }
}

void cBXAudio::PlayUberEnding()
{
    SFX_Begin(SOUND_BANK_TRICKY, kUberSound_Ending);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Uber));
    UberEndingHandle = SFX_End();
}

void cBXAudio::PlayUberExpired()
{
    SNDSYS_entercritical();
    int over = SNDover(UberEndingHandle) != 0;
    SNDSYS_leavecritical();
    if (!over) {
        BANKMONITOR_StopHandle(UberEndingHandle, 0.0f, MONITOR_BANK);
    }
    SFX_Begin(SOUND_BANK_TRICKY, kUberSound_Expired);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Uber));
    SFX_End();
}

void cBXAudio::PlayUberLanded()
{
    SNDSYS_entercritical();
    int over = SNDover(UberEndingHandle) != 0;
    SNDSYS_leavecritical();
    if (!over) {
        BANKMONITOR_StopHandle(UberEndingHandle, 0.0f, MONITOR_BANK);
    }
    SFX_Begin(SOUND_BANK_TRICKY, kUberSound_Landed);
    OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Uber));
    SFX_End();
}

void cBXAudio::PauseMusicAndSounds()
{
    ClearAndPurge(SPEECH_NARRATOR);
    PauseAudio();
}

void cBXAudio::ResumeMusicAndSounds()
{
    ResumeAudio();
}

void cBXAudio::CheerFinish(cBoarder* rider)
{
    if (rider == GetFocusRider(rider->ViewIndex)) {
        gpBXAudio->CROWD_PlayTrick(keCrowdIntensity_High, ReplayMode() ? 0 : rider->ViewIndex);
    }
}

int gWindFadesMusic = 0;
int gWindFadedMusic = 0;
// The curves of interpolateSoundCurve.
tSoundCurve kSoundCurves[8] = {
    { { 100, 300, 800, 1200 }, { 22, 60, 100, 127 } },
    { { 100, 300, 800, 2000 }, { 11, 30, 60, 120 } },
    { { 200, 400, 550, 800 }, { 33, 70, 100, 127 } },
    { { 100, 1000, 2000, 4000 }, { 20, 70, 100, 127 } },
    { { 500, 1000, 1500, 2000 }, { 0, 10, 20, 40 } },
    { { 10, 60, 200, 300 }, { 0, 127, 100, 0 } },
    { { 10, 30, 500, 900 }, { 0, 30, 80, 127 } },
    { { 100, 800, 1200, 1600 }, { 80, 90, 105, 127 } }
};
int gLastPunchSoundTick = 0;

} // namespace ssx::online::tricky::sound
