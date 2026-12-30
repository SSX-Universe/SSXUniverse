// Copied from SSX (2000)'s decomp (sound/bxaudio.cpp): changed only to run in SSX Online (// ONLINE:).
#include "bxaudio.h"
#include "soundcurve.h"
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
// SSX Tricky's names; only the values this game's code was seen to share.
enum tBoardOp {
    BOARD_OP_LOAD = 0,
    BOARD_OP_LOAD_CONST = 1,
    BOARD_OP_MAP = 2,
    BOARD_OP_SQUARE = 3,
    BOARD_OP_SQRT = 4,
    BOARD_OP_LOG = 5,
    BOARD_OP_ADD = 6,
    BOARD_OP_SUB = 7,
    BOARD_OP_MUL = 8,
    BOARD_OP_DIV = 9,
    BOARD_OP_NEG = 10,
    BOARD_OP_ABS = 11,
    BOARD_OP_BOUND = 12,
    BOARD_OP_PUSH = 13,
    BOARD_OP_POP = 14,
    BOARD_OP_SADD = 15,
    BOARD_OP_SSUB = 16,
    BOARD_OP_SMUL = 17,
    BOARD_OP_SDIV = 18,
    BOARD_OP_ASSIGN_VOL = 19,
    BOARD_OP_ASSIGN_BEND = 20,
    BOARD_OP_END = 127,
};

// Descriptive names, after the words of data/config/snow.inf: what BOARD_OP_LOAD loads.
enum tBoardSource {
    kBoardSource_Slip = 0,
    kBoardSource_Dig = 1,
    kBoardSource_Lean = 2,
    kBoardSource_Board = 3,
    kBoardSource_Bend = 4
};

// SSX Tricky's names; only the values this game's code was seen to share.
enum tSoundSurface {
    SOUND_SURFACE_PACK = 0,
    SOUND_SURFACE_POWDER = 1,
    SOUND_SURFACE_LOOSE = 2,
    SOUND_SURFACE_ICE = 3,
    SOUND_SURFACE_METAL = 4,
    SOUND_SURFACE_WOOD = 5,
    SOUND_SURFACE_RAIL = 6,
    SOUND_SURFACE_ROCK = 7,
    SOUND_SURFACE_GLASS = 8,
};

extern int gWindFadesMusic;
extern int gLastPunchSoundTick; // the tick of the last punch sound

int GetSlipSpeed(cBoarder* rider);
int GetDigForce(cBoarder* rider);
int GetLeanAmount(cBoarder* rider);
int GetBoardAmount(cBoarder* rider);
int GetBendAmount(cBoarder* rider);
tBoardProg* CompileBoardProgram(tBoardProg* program, FileParser* file, const char* surface, const char* sound);
void RunBoardProgram(tBoardProg* program, cBoarder* rider, int* vol, int* bend);

// Descriptive names: a sound box's bank from the first of these on is one of the course's SWAP banks, by its number in
// BankNames.
enum { kNamedBank_Test = 0x80, kNamedBank_First = 0x84 };

// Descriptive names, after what plays them: the sounds of the front end's bank.
enum tFrontEndBankSound {
    kFrontEndSound_CharacterMove = 0x11,
    kFrontEndSound_ValueLimit = 0x12,
    kFrontEndSound_Move = 0x14,
    kFrontEndSound_VoiceSample = 0x15,
    kFrontEndSound_Forward = 0x20, // and back
    kFrontEndSound_FlipbookOpen = 0x40
};

// Descriptive names, after what uses them: the curves of kSoundCurves. They turn a speed into a volume or a bend.
enum tSoundCurveId {
    kSoundCurve_PlayerLand = 0,
    kSoundCurve_AILand = 1,
    kSoundCurve_Collision = 2,
    kSoundCurve_RiderHit = 3,
    kSoundCurve_Wind = 4,
    kSoundCurve_ChatterVolume = 5,
    kSoundCurve_ChatterBend = 6
};

// Descriptive name: how long the same rider or object makes no second sound, in hundredths of a second.
enum { kSoundRepeatDelay = 50 };

// Descriptive names: what mPlayHistory holds besides riders and instances.
enum tPlayHistoryKey { kPlayHistory_TookLead = 0, kPlayHistory_Restart = 1 };

// Descriptive names: the tracks of a course's ambience file (data/config/intromus.inf). After four of the first eight
// come the next eight while the riders wait, and the last ends it.
enum { kAmbienceTrack_Waiting = 8, kNumWaitingTracks = 8, kAmbienceTrack_End = 16 };

// Descriptive names: makes a string lower case.
static inline char toLower(char c)
{
    if (c >= 'A' && c <= 'Z') {
        return c + 0x20;
    }
    return c;
}

static inline char toUpper(char c)
{
    if (c >= 'a' && c <= 'z') {
        return c - 0x20;
    }
    return c;
}

// Descriptive name. In line, so that the two tests stay apart as in retail.
static inline bool isBelow(int value, int limit)
{
    return value < limit;
}

static inline void makeLower(char* text)
{
    for (int i = 0; text[i]; i++) {
        text[i] = toLower(text[i]);
    }
}

// Descriptive name: the game's replay. An inline: retail keeps the pointer apart from the game's, as a function's
// result is.
static inline cReplay* getReplay()
{
    cGame* game = gApplication.getGame();
    cReplay* replay = game->Replay;
    ASSERT(game != 0);
    return replay;
}

// The sound code's assertion (slot 2 of cSoundSys, empty in cBXAudio).
#define BXAUDIO_ASSERT(cond, line) SoundSys->SndAssert(cond, #cond, "sound/newsound/bxaudio.cpp", line)

#define BXAUDIO_CLAMP(value, low, high) SNDOPTS_FMAX(SNDOPTS_MIN(value, high), low)
// Descriptive name: value of range, on a volume's scale of 0 to 127.
#define BXAUDIO_SCALE(value, range) \
    BXAUDIO_CLAMP(EA::Math::floatToInt(static_cast<float>((value) * 127 / (range))), 0, 127)

// Makes the sound system.
void SSXAUDIO_Init()
{
    if (gpBXAudio == 0) {
        gpBXAudio = new cBXAudio(SOUND_BANK_COUNT, SOUND_STREAM_COUNT);
    }
}

void SSXAUDIO_DeInit()
{
    delete gpBXAudio;
    gpBXAudio = 0;
}

cBXAudio::cBXAudio(int MaxBanks, int numStreams)
    : cController(MaxBanks, numStreams), mAudioPaused(0), AmbienceMem(0), mPlayHistory(0x50), mAudioUpdateState(DEFAULT_UPDATE),
      mTurboRef(0)
{
    // ONLINE: what the game has 0 in, as its object lies in cleared memory
    MasterVolume = MusicVolume = SpeechVolume = SFXVolume = BeatVolume = mWindVolume = 0.0f;
    NumBankNames = 0;
    MEM_clear(BankLoaded, sizeof(BankLoaded));
    NumTrickNamesSaid = MaySayTrickName = 0;
    CharacterSoundHandle = mTurboHandle = MenuSoundHandle = CharacterMoveHandle = -1;
    for (int i = 0; i < kMaxSoundRiders; i++) {
        RiderSoundHandles[i] = -1;
    }
    RailSurface = kRailSurfaceNone;
    NextAmbienceTrack = 0;
    SetMasterVolume(10.0f / 11.0f);
    mPreset = kSoundPreset_All;
    SetPreset(mPreset);
}

cBXAudio::~cBXAudio()
{
}

// Plays the next beat of the current phrase from the song's loop bank.
int cBXAudio::MusicBeatCallback(cMonitorInstance* cue)
{
    int* beatIndex = &cue->mData2;
    cMusicStream* song = static_cast<cMusicStream*>(cue->mPtr);
    int phraseStart = cue->mData1;
    int beatLength = cue->mData3;
    int level = song->mAsyncLevel;
    int bank = song->mBank;
    int beats = song->mBeatsPerPhrase;
    if (*beatIndex >= beats) {
        *beatIndex = 0;
    }
    if (*beatIndex < beats) {
        int beat = *beatIndex;
        while (beat < 0) {
            beat += beats;
        }
        SFX_Begin(bank, phraseStart + beat);
        OPTS_VolControl(&BeatVolume);
        OPTS_ScaleVol(level / 100.0f);
        applySongDelay();
        SFX_End();
        (*beatIndex)++;
        cue->mCountReset = beatLength;
    }
    return 0;
}

// Queues a file on a stream and, given a position, plays it there; returns the queue's handle.
int cBXAudio::PlayPositional(int stream, const char* name, int offset, const t4vect* position)
{
    int handle = STREAM_Queue(stream, 0, name, offset);
    if (position) {
        OPTS_Open();
        OPTS_Position(position);
        OPTS_Vanish(50.0f);
        OPTS_Viewport(GetClosestCamera(const_cast<t4vect*>(position)));
        cBankMonitorInstance* instance = BANKMONITOR_Create(handle, 127, MONITOR_STREAM);
        if (instance) {
            instance->SetStream(STREAM_GetInstance(stream), name, offset);
        }
        OPTS_Close();
    }
    return handle;
}

