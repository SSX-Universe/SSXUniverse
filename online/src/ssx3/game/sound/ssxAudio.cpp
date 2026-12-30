// Copied from SSX 3 (the decomp's src/sound/ssxAudio.cpp).
#include "sound/ssxaudio.h"
#include "sound/fileparser.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// The tuning scales the volume controls and the character channels are multiplied by.
static float gSFXScaling = 1.0f;
float gMusicScaling = 1.0f;
static float gCharSpchScaling = 1.0f;
static float gDJSpchScaling = 1.0f;
static float gPASpchScaling = 1.0f;
static float gBoardScaling = 1.0f;
static float gCollisionScaling = 1.0f;
static float gAmbientScaling = 1.0f;
static float gArcadeSFXScaling = 1.0f;
static float gArcadeSpeechScaling = 1.0f;
static float gMobyScaling = 1.0f;
static float gKaoriScaling = 1.0f;
static float gAerielScaling = 1.0f;
static float gMacScaling = 1.0f;
static float gZoeScaling = 1.0f;
static float gGrommetScaling = 1.0f;
static float gEliseScaling = 1.0f;
static float gRocoScaling = 1.0f;
static float gPsymonScaling = 1.0f;
static float gDeiterScaling = 1.0f;

// Sets a sound's azimuth and elevation from where it is relative to its viewport's camera, and returns its
// squared distance in metres.
float cSSXAudio::Calc3DPos(const cBankMonitorInstance* instance, SNDPLAYOPTS* opts)
{
    const t4Vector* pos = instance->mPosition;
    // ONLINE: what isn't a player's own is heard from the camera that is nearest to it now, not from the one that was as it
    // began; the game has those of computer riders and of what moves on the course from the first view alone.
    int view = instance->mTwoPlayerPan ? instance->mViewport : GetClosestCamera(pos);
    t3Vector rel(SoundWorld->Views[view].CamMat * t4Vector(pos->x, pos->y, pos->z, 1.0f));
    rel.z += -100.0f;
    rel.y += 25.0f;
    rel.x *= 0.01f;
    rel.y *= 0.01f;
    rel.z *= 0.01f;
    if (instance->mTwoPlayerPan) {
        opts->azimuth = SoundWorld->SideAzimuth(instance->mTwoPlayerSide); // ONLINE: SideAzimuth
    } else {
        opts->azimuth = static_cast<int>(EA::Math::fATan2(rel.x, rel.z) * (32768.0f / EA::Math::kPi));
    }
    opts->elevation = static_cast<int>(
        EA::Math::fATan2(rel.y, EA::Math::fSqrt(rel.x * rel.x + rel.z * rel.z)) * (32768.0f / EA::Math::kPi));
    return rel.x * rel.x + rel.y * rel.y + rel.z * rel.z;
}

void cSSXAudio::Update(float elapsed)
{
    CROWD_Update(); // cController::Update's, which comes first in the game
    SPEECH_Update();
    BANKMONITOR_Update(elapsed);
    MUSIC_Update();
    if (mDuckStream != 3) {
        if (!mDuckedStreamHasStarted) {
            if (GetStreamSys()->STREAM_Playing(mDuckStream)) {
                mDuckedStreamHasStarted = true;
            }
        } else if (!GetStreamSys()->STREAM_Playing(mDuckStream)) {
            DuckToStream(3, 0.5f, 1.0f);
        }
    }
    UpdateDuck();
    UpdateMix();
    UpdateMusic();
    if (!mAudioPaused) {
        UpdateMusicFadeIn();
    }
    PlayHistoryUpdate();
    if (SoundWorld->State == 4) {
        UpdateLift();
    } else { // ResetLift
        for (int i = 0; i < SoundWorld->getNumRiders(); i++) {
            SoundWorld->getRider(i)->NeedLift = false;
        }
    }
    UpdateTrackBanks();
    UpdateBoostBar();
    UpdateLandedUber();
    UpdateTone();
}

