// Copied from SSX 3 (the decomp's src/sound/ssxAudio.cpp).
#include "sound/ssxaudio.h"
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
    t3Vector rel(SoundWorld->CamMat * t4Vector(pos->x, pos->y, pos->z, 1.0f));
    rel.z += -100.0f;
    rel.y += 25.0f;
    rel.x *= 0.01f;
    rel.y *= 0.01f;
    rel.z *= 0.01f;
    opts->azimuth = static_cast<int>(EA::Math::fATan2(rel.x, rel.z) * (32768.0f / EA::Math::kPi));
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
    info.appliedVolume = info.duckedVolume;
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

// The first view whose camera is within range (in metres) of position, or -1.
int cSSXAudio::CameraInRange(const t4Vector& position, float range)
{
    float rangeSq = range * 100.0f;
    rangeSq *= rangeSq;
    for (int view = 0; view < 1; view++) {
        t4Vector offset = SoundWorld->CameraPos - position;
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
    int handle = GetStreamSys()->STREAM_Queue(stream, priority, name, offset);
    if (handle < 0) {
        return handle;
    }
    return handle;
}

} // namespace ssx::online::ssx3::game