// Gives the sound its direction as its view's camera hears it, and returns the square of its distance in metres.
float cBXAudio::Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts)
{
    cGame* game = gApplication.Game;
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
    t3Vector pos;
    pos = game->getView(view)->View.Matrix *
          t4Vector(asVector3(static_cast<const t4Vector&>(*instance->mPosition)), 1.0f);
    pos.Vector.Z += -100.0f;
    pos.Vector.Y += 25.0f;
    pos *= 0.01f;
    if (gGameData.IsMono) {
        opts->azimuth = 0;
        opts->elevation = 0;
    } else {
        opts->azimuth = EA::Math::floatToInt(EA::Math::fATan2(pos.Vector.X, pos.Vector.Z) * (32768.0f / 3.1415927f));
        opts->elevation = static_cast<int>(
            EA::Math::fATan2(pos.Vector.Y, EA::Math::fSqrt(pos.Vector.X * pos.Vector.X + pos.Vector.Z * pos.Vector.Z)) *
            (32768.0f / 3.1415927f));
    }
    return pos.Vector.X * pos.Vector.X + pos.Vector.Y * pos.Vector.Y + pos.Vector.Z * pos.Vector.Z;
}

// Plays a sound that comes from no place, at the sound effects' volume.
int cBXAudio::SFX_Play2D(int Bank, int Patch)
{
    SFX_Begin(Bank, Patch);
    OPTS_VolControl(&SFXVolume);
    return SFX_End();
}

// The rider the sound is about: in a playback the one the camera follows, else the first that a view follows, else
// the first of all.
cBoarder* cBXAudio::GetFocusRider()
{
    for (int i = 0; i < gApplication.getGame()->AI->getNumRiders(); i++) {
        cGame* game = gApplication.getGame();
        if (game->Replay && game->Replay->isPlayback()) {
            if (game->Replay->isCameraTarget(game->getRider(i))) {
                return gApplication.getGame()->getRider(i);
            }
        } else if (gApplication.getGame()->isFocusRider(i)) {
            return gApplication.getGame()->getRider(i);
        }
    }
    return gApplication.getGame()->getRider(0);
}

// The audio system's update: the wind and the music's level, then the update state's own work.
void cBXAudio::Update(float time)
{
    cController::Update(time);
    if (gApplication.Game == 0) {
        return;
    }
    UpdateJumpFade();
    switch (mAudioUpdateState) {
    case MUSIC_UPDATE:
        if (STREAM_Requests(SOUND_STREAM_AMBIENCE) < 4) {
            SetAudioUpdateState(PREGAME_UPDATE);
        }
        return;
    case PREGAME_UPDATE:
        if (SPCH_GetEventCount(SPEECH_NARRATOR) < 2) {
            SayRoundIntro();
            SayTrackIntro();
        }
        if (STREAM_Requests(SOUND_STREAM_AMBIENCE) < 2) {
            int track = (SndRand() & 0x7FFF) * kNumWaitingTracks / 0x7FFF + kAmbienceTrack_Waiting;
            if (gGameData.Roster.Track == kVenueUntracked) {
                track = NextAmbienceTrack++;
                if (NextAmbienceTrack >= 16) {
                    NextAmbienceTrack = 0;
                }
            }
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 0, track, 0);
        }
        return;
    case PRERACE_UPDATE:
        if (SPCH_GetEventCount(SPEECH_NARRATOR) < 2) {
            SayRoundIntro();
            SayTrackIntro();
        }
        if (STREAM_Requests(SOUND_STREAM_AMBIENCE) < 2) {
            int track = (SndRand() & 0x7FFF) * kNumWaitingTracks / 0x7FFF + kAmbienceTrack_Waiting;
            if (gGameData.Roster.Track == kVenueUntracked) {
                track = NextAmbienceTrack++;
                if (NextAmbienceTrack >= 16) {
                    NextAmbienceTrack = 0;
                }
            }
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 0, track, 0);
        }
        return;
    case PRECOUNT_UPDATE:
        return;
    case INGAME_UPDATE: {
        // ONLINE: only one of the lines that wait at the same time is said, so this one waits for "Go!" to be over.
        if (IntroWait > 0 && ++IntroWait > 10 && SPEECH_IsReady(SPEECH_NARRATOR)) {
            IntroWait = 0;
            SayEventIntro();
        }
        int numRiders = gApplication.getGame()->AI->getNumRiders();
        if (numRiders >= 2) {
            int level = 99 - (GetFocusRider()->RaceRanking - 1) * 99 / (numRiders - 1);
            level = SNDOPTS_MAX(SNDOPTS_MIN(level, 99), 0);
            SetControl(level);
        } else if (gGameData.Roster.Track != kVenueWarmUp) {
            float speed = GetFocusRider()->BoostPowerBar * 1.5f;
            float level = SNDOPTS_FMAX(SNDOPTS_MIN(speed, 1.0f), 0.0f);
            SetControl(EA::Math::floatToInt(level * 99.0f));
        }
        break;
    }
    default:
        return;
    }
    PlayHistoryUpdate();
}

void cBXAudio::fadeOutMusic()
{
    MUSIC_FadeOut(1.0f);
}

int cBXAudio::isNarratorDone()
{
    return STREAM_Requests(SOUND_STREAM_NARRATOR) == 0;
}

// Ends the menus' sound.
void cBXAudio::FrontEndPurge()
{
    MUSIC_Stop();
    SPEECH_Deinit();
    SetAudioUpdateState(DEFAULT_UPDATE);
    ASYNCSYS_CancelCurrent();
    BANK_UnLoad(SOUND_BANK_MUSIC);
    BANK_UnLoad(SOUND_BANK_CHARACTER);
    BANK_UnLoad(SOUND_BANK_FRONT_END);
}

// Starts the wind, silent; HandleWind sets its volume.
void cBXAudio::BeginWind()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Wind);
    mWindVolume = 0.0f;
    OPTS_VolControl(&mWindVolume);
    OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleWind));
    SFX_End();
}

// The surface sound type of the ground the rider is on (a raw surface code mapped to 0-8).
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
        return SOUND_SURFACE_POWDER;
    case eST_Undefined:
    case eST_Snow_Packed:
    case 7:
    case 8:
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
    case 18: // ONLINE: the ride's eST_Slide; nothing in the game has it
        return SOUND_SURFACE_METAL;
    case eST_Glass_Surface:
        return SOUND_SURFACE_GLASS;
    }
    return SOUND_SURFACE_PACK;
}

// Entering PREGAME_UPDATE starts the announcer's introduction, PRECOUNT_UPDATE the ambience's last track.
void cBXAudio::SetAudioUpdateState(int value)
{
    if (mAudioUpdateState != value) {
        mAudioUpdateState = value;
        switch (value) {
        case PREGAME_UPDATE:
            SayEventIntro();
            SPEECH_Play(SPEECH_NARRATOR);
            break;
        case PRECOUNT_UPDATE:
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 0, kAmbienceTrack_End, 0);
            break;
        }
    }
}

// Whether a view's camera is at most Dist metres from the point.
int cBXAudio::CameraInRange(const t4Vector& Pos, float Dist)
{
    float rangeSq = Dist * 100.0f;
    rangeSq *= rangeSq;
    for (int view = 0; view < gApplication.getGame()->NumViews; view++) {
        t4vect* camera = &gApplication.getGame()->getView(view)->View.Position;
        t3Vector offset(camera->Vector.X - Pos.Vector.X, camera->Vector.Y - Pos.Vector.Y,
                        camera->Vector.Z - Pos.Vector.Z);
        if (offset.Vector.X * offset.Vector.X + offset.Vector.Y * offset.Vector.Y + offset.Vector.Z * offset.Vector.Z <
            rangeSq) {
            return 1;
        }
    }
    return 0;
}

// The same, but only for a camera above the point.
int cBXAudio::InCameraView(const t4Vector& Pos, float Dist)
{
    float rangeSq = Dist * 100.0f;
    rangeSq *= rangeSq;
    for (int view = 0; view < gApplication.getGame()->NumViews; view++) {
        t4vect* camera = &gApplication.getGame()->getView(view)->View.Position;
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

// Which view's camera is nearest to the point.
int cBXAudio::GetClosestCamera(t4vect* Pos)
{
    const t4Vector& pos = *static_cast<t4Vector*>(Pos);
    cGame* game = gApplication.getGame();
    int closest = 0;
    float best = 0.0f;
    for (int view = 0; view < game->NumViews; view++) { // ONLINE: of any number, where the game has two
        t3Vector to = asVector3(*static_cast<t4Vector*>(static_cast<t4vect*>(&game->getView(view)->View.Position)) - pos);
        float distance = to.Vector.X * to.Vector.X + to.Vector.Y * to.Vector.Y + to.Vector.Z * to.Vector.Z;
        if (view == 0 || distance < best) {
            closest = view;
            best = distance;
        }
    }
    return closest;
}

// The view that hears a rider: a player's own, else the nearest.
int cBXAudio::GetClosestCamera(const cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        return rider->ViewIndex;
    }
    if (gApplication.getGame()->NumViews == 1) {
        return 0;
    }
    return GetClosestCamera(const_cast<t4vect*>(static_cast<const t4vect*>(&rider->Position)));
}

// Starts the board's chatter for a player, silent; HandleChatter sets it.
void cBXAudio::BeginChatter(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Chatter);
        OPTS_Vol(0);
        OPTS_VolControl(&SFXVolume);
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleChatter));
        OPTS_Ptr(rider);
        OPTS_Viewport(GetClosestCamera(rider));
        OPTS_Vanish(45.0f);
        OPTS_Radius(45.0f);
        SFX_End();
    }
}