// The rider the sounds follow. view -1: the local human with the best race ranking; -2: the first local
// human; otherwise the rider in that view.
cSoundRider* cSSXAudio::GetFocusRider(int view)
{
    if (view == -1) {
        int focus = 0;
        int bestRanking = 30000;
        for (int i = 0; i < SoundWorld->getNumPlayers(); i++) {
            cSoundRider* rider = SoundWorld->getRider(i);
            if (rider->isLocalHuman() && rider->RaceRanking < bestRanking) {
                bestRanking = rider->RaceRanking;
                focus = i;
            }
        }
        return SoundWorld->getRider(focus);
    }
    if (view == -2) {
        for (int i = 0; i < SoundWorld->getNumRiders(); i++) {
            cSoundRider* rider = SoundWorld->getRider(i);
            if (rider->isLocalHuman()) {
                return rider;
            }
        }
    } else {
        for (int i = 0; i < SoundWorld->getNumRiders(); i++) {
            cSoundRider* rider = SoundWorld->getRider(i);
            if (rider->ViewIndex == view) {
                return rider;
            }
        }
    }
    return SoundWorld->getRider(0);
}

// Banks 8 and 9 hold the sounds that come with a track section.
void cSSXAudio::AttachAudioBank(unsigned int id)
{
    tResourceID rid(id);
    int bank = rid.m_Index;
    if (bank < 0 || bank > 1) { // ONLINE: the game has two
        return;
    }
    if (SoundWorld->Library->BANK_LoadCourse(bank + 8, id)) {
        mTrackBankLoaded[bank] = 1;
        mTrackBankLoadedSection[bank] = rid.m_Section;
    }
}

// Stops the section's sounds and detaches its bank.
void cSSXAudio::UnAttachAudioBank(unsigned int id)
{
    tResourceID rid(id);
    int bank = rid.m_Index;
    if (bank < 0 || bank > 1) { // ONLINE: the game has two
        return;
    }
    if (mTrackBankLoadedSection[bank] == rid.m_Section) {
        switch (bank) {
        case 0:
            BANKMONITOR_StopBank(8, 0.0f);
            break;
        default:
            StopTone(0.0f);
            BANKMONITOR_StopBank(9, 0.0f);
            break;
        }
        if (mTrackBankLoaded[bank]) {
            SoundWorld->Library->BANK_Forget(bank + 8);
            mTrackBankLoaded[bank] = 0;
            mTrackBankLoadedSection[bank] = -1;
        }
    }
}

// A rider finished: ends their sounds and, for the focus rider, starts the finish music and speech.
void cSSXAudio::OnFinishEvent(cSoundRider* rider)
{
    if (rider == GetFocusRider(rider->ViewIndex)) {
        CROWD_PlayTrick(2, rider->ViewIndex);
        WipeoutSlideEnd(rider);
        WipeoutTumbleEnd(rider);
        EndUberSpin(rider);
        GetMusicSys()->MUSIC_EventIfChanged(10);
        // ONLINE: everybody's race is one of several players (the game's multiplayer path).
        if (SoundWorld->Race) {
            PlayPAFinishLine(rider);
        } else {
            FinishPASpeech(rider, false, -1);
        }
    }
}

// Stops the uber spin and every rider's wipeout sounds.
void cSSXAudio::ResetAudioVariables()
{
    EndUberSpin(0);
    int numRiders = SoundWorld->getNumRiders();
    for (int i = 0; i < numRiders; i++) {
        WipeoutSlideEnd(SoundWorld->getRider(i));
        WipeoutTumbleEnd(SoundWorld->getRider(i));
    }
    if (mTurboRef > 0) {
        GetStreamSys()->BANKMONITOR_StopHandle(mTurboHandle, 0.0f, MONITOR_BANK);
        mTurboRef = 0;
    }
}