// Starts the sound of the board on a surface: a computer rider's is another one and heard from further off.
void cBXAudio::BeginGlide(cBoarder* rider, int surface)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_MAIN, surface * kBoardSoundsPerSurface + kBoardSound_PlayerGlide);
        OPTS_Vol(0);
        OPTS_VolControl(&SFXVolume);
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleGlide));
        OPTS_Ptr(rider);
        OPTS_Viewport(GetClosestCamera(rider));
        OPTS_Vanish(45.0f);
        OPTS_Radius(45.0f);
        SFX_End();
    } else {
        SFX_Begin(SOUND_BANK_MAIN, surface * kBoardSoundsPerSurface + kBoardSound_AIGlide);
        OPTS_Vol(0);
        OPTS_VolControl(&SFXVolume);
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleAIGlide));
        OPTS_Ptr(rider);
        OPTS_Vanish(65.0f);
        OPTS_Radius(65.0f);
        SFX_End();
    }
}

// Starts the sound of the edges on a surface, for players only.
void cBXAudio::BeginCarve(cBoarder* rider, int surface)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_MAIN, surface * kBoardSoundsPerSurface + kBoardSound_Carve);
        OPTS_Vol(0);
        OPTS_VolControl(&SFXVolume);
        OPTS_Position(&rider->Position);
        OPTS_Callback(static_cast<tSndPlayCallback>(&cBXAudio::HandleCarve));
        OPTS_Ptr(rider);
        OPTS_Viewport(GetClosestCamera(rider));
        OPTS_Vanish(45.0f);
        OPTS_Radius(45.0f);
        SFX_End();
    }
}

// Starts every rider's board sounds, and the wind.
void cBXAudio::BeginAllRiderSound()
{
    StopAllRiderSounds();
    for (int i = 0; i < gApplication.getGame()->AI->getNumRiders(); i++) {
        BeginRiderSound(gApplication.getGame()->getRider(i));
    }
    BeginWind();
}

// Starts a rider's board sounds for the ground he is on.
void cBXAudio::BeginRiderSound(cBoarder* rider)
{
    int state = rider->MotionState;
    int surface = Surface(rider);
    rider->SoundMotionState = state;
    rider->Unknown78C = state;
    rider->GlideSurface = surface;
    rider->CarveSurface = surface;
    BeginChatter(rider);
    BeginGlide(rider, surface);
    BeginCarve(rider, surface);
}

// Stops the wind, every board's sounds and the check on the turbo's use.
void cBXAudio::StopAllRiderSounds()
{
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleWind));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleChatter));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleGlide));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleAIGlide));
    BANKMONITOR_DestroyAll(static_cast<tSndPlayCallback>(&cBXAudio::HandleCarve));
    MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
}

// Loads the programs of the glide, AI glide and carve sounds for each of the nine surfaces.
void cBXAudio::LoadBoardPrograms()
{
    FileParser file("data/config/snow.inf", 0);
    FreeBoardPrograms();
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_PACK], &file, "PACK", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_POWDER], &file, "POWDER", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_LOOSE], &file, "LOOSE", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_ICE], &file, "ICE", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_METAL], &file, "METAL", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_WOOD], &file, "WOOD", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_RAIL], &file, "RAIL", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_ROCK], &file, "ROCK", "GLIDE");
    CompileBoardProgram(&GlidePrograms[SOUND_SURFACE_GLASS], &file, "GLASS", "GLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_PACK], &file, "PACK", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_POWDER], &file, "POWDER", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_LOOSE], &file, "LOOSE", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_ICE], &file, "ICE", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_METAL], &file, "METAL", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_WOOD], &file, "WOOD", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_RAIL], &file, "RAIL", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_ROCK], &file, "ROCK", "AIGLIDE");
    CompileBoardProgram(&AIGlidePrograms[SOUND_SURFACE_GLASS], &file, "GLASS", "AIGLIDE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_PACK], &file, "PACK", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_POWDER], &file, "POWDER", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_LOOSE], &file, "LOOSE", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_ICE], &file, "ICE", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_METAL], &file, "METAL", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_WOOD], &file, "WOOD", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_RAIL], &file, "RAIL", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_ROCK], &file, "ROCK", "CARVE");
    CompileBoardProgram(&CarvePrograms[SOUND_SURFACE_GLASS], &file, "GLASS", "CARVE");
}

// Starts a course's sound: its speech channels, its banks and its music.
void cBXAudio::VoicesLoad() // ONLINE: of InGameInit
{
    SPEECH_Init();
    SPEECH_CreateChannel(SPEECH_CHARACTER, SOUND_STREAM_CHARACTER, "CHARSPCH", &SpeechVolume, -1);
    ResumeAudio();
}

void cBXAudio::AnnouncerLoad(const char* track) // ONLINE: of InGameInit
{
    char speaker[0x40];
    snprintf(speaker, sizeof(speaker), "%s", track);
    for (char* p = speaker; *p; p++) {
        *p = toUpper(*p);
    }
    SPEECH_CreateChannel(SPEECH_NARRATOR, SOUND_STREAM_NARRATOR, speaker, &SpeechVolume, SOUND_STREAM_AMBIENCE);
    SPEECH_LoadConfig(SPEECH_NARRATOR, "AMATEUR");
}

void cBXAudio::VoicesDeInit()
{
    SPEECH_Deinit();
}

void cBXAudio::InGameInit()
{
    MenuSoundHandle = -1;
    ClearBankUse();
    for (int i = 0; i < kMaxSoundRiders; i++) {
        RiderSoundHandles[i] = -1;
    }
    SPEECH_Init();
    SPEECH_CreateChannel(SPEECH_CHARACTER, SOUND_STREAM_CHARACTER, "CHARSPCH", &SpeechVolume, -1);
    char speaker[0x40];
    int speakerCourse = gApplication.getGame()->CourseIndex;
    libc__strcpy_newlib_(speaker, getModelEntryName(&gApplication.ModelNames, speakerCourse));
    char* p = speaker;
    while (*p) {
        *p = toUpper(*p);
        p++;
    }
    SPEECH_CreateChannel(SPEECH_NARRATOR, SOUND_STREAM_NARRATOR, speaker, &SpeechVolume, SOUND_STREAM_AMBIENCE);
    // ONLINE: other games' courses have the commentator as well, and so do races on Untracked, which the game has none of.
    const bool raced = gGameData.Roster.Mode != kGameModePracticeFreeride;
    if (gGameData.Roster.Track < 0 || isBelow(gGameData.Roster.Track, kVenueUntracked) || raced) {
        SPEECH_LoadConfig(SPEECH_NARRATOR, "AMATEUR");
    }
    // ONLINE: the game's lists leave Untracked's own announcer out, but its code has one: Aloha Ice Jam's (getTrackSpeechBit).
    if (gGameData.Roster.Track == kVenueUntracked && raced) {
        SPEECH_LoadConfig(SPEECH_NARRATOR, "ALOHA");
    }
    LoadBoardPrograms();

    int length = 0;
    char course[0x40];
    int courseNumber = gApplication.getGame()->CourseIndex;
    libc__strcpy_newlib_(course, getModelEntryName(&gApplication.ModelNames, courseNumber));
    if (course[0]) {
        char* p = course;
        do {
            *p = toUpper(*p);
            length++;
            p++;
        } while (*p);
    }
    SetSectionSongs(course);
    courseNumber = gApplication.getGame()->CourseIndex;
    libc__strcpy_newlib_(course, getModelEntryName(&gApplication.ModelNames, courseNumber));
    makeLower(course + length);

    char basePath[0x20] = {};
    NumBankNames = 0;
    {
        FileParser file("data/config/banks.inf", 0x10);
        char value[0x40] = {};
        char path[0x40];
        int sfxLevel = -1;
        int musicLevel = -1;
        gSfxVolumeScale = 1.0f;
        gMusicVolumeScale = 1.0f;
        if (file.FindSection("LEVELSCALING")) {
            while (!file.IsEOF()) {
                file.GetName();
                file.AssignInt("SFXLEVEL", &sfxLevel);
                file.AssignInt("MUSICLEVEL", &musicLevel);
            }
        }
        if (sfxLevel >= 0 && sfxLevel <= 100) {
            gSfxVolumeScale = sfxLevel / 100.0f;
        }
        if (musicLevel >= 0 && musicLevel <= 100) {
            gMusicVolumeScale = musicLevel / 100.0f;
        }
        file.rewind();
        if (file.FindSection("GLOBAL")) {
            while (!file.IsEOF()) {
                file.GetName();
                file.AssignString("BASEPATH", basePath);
            }
        }
        // ONLINE: Untracked's own bank leaves out what several riders and a countdown need, so there the bank of the
        // others, the first in the list, fills in.
        char racing[0x40] = {};
        file.rewind();
        char* section;
        while ((section = file.FindNextSection()) != 0) {
            makeLower(section);
            if (strstr(course, section)) {
                while (!file.IsEOF()) {
                    char* name = file.GetName();
                    if (stricmp_(name, "MAIN") == 0) {
                        file.AssignString("MAIN", value);
                        snprintf(path, sizeof(path), "%s%s", basePath, value);
                        BANK_SyncLoad(SOUND_BANK_MAIN, path, 0x10);
                        if (racing[0] && strcmp(racing, path) != 0) {
                            BANK_FillFrom(SOUND_BANK_MAIN, racing);
                        }
                    } else if (stricmp_(name, "BANK") == 0) {
                        file.AssignString("BANK", value);
                        snprintf(path, sizeof(path), "%s%s", basePath, value);
                        BANK_SyncLoad(SOUND_BANK_TRACK, path, 0x10);
                    } else if (stricmp_(name, "CROWD") == 0) {
                        file.AssignString("CROWD", value);
                        snprintf(path, sizeof(path), "%s%s", basePath, value);
                        BANK_SyncLoad(SOUND_BANK_CROWD, path, 0x10);
                    } else if (stricmp_(name, "SWAP") == 0) {
                        file.AssignString("SWAP", value);
                        snprintf(path, sizeof(path), "%s%s", basePath, value);
                        if (NumBankNames < 16) { // ONLINE: as many as there is room for
                            libc__strcpy_newlib_(BankNames[NumBankNames++], path);
                        }
                    } else {
                        BXAUDIO_ASSERT(0, 0x5C5);
                    }
                }
            } else if (!racing[0]) {
                while (!file.IsEOF()) {
                    if (stricmp_(file.GetName(), "MAIN") == 0) {
                        file.AssignString("MAIN", value);
                        snprintf(racing, sizeof(racing), "%s%s", basePath, value);
                    }
                }
            }
        }
    }
    ResumeAudio();
    int skip = (SndRand() & 0x7FFF) * 21 / 0x7FFF;
    for (int i = 0; i < skip; i++) {
        MUSIC_NextSong();
    }
    StartMusic();
    MUSIC_Pause();
    StartAmbience(0);
    SetAudioUpdateState(MUSIC_UPDATE);
}

// Ends a course's sound: stops everything, unloads the course's banks and shuts the speech down.
void cBXAudio::InGamePurge()
{
    StopAllRiderSounds();
    FreeBoardPrograms();
    SetAudioUpdateState(DEFAULT_UPDATE);
    StopAmbience();
    MUSIC_Stop();
    STREAM_Destroy(SOUND_STREAM_AMBIENCE);
    ASYNCSYS_CancelCurrent();
    BANK_UnLoad(SOUND_BANK_CHARACTER);
    BANK_UnLoad(SOUND_BANK_MUSIC);
    BANK_UnLoad(SOUND_BANK_SWAP);
    BANK_UnLoad(SOUND_BANK_CROWD);
    BANK_UnLoad(SOUND_BANK_TRACK);
    BANK_UnLoad(SOUND_BANK_MAIN);
    SPEECH_Deinit();
    ResumeAudio();
}

// Restarts a course's sound.
void cBXAudio::RestartEvent()
{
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
    ResumeAudio();
    if (gGameData.getMode() != kGameModeLesson) {
        MUSIC_Stop();
        int count = (SndRand() & 0x7FFF) * 21 / 0x7FFF;
        for (int i = 0; i < count; i++) {
            MUSIC_NextSong();
        }
        StartMusic();
        MUSIC_Pause();
    }
    switch (gGameData.getMode()) {
    case kGameModeCircuitRace:
    case kGameModeCircuitShowoff:
        SetAudioUpdateState(MUSIC_UPDATE);
        StartAmbience(1);
        break;
    }
    if (mTurboRef > 0) {
        BANKMONITOR_StopHandle(mTurboHandle);
    }
    mTurboRef = 0;
    PlayHistoryTimeout(kPlayHistory_Restart);
    PlayHistoryAdd(kPlayHistory_Restart, 0, mCounter + 3000, 0);
}

void cBXAudio::SetMasterVolume(float value)
{
    MasterVolume = BXAUDIO_CLAMP(value, 0.0f, 1.0f);
    SNDmastervol(static_cast<signed char>(MasterVolume * 127.0f));
}

void cBXAudio::SetMusicVolume(float value)
{
    MusicVolume = BXAUDIO_CLAMP(value, 0.0f, 1.0f);
    updateVolume();
}

void cBXAudio::SetSpeechVolume(float value)
{
    SpeechVolume = BXAUDIO_CLAMP(value, 0.0f, 1.0f);
}

void cBXAudio::SetSFXVolume(float value)
{
    SFXVolume = BXAUDIO_CLAMP(value, 0.0f, 1.0f);
}

void cBXAudio::IncMasterVolume()
{
    SetMasterVolume(MasterVolume + 1.0f / 11.0f);
}

void cBXAudio::IncMusicVolume()
{
    SetMusicVolume(MusicVolume + 1.0f / 11.0f);
    updateVolume();
}

void cBXAudio::IncSpeechVolume()
{
    SetSpeechVolume(SpeechVolume + 1.0f / 11.0f);
}

void cBXAudio::IncSFXVolume()
{
    SetSFXVolume(SFXVolume + 1.0f / 11.0f);
}

void cBXAudio::DecMasterVolume()
{
    SetMasterVolume(MasterVolume - 1.0f / 11.0f);
}

void cBXAudio::DecMusicVolume()
{
    SetMusicVolume(MusicVolume - 1.0f / 11.0f);
    updateVolume();
}

void cBXAudio::DecSpeechVolume()
{
    SetSpeechVolume(SpeechVolume - 1.0f / 11.0f);
}

void cBXAudio::DecSFXVolume()
{
    SetSFXVolume(SFXVolume - 1.0f / 11.0f);
}

// The menus: a choice.
void cBXAudio::PlayFrontEndSelect()
{
    SFX_Play2D(SOUND_BANK_FRONT_END, kFrontEndSound_Move);
}

// The menus: the next screen.
void cBXAudio::PlayFrontEndForward()
{
    SFX_Play2D(SOUND_BANK_FRONT_END, kFrontEndSound_Forward);
}

// The menus: the screen before, which sounds the same.
void cBXAudio::PlayFrontEndBack()
{
    SFX_Play2D(SOUND_BANK_FRONT_END, kFrontEndSound_Forward);
}

// The menus: another rider. Cuts the last one off.
void cBXAudio::PlayCharacterMove()
{
    BANKMONITOR_StopHandle(CharacterMoveHandle);
    CharacterMoveHandle = SFX_Play2D(SOUND_BANK_FRONT_END, kFrontEndSound_CharacterMove);
}

// The menus: a value that goes no further.
void cBXAudio::PlayValueLimit()
{
    SFX_Play2D(SOUND_BANK_FRONT_END, kFrontEndSound_ValueLimit);
}

// The menus: another value.
void cBXAudio::PlayValueChange()
{
    SFX_Play2D(SOUND_BANK_FRONT_END, kFrontEndSound_Move);
}

// The menus: another line of a list.
void cBXAudio::PlayListMove()
{
    SFX_Play2D(SOUND_BANK_FRONT_END, kFrontEndSound_Move);
}

// The volume that belongs to an item of the sound menu (tVolumeSetting).
float cBXAudio::GetCurrSetVolume(int which)
{
    switch (which) {
    case kVolume_Master:
        return MasterVolume;
    case kVolume_Speech:
        return SpeechVolume;
    case kVolume_SFX:
        return SFXVolume;
    case kVolume_Music:
        return MusicVolume;
    }
    return 0.0f;
}

// Lets the player hear the setting that was changed; the music plays anyway.
void cBXAudio::PlayVolumeSample(int which)
{
    switch (which) {
    case kVolume_Preset:
    case kVolume_Master:
        PlayVolumeSample(kVolume_Speech);
        PlayVolumeSample(kVolume_SFX);
        PlayVolumeSample(kVolume_Music);
        break;
    case kVolume_Speech:
        SFX_Begin(SOUND_BANK_FRONT_END, kFrontEndSound_VoiceSample);
        OPTS_VolControl(&SpeechVolume);
        SFX_End();
        break;
    case kVolume_SFX:
        SFX_Begin(SOUND_BANK_FRONT_END, kFrontEndSound_Move);
        OPTS_VolControl(&SFXVolume);
        SFX_End();
        break;
    case kVolume_Music:
        break;
    }
}

// Plays the menu's tick, at the volume setting being changed.
void cBXAudio::PlayVolumeTick(int which)
{
    switch (which) {
    case kVolume_Master:
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
        SFX_End();
        break;
    case kVolume_Speech:
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
        OPTS_VolControl(&SpeechVolume);
        SFX_End();
        break;
    case kVolume_SFX:
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
        OPTS_VolControl(&SFXVolume);
        SFX_End();
        break;
    case kVolume_Music:
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
        OPTS_VolControl(&MusicVolume);
        SFX_End();
        break;
    }
}

// The pause menu: a choice. Its three sounds are one, bent up here.
void cBXAudio::PlayMenuSelect()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
    OPTS_VolControl(&SFXVolume);
    OPTS_Bend(0x5C);
    MenuSoundHandle = SFX_End();
}