// Sets a control's volume (0 to 1) and reapplies it.
void cSSXAudio::SetCurrVolume(eVolumeControl control, float volume)
{
    volume = ps2_max((ps2_min(volume, 1.0f)), 0.0f); // g++ min/max operators; fMin/fMax do not match here
    tSoundVolume& info = mSoundVolume[control];
    switch (control) {
    case keVolumeControl_Master:
        info.setVolume = volume;
        info.curVolume = volume;
        break;
    case keVolumeControl_Music:
        info.setVolume = volume;
        info.curVolume = volume * gMusicScaling;
        MUSIC_Update();
        break;
    case keVolumeControl_DJ:
        info.setVolume = volume;
        info.curVolume = volume * gDJSpchScaling;
        break;
    case keVolumeControl_PA:
        info.setVolume = volume;
        info.curVolume = volume * gPASpchScaling;
        break;
    case keVolumeControl_Character:
        info.setVolume = volume;
        info.curVolume = volume * gCharSpchScaling;
        break;
    case keVolumeControl_SFX:
        info.setVolume = volume;
        info.curVolume = volume * gSFXScaling;
        break;
    case keVolumeControl_Board:
        info.setVolume = volume;
        info.curVolume = volume * gBoardScaling;
        break;
    case keVolumeControl_Collision:
        info.setVolume = volume;
        info.curVolume = volume * gCollisionScaling;
        break;
    case keVolumeControl_Ambient:
        info.setVolume = volume;
        info.curVolume = volume * gAmbientScaling;
        break;
    case keVolumeControl_ArcadeSFX:
        info.setVolume = volume;
        info.curVolume = volume * gArcadeSFXScaling;
        break;
    case keVolumeControl_ArcadeSpeech:
        info.setVolume = volume;
        info.curVolume = volume * gArcadeSpeechScaling;
        break;
    }
    info.duckedVolume = info.curVolume;
    info.appliedVolume = info.duckedVolume * mMixLevel[control];
    switch (control) {
    case keVolumeControl_Master:
        SoundWorld->Library->SNDmastervol(static_cast<char>(info.appliedVolume * 127.0f));
        break;
    case keVolumeControl_Music:
        MUSIC_Update();
        break;
    case keVolumeControl_Character:
        mCharacterAppliedVolume[0] = info.appliedVolume * gMobyScaling;
        mCharacterAppliedVolume[1] = info.appliedVolume * gKaoriScaling;
        mCharacterAppliedVolume[2] = info.appliedVolume * gAerielScaling;
        mCharacterAppliedVolume[3] = info.appliedVolume * gMacScaling;
        mCharacterAppliedVolume[4] = info.appliedVolume * gZoeScaling;
        mCharacterAppliedVolume[5] = info.appliedVolume * gGrommetScaling;
        mCharacterAppliedVolume[6] = info.appliedVolume * gEliseScaling;
        mCharacterAppliedVolume[7] = info.appliedVolume * gRocoScaling;
        mCharacterAppliedVolume[8] = info.appliedVolume * gPsymonScaling;
        mCharacterAppliedVolume[9] = info.appliedVolume * gDeiterScaling;
        break;
    }
}

float cSSXAudio::GetCurrSetVolume(eVolumeControl control)
{
    return mSoundVolume[control].setVolume;
}

float cSSXAudio::GetCurrAppliedVolume(eVolumeControl control, int channel)
{
    if (control != keVolumeControl_Character || channel >= 10) {
        return mSoundVolume[control].appliedVolume;
    }
    return mCharacterAppliedVolume[channel];
}

// The applied volume a sound should follow; the first ten character channels have their own.
float* cSSXAudio::GetCurrAppliedVolumePtr(eVolumeControl control, int channel)
{
    if (control != keVolumeControl_Character || channel >= 10) {
        return &mSoundVolume[control].appliedVolume;
    }
    return &mCharacterAppliedVolume[channel];
}

int cSSXAudio::GetClosestCamera(const t4Vector* position)
{
    int closest = 0;
    float best = 0.0f;
    for (int view = 0; view < SoundWorld->NumViews; view++) { // ONLINE: of any number, where the game has two
        t4Vector to = SoundWorld->Views[view].CameraPos - *position;
        float distance = to * to;
        if (view == 0 || distance < best) {
            closest = view;
            best = distance;
        }
    }
    return closest;
}

// A local human rider's own view, else the camera closest to the rider.
int cSSXAudio::GetClosestCamera(const cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        return rider->ViewIndex;
    }
    return GetClosestCamera(&rider->getPosition());
}