void cBXAudio::PlayMenuMove()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
    OPTS_VolControl(&SFXVolume);
    MenuSoundHandle = SFX_End();
}

// The pause menu: back. The sound is bent down.
void cBXAudio::PlayMenuBack()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Menu);
    OPTS_VolControl(&SFXVolume);
    OPTS_Bend(0x18);
    MenuSoundHandle = SFX_End();
}

void cBXAudio::PlayReplayPanelMove()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_ReplayPanelMove);
    OPTS_VolControl(&SFXVolume);
    MenuSoundHandle = SFX_End();
}

void cBXAudio::PlayReplayCameraChange()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_ReplayCameraChange);
    OPTS_VolControl(&SFXVolume);
    MenuSoundHandle = SFX_End();
}

// The riders are at the gate.
void cBXAudio::StartPreraceAmbience()
{
    SetAudioUpdateState(PRERACE_UPDATE);
}

// The countdown is about to start: the ambience ends with its last track.
void cBXAudio::EndPreraceAmbience()
{
    STREAM_Queue(SOUND_STREAM_AMBIENCE, 1000, kAmbienceTrack_End, 0);
    SetAudioUpdateState(PRECOUNT_UPDATE);
}

// Starts the ambience before the race: a stream with the course's file (data/config/intromus.inf) and its first tracks.
// With flag, only one track; Untracked queues its own in Update.
void cBXAudio::StartAmbience(int flag)
{
    char name[0x40];
    int course = gApplication.getGame()->CourseIndex;
    libc__strcpy_newlib_(name, getModelEntryName(&gApplication.ModelNames, course));
    makeLower(name);
    FileParser file("data/config/intromus.inf", 0x10);
    char path[0x40];
    char value[0x40];
    int SongFileFound = 0;
    char* section;
    while ((section = file.FindNextSection()) != 0) {
        makeLower(section);
        if (strstr(name, section) && !file.IsEOF()) {
            if (stricmp_(file.GetName(), "SONG") == 0) {
                file.AssignString("SONG", value);
                SongFileFound = 1;
                snprintf(path, sizeof(path), "data/audio/%s", value);
            }
            break;
        }
    }
    if (!SongFileFound) {
        return;
    }
    BXAUDIO_ASSERT(SongFileFound, 0x7D1);
    STREAM_Create(SOUND_STREAM_AMBIENCE, &MusicVolume, 0x10, 0x20000);
    STREAM_SetBigFile(SOUND_STREAM_AMBIENCE, path);
    int track = gGameData.Roster.Track;
    NextAmbienceTrack = 0;
    if (track != kVenueUntracked) {
        if (flag == 0) {
            int first = (SndRand() & 0x7FFF) * 3 / 0x7FFF;
            int second = (SndRand() & 0x7FFF) * (5 - first) / 0x7FFF + first + 1;
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 0x3E8, first, 0);
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 0x3E8, second, 0);
            for (int i = 0; i < 2; i++) {
                STREAM_Queue(SOUND_STREAM_AMBIENCE, 0x3E8, (SndRand() & 0x7FFF) * 4 / 0x7FFF + 4, 0);
            }
        } else {
            STREAM_Queue(SOUND_STREAM_AMBIENCE, 0x3E8, (SndRand() & 0x7FFF) * 4 / 0x7FFF + 4, 0);
        }
    }
    SPEECH_SetSync(SPEECH_NARRATOR, 1);
}

// Stops the ambience.
void cBXAudio::StopAmbience()
{
    STREAM_Destroy(SOUND_STREAM_AMBIENCE);
    SPEECH_SetSync(SPEECH_NARRATOR, 0);
    if (AmbienceMem) {
        REAL__MEM_free(AmbienceMem);
    }
    AmbienceMem = 0;
}

// Starts the current song.
void cBXAudio::StartMusic()
{
    MUSIC_Play(0, SOUND_BANK_MUSIC, &MusicVolume);
    sendUrgentEvent(0);
    SetControl(0x50);
}

// The race starts: the ambience ends, the music, the boards and the announcer begin.
void cBXAudio::StartEvent()
{
    mAudioPaused = 0;
    SetAudioUpdateState(INGAME_UPDATE);
    StopAllRiderSounds();
    StopAmbience();
    if (gGameData.Roster.Mode == kGameModeLesson) {
        SetControl(BXrand() % 100);
    } else {
        if (ReplayMode()) {
            StartMusic();
        } else {
            sendUrgentEvent(0);
        }
        MUSIC_Resume();
    }
    BeginAllRiderSound();
    SayEventStart();
}

void cBXAudio::OnAnimStarted(int category)
{
}

// Plays a sound of a rider's animation: below 0x80 one of the main bank, at the rider, else (but for 0xFF, none) one of
// the character's bank.
void cBXAudio::PlayRiderPatch(cBoarder* rider, unsigned char sound)
{
    if (static_cast<signed char>(sound) >= 0) {
        SFX_Begin(SOUND_BANK_MAIN, sound);
        OPTS_VolControl(&SFXVolume);
        OPTS_Position(&rider->Position);
        OPTS_Viewport(GetClosestCamera(rider));
        OPTS_Vanish(45.0f);
        SFX_End();
    } else if (sound < 0xFF) {
        SFX_Begin(SOUND_BANK_CHARACTER, sound - 0x80);
        OPTS_VolControl(&SpeechVolume);
        CharacterSoundHandle = SFX_End();
    }
}

// Cuts the rider's voice off, for a screen that is being left.
void cBXAudio::StopCharacterSound()
{
    BANKMONITOR_StopHandle(CharacterSoundHandle);
}

// Pauses all sound.
void cBXAudio::PauseAudio()
{
    if (mAudioPaused == 0) {
        mAudioPaused = 1;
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

// Goes on after PauseAudio.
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

// Whether a sound of this rider or object is too recent for another: its time isn't up and, if it has a handle, it
// still plays.
int cBXAudio::PlayHistoryExists(int instance)
{
    int used = mPlayHistory.Used();
    for (int i = 0; i < used; i += 4) {
        if (instance == mPlayHistory.Peek(i)) {
            int handle = mPlayHistory.Peek(i + 1);
            if (handle == 0 || BANKMONITOR_GetHandle(handle)) {
                return 1;
            }
        }
    }
    return 0;
}

// Drops the entries that have ended, stopping the sounds that are to stop then. An entry is four words, but the loop
// runs once for each word, so it goes round the buffer four times.
void cBXAudio::PlayHistoryUpdate()
{
    int count = mPlayHistory.Used();
    for (int i = 0; i < count; i++) {
        int instance = mPlayHistory.Pop();
        int handle = mPlayHistory.Pop();
        int time = mPlayHistory.Pop();
        int stop = mPlayHistory.Pop();
        if (handle != 0 && !BANKMONITOR_GetHandle(handle)) {
            continue;
        }
        if (mCounter < time) {
            mPlayHistory.Push(instance);
            mPlayHistory.Push(handle);
            mPlayHistory.Push(time);
            mPlayHistory.Push(stop);
        } else if (stop) {
            BANKMONITOR_StopHandle(handle);
        }
    }
}

// Remembers a sound until the given time. A full history drops its oldest entry, and its sound.
void cBXAudio::PlayHistoryAdd(int instance, int handle, int time, int stop)
{
    if (mPlayHistory.Full()) {
        mPlayHistory.Pop();
        BANKMONITOR_StopHandle(mPlayHistory.Pop());
        mPlayHistory.Pop();
        mPlayHistory.Pop();
    }
    mPlayHistory.Push(instance);
    mPlayHistory.Push(handle);
    mPlayHistory.Push(time);
    mPlayHistory.Push(stop);
}

// Forgets the entries of one instance.
void cBXAudio::PlayHistoryTimeout(int instance)
{
    int count = mPlayHistory.Used(); // as retail: not divided by the 4 words of an entry
    for (int i = 0; i < count; i++) {
        int entryInstance = mPlayHistory.Pop();
        int handle = mPlayHistory.Pop();
        int time = mPlayHistory.Pop();
        int stop = mPlayHistory.Pop();
        if (instance == entryInstance) {
            if (stop) {
                BANKMONITOR_StopHandle(handle);
            }
        } else {
            mPlayHistory.Push(entryInstance);
            mPlayHistory.Push(handle);
            mPlayHistory.Push(time);
            mPlayHistory.Push(stop);
        }
    }
}

// Sends the music its event 7, and nothing for any other number. Nothing calls it.
void cBXAudio::func_001FDF10(int value)
{
    if (value == 7) {
        MUSIC_Event(7);
        SetControl(99);
    }
}

// ONLINE: what the scripts of the game's own gates play as they open (WorldSound), for other games' courses.
void cBXAudio::GateOpens()
{
    SFX_Begin(SOUND_BANK_TRACK, 112);
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

// Sends the music an event from 1 to 7. Nothing calls it.
void cBXAudio::func_001FDF58(int value)
{
    value++;
    if (value > 7) {
        value = 7;
    }
    if (value < 1) {
        value = 1;
    }
    MUSIC_Event(value);
    SetControl(99);
}

// One of two sounds of the course's bank, 0x50 or 0x51. Nothing calls it.
void cBXAudio::func_001FDFA0(int value)
{
    int patch = SNDOPTS_MAX(SNDOPTS_MIN(value + 0x50, 0x51), 0x50);
    SFX_Begin(SOUND_BANK_TRACK, patch);
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

// Two riders bump into each other: louder the faster they go together.
void cBXAudio::RiderCollision(cBoarder* rider, cBoarder* other)
{
    const t4Vector& pos = rider->Position;
    if (!CameraInRange(pos, 45.0f) || !InCameraView(pos, 45.0f)) {
        return;
    }
    if (!PlayHistoryExists(rider->AIIndex + 0x100)) {
        int vol = interpolateSoundCurve(kSoundCurve_RiderHit, static_cast<int>(rider->Speed + other->Speed));
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_RiderHit);
        OPTS_Vol(vol);
        OPTS_VolControl(&SFXVolume);
        OPTS_Vanish(45.0f);
        OPTS_Viewport(GetClosestCamera(&rider->Position));
        OPTS_Position(&rider->Position);
        int handle = SFX_End();
        PlayHistoryAdd(rider->AIIndex + 0x100, handle, mCounter + kSoundRepeatDelay, 0);
    }
}

// A rider hits a wall.
void cBXAudio::WallCollision(cBoarder* rider)
{
    if (!PlayHistoryExists(rider->AIIndex + 0x100)) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_WallHit);
        OPTS_VolControl(&SFXVolume);
        OPTS_Vanish(45.0f);
        OPTS_Viewport(GetClosestCamera(&rider->Position));
        OPTS_Position(&rider->Position);
        int handle = SFX_End();
        PlayHistoryAdd(rider->AIIndex + 0x100, handle, mCounter + kSoundRepeatDelay, 0);
    }
}

// The rider is passed on; cBXAudio::SayWipeout is in sound/bxspeech.
void cBXAudio::SayRiderWipeout(cBoarder* rider)
{
    SayWipeout(rider);
}

// A beep of the countdown.
void cBXAudio::CountdownBeep()
{
    SFX_Play2D(SOUND_BANK_MAIN, kRaceSound_CountdownBeep);
}

// The focused player hits another rider: the blow, at most once in two seconds, and what the victim says.
void cBXAudio::Punch(cBoarder* puncher, cBoarder* victim)
{
    if (GetFocusRider() == puncher) {
        int now = gApplication.TimerTick;
        if (now - gLastPunchSoundTick > 120) {
            SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Punch);
            OPTS_VolControl(&SFXVolume);
            SFX_End();
            gLastPunchSoundTick = now;
            SayBumped(victim, 2.0f);
        }
    }
}