// With several players here, a player's own sounds come from their side (the game writes this out wherever it does so).
void cSSXAudio::PanPlayer(const cSoundRider* rider)
{
    if (SoundWorld->NumViews > 1 && rider->isLocalHuman()) {
        GetStreamSys()->OPTS_TwoPlayerPan(true);
        GetStreamSys()->OPTS_TwoPlayerSide(rider->ViewIndex);
    }
}

// The first view whose camera is within range (in metres) of position, or -1.
int cSSXAudio::CameraInRange(const t4Vector& position, float range)
{
    float rangeSq = range * 100.0f;
    rangeSq *= rangeSq;
    for (int view = 0; view < SoundWorld->NumViews; view++) {
        t4Vector offset = SoundWorld->Views[view].CameraPos - position;
        if (offset * offset < rangeSq) {
            return view;
        }
    }
    return -1;
}

// Sets the tuning scales for a state (0 or 1; PSP percentages), then reapplies every control's volume.
void cSSXAudio::InitSoundLevels(int state)
{
    if (state == 0) {
        gSFXScaling = 1.0f;
        gMusicScaling = 1.0f;
        gCharSpchScaling = 60 * 0.01f;
        gDJSpchScaling = 1.0f;
        gPASpchScaling = 1.0f;
        gBoardScaling = 1.0f;
        gCollisionScaling = 1.0f;
        gAmbientScaling = 1.0f;
        gArcadeSFXScaling = 1.0f;
        gArcadeSpeechScaling = 1.0f;
        gMobyScaling = 1.0f;
        gKaoriScaling = 1.0f;
        gAerielScaling = 1.0f;
        gMacScaling = 1.0f;
        gZoeScaling = 1.0f;
        gGrommetScaling = 1.0f;
        gEliseScaling = 1.0f;
        gRocoScaling = 1.0f;
        gPsymonScaling = 1.0f;
        gDeiterScaling = 1.0f;
    } else if (state == 1) {
        gSFXScaling = 80 * 0.01f;
        gMusicScaling = 1.0f;
        gCharSpchScaling = 80 * 0.01f;
        gDJSpchScaling = 55 * 0.01f;
        gPASpchScaling = 43 * 0.01f;
        gBoardScaling = 75 * 0.01f;
        gCollisionScaling = 80 * 0.01f;
        gAmbientScaling = 50 * 0.01f;
        gArcadeSFXScaling = 75 * 0.01f;
        gArcadeSpeechScaling = 75 * 0.01f;
        gMobyScaling = 90 * 0.01f;
        gKaoriScaling = 90 * 0.01f;
        gAerielScaling = 90 * 0.01f;
        gMacScaling = 90 * 0.01f;
        gZoeScaling = 80 * 0.01f;
        gGrommetScaling = 85 * 0.01f;
        gEliseScaling = 90 * 0.01f;
        gRocoScaling = 1.0f;
        gPsymonScaling = 1.0f;
        gDeiterScaling = 95 * 0.01f;
    }
    SetCurrVolume(keVolumeControl_Master, GetCurrSetVolume(keVolumeControl_Master));
    SetCurrVolume(keVolumeControl_Music, GetCurrSetVolume(keVolumeControl_Music));
    SetCurrVolume(keVolumeControl_DJ, GetCurrSetVolume(keVolumeControl_DJ));
    SetCurrVolume(keVolumeControl_PA, GetCurrSetVolume(keVolumeControl_PA));
    SetCurrVolume(keVolumeControl_Character, GetCurrSetVolume(keVolumeControl_Character));
    SetCurrVolume(keVolumeControl_SFX, GetCurrSetVolume(keVolumeControl_SFX));
    SetCurrVolume(keVolumeControl_Board, GetCurrSetVolume(keVolumeControl_Board));
    SetCurrVolume(keVolumeControl_Collision, GetCurrSetVolume(keVolumeControl_Collision));
    SetCurrVolume(keVolumeControl_Ambient, GetCurrSetVolume(keVolumeControl_Ambient));
    SetCurrVolume(keVolumeControl_ArcadeSFX, GetCurrSetVolume(keVolumeControl_ArcadeSFX));
    SetCurrVolume(keVolumeControl_ArcadeSpeech, GetCurrSetVolume(keVolumeControl_ArcadeSpeech));
}

// The sounds that animation tags 80-82 ask for.
void cSSXAudio::PlayAniTag(cSoundRider* rider, int tag)
{
    if (tag == 80) {
        BindingsOff(rider);
    } else if (tag == 81) {
        BindingsOn(rider);
    } else if (tag == 82) {
        UndoBindings(rider);
    }
}

void cSSXAudio::PauseAudio()
{
    if (!mAudioPaused) {
        PauseSFX();
        GetMusicSys()->MUSIC_Pause();
        mAudioPaused = true;
    }
}

void cSSXAudio::ResumeAudio()
{
    if (mAudioPaused) {
        MUSIC_Resume();
        ResumeSFX();
        mAudioPaused = false;
    }
}

// 0 for a stat level under 4, 1 under 8, else 2.
int cSSXAudio::GetCharacterLevel(cSoundRider* rider)
{
    int statLevel = rider->StatLevel;
    if (statLevel < 4) {
        return 0;
    } else if (statLevel < 8) {
        return 1;
    } else {
        return 2;
    }
}

int cSSXAudio::PlayPositional(int stream, const char* name, int offset, t4Vector* position, int priority, void* ptr,
                             float radius, int pan, int side)
{
    // ONLINE: what is said is heard as loud wherever it is said, after what was said before it (the library's stream).
    // From the side of the player who says it, with several here.
    int azimuth = SoundWorld->NumViews > 1 && pan && side >= 0 ? SoundWorld->SideAzimuth(side) : 0;
    int handle = GetStreamSys()->STREAM_Queue(stream, priority, name, offset, azimuth);
    if (handle < 0) {
        return handle;
    }
    return handle;
}

// ---- The mixes that the course asks for by where the rider is (its world painter), of data/config/mix.inf

void cSSXAudio::LoadMixes()
{
    int value;
    mNumAudioMixes = 0;
    FileParser file("data\\config\\mix.inf", 0x100);
    file.rewind();
    for (int i = 0; i < 25; i++) {
        mAudioMixes[i].musicLevel = 100;
        mAudioMixes[i].djLevel = 100;
        mAudioMixes[i].paLevel = 100;
        mAudioMixes[i].characterLevel = 100;
        mAudioMixes[i].boardLevel = 100;
        mAudioMixes[i].collisionLevel = 100;
        mAudioMixes[i].ambientLevel = 100;
        mAudioMixes[i].arcadeSFXLevel = 100;
        mAudioMixes[i].arcadeSpeechLevel = 100;
        mAudioMixes[i].time = 0.0f;
    }
    while (mNumAudioMixes < 25 && file.FindNextSection()) {
        while (!file.IsEOF()) {
            char* name = file.GetName();
            if (strcasecmp(name, "MUSIC") == 0) {
                file.AssignInt("MUSIC", &value);
                mAudioMixes[mNumAudioMixes].musicLevel = value;
            } else if (strcasecmp(name, "DJ") == 0) {
                file.AssignInt("DJ", &value);
                mAudioMixes[mNumAudioMixes].djLevel = value;
            } else if (strcasecmp(name, "PA") == 0) {
                file.AssignInt("PA", &value);
                mAudioMixes[mNumAudioMixes].paLevel = value;
            } else if (strcasecmp(name, "CHARACTER") == 0) {
                file.AssignInt("CHARACTER", &value);
                mAudioMixes[mNumAudioMixes].characterLevel = value;
            } else if (strcasecmp(name, "BOARD") == 0) {
                file.AssignInt("BOARD", &value);
                mAudioMixes[mNumAudioMixes].boardLevel = value;
            } else if (strcasecmp(name, "COLLISION") == 0) {
                file.AssignInt("COLLISION", &value);
                mAudioMixes[mNumAudioMixes].collisionLevel = value;
            } else if (strcasecmp(name, "AMBIENT") == 0) {
                file.AssignInt("AMBIENT", &value);
                mAudioMixes[mNumAudioMixes].ambientLevel = value;
            } else if (strcasecmp(name, "ARCADESFX") == 0) {
                file.AssignInt("ARCADESFX", &value);
                mAudioMixes[mNumAudioMixes].arcadeSFXLevel = value;
            } else if (strcasecmp(name, "ARCADESPEECH") == 0) {
                file.AssignInt("ARCADESPEECH", &value);
                mAudioMixes[mNumAudioMixes].arcadeSpeechLevel = value;
            } else if (strcasecmp(name, "TIME") == 0) {
                file.AssignInt("TIME", &value);
                mAudioMixes[mNumAudioMixes].time = value * 0.001f; // milliseconds
            }
        }
        mNumAudioMixes++;
    }
}