// A rider hits an instance that has a collision sound.
void cBXAudio::CollisionSound(cBoarder* rider)
{
    if (GetFocusRider() == rider) {
        SayCollision(rider);
    }
}

// The surface's sound for a player's board that leaves the ground, louder the faster it slips sideways: Lift's second
// half. Nothing calls it.
void cBXAudio::PlayLiftSound(cBoarder* rider)
{
    if (rider->Driver != kDriver_Player) {
        return;
    }
    int vol = BXAUDIO_CLAMP(BXAUDIO_SCALE(GetSlipSpeed(rider), 1000), 64, 127);
    SFX_Begin(SOUND_BANK_MAIN, Surface(rider) * kBoardSoundsPerSurface + kBoardSound_Lift);
    OPTS_Vol(vol);
    OPTS_VolControl(&SFXVolume);
    OPTS_Position(&rider->Position);
    OPTS_Viewport(GetClosestCamera(rider));
    SFX_End();
}

// The rider takes off: the speech's remark for a long jump, then the surface's sound.
void cBXAudio::Lift(cBoarder* rider)
{
    if (rider->AirPredictor.getTotalAirTime() > 2.0f) {
        SayHugeAir(rider);
    }
    if (rider->Driver != kDriver_Player) {
        return;
    }
    int vol = BXAUDIO_CLAMP(BXAUDIO_SCALE(GetSlipSpeed(rider), 1000), 64, 127);
    SFX_Begin(SOUND_BANK_MAIN, Surface(rider) * kBoardSoundsPerSurface + kBoardSound_Lift);
    OPTS_Vol(vol);
    OPTS_VolControl(&SFXVolume);
    OPTS_Position(&rider->Position);
    OPTS_Viewport(GetClosestCamera(rider));
    SFX_End();
}

// A board lands: louder the harder it does. A computer rider's only near a camera.
void cBXAudio::Land(cBoarder* rider)
{
    if (rider->Driver != kDriver_Player && !CameraInRange(rider->Position, 45.0f)) {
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
    SFX_Begin(SOUND_BANK_MAIN, patch);
    OPTS_Vol(vol);
    OPTS_VolControl(&SFXVolume);
    OPTS_Position(&rider->Position);
    OPTS_Viewport(GetClosestCamera(rider));
    SFX_End();
}

// A player winds up for a flip.
void cBXAudio::PlayFlipWindUp(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_FlipWindUp);
        OPTS_VolControl(&SFXVolume);
        OPTS_Position(&rider->Position);
        OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

// A player winds up for a spin.
void cBXAudio::PlaySpinWindUp(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_SpinWindUp);
        OPTS_VolControl(&SFXVolume);
        OPTS_Position(&rider->Position);
        OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

void cBXAudio::Tweak(cBoarder* rider)
{
}

// Fades out what RiderSoundHandles holds for the rider. Nothing in the program sets a handle.
void cBXAudio::FadeRiderSound(cBoarder* rider)
{
    int handle = RiderSoundHandles[rider->AIIndex];
    if (handle != -1) {
        cBankMonitorInstance* instance = BANKMONITOR_GetHandle(handle);
        if (instance) {
            instance->Fade(0.1f, -1);
        }
        RiderSoundHandles[rider->AIIndex] = -1;
    }
}

void cBXAudio::func_00200AA8(int piece)
{
}

// Another section of the boost bar is full.
void cBXAudio::PlayBoostSectionFull()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_BoostSectionFull);
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

// A rider is put back on the course; the voice that speaks is cut off.
void cBXAudio::PlayReset()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_Reset);
    OPTS_VolControl(&SFXVolume);
    SFX_End();
    STREAM_Purge(SOUND_STREAM_CHARACTER);
}

// A trick has been landed: a sound of the music's own bank.
void cBXAudio::PlayTrickLandedSound()
{
    SFX_Begin(SOUND_BANK_MUSIC, 0x40);
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

// Plays the sound three times, a quarter of a second apart.
void cBXAudio::PlayTrickGoalSound()
{
    MONITOR_Create(250, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback), &SFXVolume,
                   SOUND_BANK_MAIN, kRaceSound_TrickGoal, 127, 0);
    MONITOR_Create(500, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback), &SFXVolume,
                   SOUND_BANK_MAIN, kRaceSound_TrickGoal, 127, 0);
    MONITOR_Create(750, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback), &SFXVolume,
                   SOUND_BANK_MAIN, kRaceSound_TrickGoal, 127, 0);
}

void cBXAudio::PlayFlipbookOpen()
{
    SFX_Begin(SOUND_BANK_FRONT_END, kFrontEndSound_FlipbookOpen);
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

// The boost bar is full: its sound and, if no turbo is on, a check in three seconds that it gets used.
void cBXAudio::StartTurboUseCheck(cBoarder* rider)
{
    if (ReplayMode() != 0) {
        return;
    }
    if (rider->Driver == kDriver_Player) {
        MONITOR_Create(500, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback), &SFXVolume,
                       SOUND_BANK_MAIN, kRaceSound_MaxPower, 127, 0);
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
        if (mTurboRef == 0) {
            MONITOR_Create(3000, static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck), rider, 0, 0, 0, 0);
        }
    }
}

// The check: the announcer reminds the player if the bar is still full.
int cBXAudio::TurboUseCheck(cMonitorInstance* Inst)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    if (mTurboRef == 0 && rider->BoostPowerBar > 0.875f) {
        SayTurboUse(rider);
    }
    return 1;
}

// A player's rider starts to use the turbo: the sound for how much there is, and a second one on request.
void cBXAudio::TurboOn(cBoarder* rider, int flag)
{
    if (ReplayMode() != 0) {
        return;
    }
    if (rider->Driver == kDriver_Player) {
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
        int patch = kRaceSound_TurboLow;
        if (rider->BoostPowerBar > 0.66599226f) {
            patch = kRaceSound_TurboHigh;
        } else if (rider->BoostPowerBar > 0.33362994f) {
            patch = kRaceSound_TurboMiddle;
        }
        if (mTurboRef == 0) {
            SFX_Begin(SOUND_BANK_MAIN, patch);
            OPTS_VolControl(&SFXVolume);
            mTurboHandle = SFX_End();
        }
        if (flag) {
            SFX_Begin(SOUND_BANK_MAIN, patch - kRaceSound_TurboHigh + kRaceSound_TurboPress);
            OPTS_VolControl(&SFXVolume);
            SFX_End();
        }
        mTurboRef++;
    }
}

// A player's turbo ends; the sound stops with the last one.
void cBXAudio::TurboOff(cBoarder* rider)
{
    if (ReplayMode() != 0) {
        return;
    }
    if (rider->Driver == kDriver_Player) {
        mTurboRef--;
        BXAUDIO_ASSERT(mTurboRef >= 0, 0xAEA);
        if (mTurboRef == 0) {
            BANKMONITOR_StopHandle(mTurboHandle);
        }
    }
}

// A player asks for the turbo and has no boost.
void cBXAudio::TurboDeny(cBoarder* rider)
{
    if (rider->Driver == kDriver_Player) {
        MONITOR_DestroyAll(static_cast<tMonitorCallback>(&cBXAudio::TurboUseCheck));
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_TurboDeny);
        OPTS_VolControl(&SFXVolume);
        SFX_End();
        SayTurboDeny();
    }
}

// A player takes the lead (the ranking calls it when the first place changes); not again for two seconds.
void cBXAudio::PlayTookLeadSound(cBoarder* rider)
{
    if (!PlayHistoryExists(kPlayHistory_TookLead) && rider->Driver == kDriver_Player) {
        SFX_Begin(SOUND_BANK_MAIN, kRaceSound_TookLead);
        OPTS_VolControl(&SFXVolume);
        int handle = SFX_End();
        PlayHistoryAdd(kPlayHistory_TookLead, handle, mCounter + 200, 0);
    }
}

// A trick multiplier, by how much.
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
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

// A time bonus, by how many seconds.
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
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

// The points of a trick are being counted.
void cBXAudio::PlayPointsCount()
{
    SFX_Begin(SOUND_BANK_MAIN, kRaceSound_PointsCount);
    OPTS_VolControl(&SFXVolume);
    SFX_End();
}

void cBXAudio::CheerFinish(cBoarder* rider)
{
}

// None of the SWAP banks is loaded.
void cBXAudio::ClearBankUse()
{
    for (int i = 15; i >= 0; i--) {
        BankLoaded[i] = 0;
    }
}

// For the board programs, without a sign: how fast the board slips sideways.
int GetSlipSpeed(cBoarder* rider)
{
    int value = EA::Math::floatToInt(rider->SlipDir * rider->Velocity);
    return value < 0 ? -value : value;
}

// For the board programs: how hard the edge digs in.
int GetDigForce(cBoarder* rider)
{
    int value = EA::Math::floatToInt(rider->DigForce);
    return value < 0 ? -value : value;
}

// For the board programs: how far the rider leans, 0 to 127.
int GetLeanAmount(cBoarder* rider)
{
    int value = EA::Math::floatToInt(rider->Lean.X * 127.0f);
    return value < 0 ? -value : value;
}

// For the board programs: a quarter of the slip and twice the dig.
int GetBoardAmount(cBoarder* rider)
{
    int a = GetSlipSpeed(rider);
    int b = GetDigForce(rider);
    return (a >> 2) + (b << 1);
}