float cSSXAudio::MixIntToFloat(int MixControl, int MixValue)
{
    if (MixValue >= 0) {
        return MixValue * 0.01f;
    }
    if (mMixing) {
        return mMixFinalValue[MixControl];
    }
    return mMixLevel[MixControl];
}

void cSSXAudio::ChangeMixFinalAndStepValues(int MixControl, float MixValue, float time, bool ChangeStep)
{
    mMixFinalValue[MixControl] = MixValue;
    if (mMixFinalValue[MixControl] != mMixLevel[MixControl]) {
        if (ChangeStep) {
            mMixStep[MixControl] = (mMixFinalValue[MixControl] - mMixLevel[MixControl]) / time * (1.0f / 60.0f);
        }
    } else {
        mMixStep[MixControl] = 0.0f;
    }
}

void cSSXAudio::MixVolume(int Parm)
{
    if (Parm < 0) {
        Parm = 0;
    }
    if (Parm == mLastMix) {
        return;
    }
    if (Parm >= 25) { // ONLINE: what a course names is checked
        return;
    }
    mLastMix = Parm;
    float music = MixIntToFloat(keVolumeControl_Music, mAudioMixes[Parm].musicLevel);
    float dj = MixIntToFloat(keVolumeControl_DJ, mAudioMixes[Parm].djLevel);
    float pa = MixIntToFloat(keVolumeControl_PA, mAudioMixes[Parm].paLevel);
    float character = MixIntToFloat(keVolumeControl_Character, mAudioMixes[Parm].characterLevel);
    float board = MixIntToFloat(keVolumeControl_Board, mAudioMixes[Parm].boardLevel);
    float collision = MixIntToFloat(keVolumeControl_Collision, mAudioMixes[Parm].collisionLevel);
    float ambient = MixIntToFloat(keVolumeControl_Ambient, mAudioMixes[Parm].ambientLevel);
    float arcadeSFX = MixIntToFloat(keVolumeControl_ArcadeSFX, mAudioMixes[Parm].arcadeSFXLevel);
    float arcadeSpeech = MixIntToFloat(keVolumeControl_ArcadeSpeech, mAudioMixes[Parm].arcadeSpeechLevel);
    float time = mAudioMixes[Parm].time;
    if (time == 0.0f) {
        mMixLevel[keVolumeControl_Music] = music;
        mMixLevel[keVolumeControl_DJ] = dj;
        mMixLevel[keVolumeControl_PA] = pa;
        mMixLevel[keVolumeControl_Character] = character;
        mMixLevel[keVolumeControl_Board] = board;
        mMixLevel[keVolumeControl_Collision] = collision;
        mMixLevel[keVolumeControl_Ambient] = ambient;
        mMixLevel[keVolumeControl_ArcadeSFX] = arcadeSFX;
        mMixLevel[keVolumeControl_ArcadeSpeech] = arcadeSpeech;
        for (int i = 0; i < keVolumeControl_Num; i++) {
            mSoundVolume[i].appliedVolume = mSoundVolume[i].duckedVolume * mMixLevel[i];
        }
        float applied = mSoundVolume[keVolumeControl_Character].appliedVolume;
        mCharacterAppliedVolume[0] = applied * gMobyScaling;
        mCharacterAppliedVolume[1] = applied * gKaoriScaling;
        mCharacterAppliedVolume[2] = applied * gAerielScaling;
        mCharacterAppliedVolume[3] = applied * gMacScaling;
        mCharacterAppliedVolume[4] = applied * gZoeScaling;
        mCharacterAppliedVolume[5] = applied * gGrommetScaling;
        mCharacterAppliedVolume[6] = applied * gEliseScaling;
        mCharacterAppliedVolume[7] = applied * gRocoScaling;
        mCharacterAppliedVolume[8] = applied * gPsymonScaling;
        mCharacterAppliedVolume[9] = applied * gDeiterScaling;
    } else {
        // A level of -1 means "leave this control alone": it is stepped without a final value.
        ChangeMixFinalAndStepValues(keVolumeControl_Music, music, time, mAudioMixes[Parm].musicLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_DJ, dj, time, mAudioMixes[Parm].djLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_PA, pa, time, mAudioMixes[Parm].paLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_Character, character, time, mAudioMixes[Parm].characterLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_Board, board, time, mAudioMixes[Parm].boardLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_Collision, collision, time, mAudioMixes[Parm].collisionLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_Ambient, ambient, time, mAudioMixes[Parm].ambientLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_ArcadeSFX, arcadeSFX, time, mAudioMixes[Parm].arcadeSFXLevel != -1);
        ChangeMixFinalAndStepValues(keVolumeControl_ArcadeSpeech, arcadeSpeech, time,
                                    mAudioMixes[Parm].arcadeSpeechLevel != -1);
        mMixing = true;
    }
}

void cSSXAudio::UpdateMix()
{
    if (mMixing) {
        mMixing = false;
        for (int i = 0; i < keVolumeControl_Num; i++) {
            if (mMixStep[i] != 0.0f) {
                mMixLevel[i] += mMixStep[i];
                if (mMixStep[i] < 0.0f) {
                    if (mMixLevel[i] <= mMixFinalValue[i]) {
                        mMixLevel[i] = mMixFinalValue[i];
                        mMixStep[i] = 0.0f;
                    } else {
                        mMixing = true;
                    }
                } else {
                    if (mMixFinalValue[i] <= mMixLevel[i]) {
                        mMixLevel[i] = mMixFinalValue[i];
                        mMixStep[i] = 0.0f;
                    } else {
                        mMixing = true;
                    }
                }
                mSoundVolume[i].appliedVolume = mSoundVolume[i].duckedVolume * mMixLevel[i];
            }
        }
        mCharacterAppliedVolume[0] = mSoundVolume[keVolumeControl_Character].appliedVolume * gMobyScaling;
        mCharacterAppliedVolume[1] = mSoundVolume[keVolumeControl_Character].appliedVolume * gKaoriScaling;
        mCharacterAppliedVolume[2] = mSoundVolume[keVolumeControl_Character].appliedVolume * gAerielScaling;
        mCharacterAppliedVolume[3] = mSoundVolume[keVolumeControl_Character].appliedVolume * gMacScaling;
        mCharacterAppliedVolume[4] = mSoundVolume[keVolumeControl_Character].appliedVolume * gZoeScaling;
        mCharacterAppliedVolume[5] = mSoundVolume[keVolumeControl_Character].appliedVolume * gGrommetScaling;
        mCharacterAppliedVolume[6] = mSoundVolume[keVolumeControl_Character].appliedVolume * gEliseScaling;
        mCharacterAppliedVolume[7] = mSoundVolume[keVolumeControl_Character].appliedVolume * gRocoScaling;
        mCharacterAppliedVolume[8] = mSoundVolume[keVolumeControl_Character].appliedVolume * gPsymonScaling;
        mCharacterAppliedVolume[9] = mSoundVolume[keVolumeControl_Character].appliedVolume * gDeiterScaling;
    }
}

// ONLINE: UpdateAudioWorldPainter's, whose queries the ride makes (outside.cpp).
void cSSXAudio::ReactToWPMixEvent(int preset)
{
    MixVolume(preset);
}

// ---- What the DJ makes quieter while he speaks. ONLINE: without the riders' voices, which nothing does here.

static int StreamToDuckVolumeControl(int stream)
{
    int volumeControl = 0;
    if (stream == 0) {
        volumeControl = 0x173; // the volume control id; no name known
    }
    return volumeControl;
}