// For the board programs: GetBoardAmount and the slip.
int GetBendAmount(cBoarder* rider)
{
    int a = GetBoardAmount(rider);
    return a + GetSlipSpeed(rider);
}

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
    program->Free(); // ONLINE
    program->CodePos = 0;
    program->StackDepth = 0;
    file->rewind();
    program->Code = code;
    file->FindSection(surface);
    file->FindSection(sound);
    while (!file->IsEOF() && program->CodePos < 0x3F0) { // ONLINE: as much as fits
        char* name = file->GetName();
        if (stricmp_("LOAD", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_LOAD;
            name = file->GetName();
            if (stricmp_("SLIP", name) == 0) {
                program->Code[program->CodePos++] = kBoardSource_Slip;
            } else if (stricmp_("DIG", name) == 0) {
                program->Code[program->CodePos++] = kBoardSource_Dig;
            } else if (stricmp_("LEAN", name) == 0) {
                program->Code[program->CodePos++] = kBoardSource_Lean;
            } else if (stricmp_("BOARD", name) == 0) {
                program->Code[program->CodePos++] = kBoardSource_Board;
            } else if (stricmp_("BEND", name) == 0) {
                program->Code[program->CodePos++] = kBoardSource_Bend;
            }
        } else if (stricmp_("LOADCONST", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_LOAD_CONST;
            emitInt(program, file->GetInt());
        } else if (stricmp_("MAP", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_MAP;
            emitInt(program, file->GetInt());
        } else if (stricmp_("SQUARE", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_SQUARE;
        } else if (stricmp_("SQRT", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_SQRT;
        } else if (stricmp_("LOG", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_LOG;
        } else if (stricmp_("ADD", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_ADD;
            emitInt(program, file->GetInt());
        } else if (stricmp_("SUB", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_SUB;
            emitInt(program, file->GetInt());
        } else if (stricmp_("MUL", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_MUL;
            emitInt(program, file->GetInt());
        } else if (stricmp_("DIV", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_DIV;
            emitInt(program, file->GetInt());
        } else if (stricmp_("NEG", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_NEG;
        } else if (stricmp_("ABS", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_ABS;
        } else if (stricmp_("BOUND", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_BOUND;
            emitInt(program, file->GetInt());
            emitInt(program, file->GetInt());
        } else if (stricmp_("PUSH", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_PUSH;
        } else if (stricmp_("POP", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_POP;
        } else if (stricmp_("SADD", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_SADD;
        } else if (stricmp_("SSUB", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_SSUB;
        } else if (stricmp_("SMUL", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_SMUL;
        } else if (stricmp_("SDIV", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_SDIV;
        } else if (stricmp_("ASSIGNVOL", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_ASSIGN_VOL;
        } else if (stricmp_("ASSIGNBEND", name) == 0) {
            program->Code[program->CodePos++] = BOARD_OP_ASSIGN_BEND;
        }
    }
    program->Code[program->CodePos++] = BOARD_OP_END;
    unsigned char* block = new unsigned char[program->CodePos];
    memcpy(block, code, program->CodePos);
    program->Code = block;
    program->Length = program->CodePos;
    return program;
}

// Descriptive name: reads the program's next byte.
static inline int nextByte(tBoardProg* program)
{
    ASSERT(program);
    ASSERT(program->Code);
    if (program->CodePos >= program->Length) { // ONLINE
        return BOARD_OP_END;
    }
    int op = program->Code[program->CodePos++];
    return op;
}

// Descriptive name: reads the int emitInt wrote.
static inline int readInt(tBoardProg* program)
{
    int value = 0;
    for (int i = 0; i < 4; i++) {
        value |= nextByte(program) << (i * 8);
    }
    return value;
}

// Descriptive name: puts a value on the program's stack.
static inline void push(tBoardProg* program, int value)
{
    if (program->StackDepth < 16) { // ONLINE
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
    int value;
    int done = 0;
    program->CodePos = 0;
    program->StackDepth = 0;
    while (!done) {
        switch (nextByte(program)) {
        case BOARD_OP_LOAD:
            switch (nextByte(program)) {
            case kBoardSource_Slip:
                program->Value = GetSlipSpeed(rider);
                break;
            case kBoardSource_Dig:
                program->Value = GetDigForce(rider);
                break;
            case kBoardSource_Lean:
                program->Value = GetLeanAmount(rider);
                break;
            case kBoardSource_Board:
                program->Value = GetBoardAmount(rider);
                break;
            case kBoardSource_Bend:
                program->Value = GetBendAmount(rider);
                break;
            }
            break;
        case BOARD_OP_LOAD_CONST:
            program->Value = readInt(program);
            break;
        case BOARD_OP_MAP: {
            int range = readInt(program);
            if (range) { // ONLINE
                program->Value = BXAUDIO_SCALE(program->Value, range);
            }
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
            if (int by = readInt(program)) { // ONLINE
                program->Value = static_cast<int>(static_cast<long long>(program->Value) / by);
            }
            break;
        case BOARD_OP_NEG:
            program->Value = -program->Value;
            break;
        case BOARD_OP_ABS:
            value = program->Value;
            if (value < 0) {
                program->Value = -value;
            }
            break;
        case BOARD_OP_BOUND: {
            int low = readInt(program);
            value = program->Value;
            int high = readInt(program);
            program->Value = BXAUDIO_CLAMP(value, low, high);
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
            push(program, b ? static_cast<int>(static_cast<long long>(a) / b) : 0); // ONLINE
            break;
        }
        case BOARD_OP_ASSIGN_VOL:
            *vol = program->Value;
            break;
        case BOARD_OP_ASSIGN_BEND:
            *bend = program->Value;
            break;
        case BOARD_OP_END:
            done = 1;
            break;
        }
    }
}

// Sets the wind's volume from how fast the focused rider slips sideways, not from his speed. While he is on a long jump
// UpdateJumpFade sets it.
void cBXAudio::HandleWind(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = GetFocusRider();
    if (gWindFadesMusic == 0) {
        int vol = interpolateSoundCurve(kSoundCurve_Wind, GetSlipSpeed(rider));
        vol = SNDOPTS_MAX(SNDOPTS_MIN(vol, 127), 0);
        mWindVolume = vol / 127.0f * SFXVolume;
    }
}

// The chatter's volume and bend from the slip speed; silent off the ground.
void cBXAudio::HandleChatter(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int vol = 0;
    int pitch = 0x40;
    if (rider->MotionState == MS_Ground) {
        int speed = GetSlipSpeed(rider);
        vol = interpolateSoundCurve(kSoundCurve_ChatterVolume, speed);
        pitch = interpolateSoundCurve(kSoundCurve_ChatterBend, speed);
    }
    Inst->mBaseVol = vol;
    Inst->SetPitchBend(pitch);
}

// The player's glide sound: tells the rider's landing and take-off apart by the change of his motion state, then
// sets the volume and the bend from the surface's program.
void cBXAudio::HandleGlide(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int state = rider->MotionState;
    if (state != rider->SoundMotionState) {
        rider->SoundMotionState = state;
        switch (state) {
        case MS_Air:
            if (rider->AirPredictor.getTotalAirTime() > 0.5f && GetFocusRider() == rider) {
                MUSIC_StartBeatMonitor();
            }
            Lift(rider);
            break;
        case MS_Ground:
        case MS_Railslide:
            if (rider->ControlState != CS_Wipeout) {
                Land(rider);
            }
            MUSIC_StopBeatMonitor();
            break;
        default:
            MUSIC_StopBeatMonitor();
            break;
        }
    }
    int vol = 0;
    int pitch = 0x40;
    if (state != MS_Air) {
        int surface = Surface(rider);
        if (surface != rider->GlideSurface) {
            rider->GlideSurface = surface;
            Inst->Reset();
            BeginGlide(rider, surface);
        } else {
            RunBoardProgram(&GlidePrograms[surface], rider, &vol, &pitch);
        }
    }
    Inst->mBaseVol = vol;
    Inst->SetPitchBend(pitch);
}

// The same for a computer rider, whose landings don't stop the music's beats.
void cBXAudio::HandleAIGlide(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int state = rider->MotionState;
    if (state != rider->SoundMotionState) {
        rider->SoundMotionState = state;
        switch (state) {
        case MS_Air:
            if (rider->AirPredictor.getTotalAirTime() > 0.5f && GetFocusRider() == rider) {
                MUSIC_StartBeatMonitor();
            }
            Lift(rider);
            break;
        case MS_Ground:
        case MS_Railslide:
            if (rider->ControlState != CS_Wipeout) {
                Land(rider);
            }
            break;
        }
    }
    int vol = 0;
    int pitch = 0x40;
    if (state < MS_Static) {
        if (state >= MS_Ground) {
            int surface = Surface(rider);
            if (surface != rider->GlideSurface) {
                rider->GlideSurface = surface;
                Inst->Reset();
                BeginGlide(rider, Surface(rider));
            }
            RunBoardProgram(&AIGlidePrograms[Surface(rider)], rider, &vol, &pitch);
        }
    }
    Inst->mBaseVol = vol;
    Inst->SetPitchBend(pitch);
}

// The carve sound's volume and bend from the surface's program; silent in the air.
void cBXAudio::HandleCarve(cBankMonitorInstance* Inst, float Time)
{
    cBoarder* rider = static_cast<cBoarder*>(Inst->mPtr);
    int vol = 0;
    int pitch = 0x40;
    if (rider->MotionState != MS_Air) {
        int surface = Surface(rider);
        if (surface != rider->CarveSurface) {
            rider->CarveSurface = surface;
            Inst->Reset();
            BeginCarve(rider, Surface(rider));
        }
        RunBoardProgram(&CarvePrograms[Surface(rider)], rider, &vol, &pitch);
    }
    Inst->mBaseVol = vol;
    Inst->SetPitchBend(pitch);
}

// Fades the music out, and the wind in, while the focused rider is on a long jump.
void cBXAudio::UpdateJumpFade()
{
    cBoarder* rider = GetFocusRider();
    float airTime = rider->MotionState == MS_Air ? rider->AirPredictor.getTotalAirTime() : 0.0f;
    BeatVolume = 16.0f / 127.0f;
    gWindFadesMusic = 0;
    cReplay* replay = getReplay();
    if ((replay == 0 || replay->AutoReplay == 0) && airTime > 0.5f) {
        const int lowest = 0x10;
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
            BeatVolume = (127 - (vol - lowest)) / 127.0f;
            fade = 127.0f - (127.0f - level) * part;
            vol = static_cast<signed char>(BXAUDIO_CLAMP(fade, level, 127.0f));
            mWindVolume = (127 - vol) / 127.0f;
            MUSIC_SetVolume(vol);
        } else {
            mWindVolume = (127.0f - level) / 127.0f;
            MUSIC_SetVolume(static_cast<signed char>(level));
            BeatVolume = 1.0f;
        }
        mWindVolume *= SFXVolume;
    } else {
        MUSIC_SetVolume(127);
    }
    BeatVolume *= MusicVolume;
}

// The build that was sold does nothing with a failed assertion.
void cBXAudio::SndAssert(int passed, const char* test, const char* file, int line)
{
}

// The preset before this one; before the first comes silence.
void cBXAudio::PrevPreset()
{
    if (mPreset == kSoundPreset_All) {
        mPreset = kSoundPreset_NoSound;
    } else {
        mPreset--;
    }
    SetPreset(mPreset);
}

void cBXAudio::NextPreset()
{
    if (++mPreset == kSoundPreset_Count) {
        mPreset = kSoundPreset_All;
    }
    SetPreset(mPreset);
}

// Applies one of the six fixed volume presets and remembers it (SSX 3's SetPreset).
void cBXAudio::SetPreset(int mode)
{
    const float kLevel = 10.0f / 11.0f;
    mPreset = mode;
    switch (mode) {
    case kSoundPreset_All:
        SetMusicVolume(kLevel);
        SetSpeechVolume(kLevel);
        SetSFXVolume(kLevel);
        break;
    case kSoundPreset_NoSpeech:
        SetMusicVolume(kLevel);
        SetSpeechVolume(0.0f);
        SetSFXVolume(kLevel);
        break;
    case kSoundPreset_NoMusic:
        SetMusicVolume(0.0f);
        SetSpeechVolume(kLevel);
        SetSFXVolume(kLevel);
        break;
    case kSoundPreset_SFXOnly:
        SetMusicVolume(0.0f);
        SetSpeechVolume(0.0f);
        SetSFXVolume(kLevel);
        break;
    case kSoundPreset_MusicOnly:
        SetMusicVolume(kLevel);
        SetSpeechVolume(0.0f);
        SetSFXVolume(0.0f);
        break;
    case kSoundPreset_NoSound:
        SetMusicVolume(0.0f);
        SetSpeechVolume(0.0f);
        SetSFXVolume(0.0f);
        break;
    }
}

// Whether a replay is playing back.
int cBXAudio::ReplayMode()
{
    cReplay* replay = getReplay();
    if (replay != 0 && replay->isPlayback()) {
        return 1;
    }
    return 0;
}

// The announcer may name a trick again.
void cBXAudio::allowTrickSpeech()
{
    NumTrickNamesSaid = 0;
    MaySayTrickName = 1;
}

void cBXAudio::SetRailSurface(int value)
{
    RailSurface = static_cast<tRailSurface>(value);
}

int cBXAudio::GetAudioUpdateState()
{
    return mAudioUpdateState;
}

int* cBXAudio::GetPresetPtr()
{
    return &mPreset;
}

float* cBXAudio::GetSFXVolumePtr()
{
    return &SFXVolume;
}

float* cBXAudio::GetSpeechVolumePtr()
{
    return &SpeechVolume;
}

float* cBXAudio::GetMusicVolumePtr()
{
    return &MusicVolume;
}

float* cBXAudio::GetMasterVolumePtr()
{
    return &MasterVolume;
}

float cBXAudio::GetSFXVolume()
{
    return SFXVolume;
}

float cBXAudio::GetSpeechVolume()
{
    return SpeechVolume;
}

float cBXAudio::GetMusicVolume()
{
    return MusicVolume;
}

float cBXAudio::GetMasterVolume()
{
    return MasterVolume;
}

int cBXAudio::GetPreset()
{
    return mPreset;
}

unsigned int cBXAudio::SndRand()
{
    return BXrand();
}

tBoardProg::~tBoardProg()
{
    delete Code;
}

// Bends the sound's pitch.
void cBankMonitorInstance::SetPitchBend(int bend)
{
    SNDpitchbend(mHandle, bend);
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
float gMusicVolumeScale = 1.0f;

int gWindFadesMusic = 0;

cBXAudio* gpBXAudio = 0;

// The unit's small variables.
int gLastPunchSoundTick = 0;

} // namespace ssx::online::ssx1::sound