void cSSXAudio::ApplyDuck(int control, float level)
{
    tSoundVolume& info = mSoundVolume[control];
    mDuckLevel[control] = level;
    info.duckedVolume = info.curVolume * level;
    info.appliedVolume = info.duckedVolume * mMixLevel[control];
}

void cSSXAudio::DuckVolume(unsigned int duck, float finalLevel, float time)
{
    if (time == 0.0f) {
        if (duck & 0x1) {
            ApplyDuck(keVolumeControl_Music, finalLevel);
        }
        if (duck & 0x2) {
            ApplyDuck(keVolumeControl_SFX, finalLevel);
        }
        if (duck & 0x8) {
            ApplyDuck(keVolumeControl_DJ, finalLevel);
        }
        if (duck & 0x80) {
            ApplyDuck(keVolumeControl_PA, finalLevel);
        }
        if (duck & 0x20) {
            ApplyDuck(keVolumeControl_Board, finalLevel);
        }
        if (duck & 0x40) {
            ApplyDuck(keVolumeControl_Collision, finalLevel);
        }
        if (duck & 0x10) {
            ApplyDuck(keVolumeControl_Ambient, finalLevel);
        }
        if (duck & 0x100) {
            ApplyDuck(keVolumeControl_ArcadeSFX, finalLevel);
        }
        if (duck & 0x200) {
            ApplyDuck(keVolumeControl_ArcadeSpeech, finalLevel);
        }
    } else {
        mCurDuck = duck;
        mDuckFinalValue = finalLevel;
        mDuckStep = (finalLevel - mDuckCurValue) / time * (1.0f / 60.0f);
        if (mDuckStep != 0.0f) {
            mDucking = true;
        }
    }
}

void cSSXAudio::UpdateDuck()
{
    if (mDucking) {
        mDuckCurValue += mDuckStep;
        if (mDuckStep < 0.0f) {
            if (mDuckCurValue < mDuckFinalValue) {
                mDuckCurValue = mDuckFinalValue;
                mDucking = false;
            }
        } else {
            if (mDuckFinalValue < mDuckCurValue) {
                mDuckCurValue = mDuckFinalValue;
                mDucking = false;
            }
        }
        if (mCurDuck & 0x1) {
            ApplyDuck(keVolumeControl_Music, mDuckCurValue);
        }
        if (mCurDuck & 0x2) {
            ApplyDuck(keVolumeControl_SFX, mDuckCurValue);
        }
        if (mCurDuck & 0x8) {
            ApplyDuck(keVolumeControl_DJ, mDuckCurValue);
        }
        if (mCurDuck & 0x80) {
            ApplyDuck(keVolumeControl_PA, mDuckCurValue);
        }
        if (mCurDuck & 0x20) {
            ApplyDuck(keVolumeControl_Board, mDuckCurValue);
        }
        if (mCurDuck & 0x40) {
            ApplyDuck(keVolumeControl_Collision, mDuckCurValue);
        }
        if (mCurDuck & 0x10) {
            ApplyDuck(keVolumeControl_Ambient, mDuckCurValue);
        }
        if (mCurDuck & 0x100) {
            ApplyDuck(keVolumeControl_ArcadeSFX, mDuckCurValue);
        }
        if (mCurDuck & 0x200) {
            ApplyDuck(keVolumeControl_ArcadeSpeech, mDuckCurValue);
        }
    }
}

// Ducks the other volumes under a stream, or (stream 3, none) brings them back up.
void cSSXAudio::DuckToStream(int stream, float duckTime, float duckScale)
{
    if (stream == 3) {
        if (mStreamIsDucked) {
            DuckVolume(StreamToDuckVolumeControl(mDuckStream), 1.0f, duckTime);
            mDuckScale = duckScale;
            mDuckStream = stream;
            mStreamIsDucked = false;
        }
    } else if (!mStreamIsDucked) {
        DuckVolume(StreamToDuckVolumeControl(stream), duckScale, duckTime);
        mDuckStream = stream;
        mStreamIsDucked = true;
        mDuckScale = duckScale;
        mDuckedStreamHasStarted = false;
    }
}

} // namespace ssx::online::ssx3::game
