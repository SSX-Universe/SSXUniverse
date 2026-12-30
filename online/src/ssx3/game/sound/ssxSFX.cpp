// Copied from SSX 3 (the decomp's src/sound/ssxSFX.cpp).
#include "sound/ssxaudio.h"
#include "eamath.h"
#include "lib/spch/spch.h"

#include <math.h>

namespace ssx::online::ssx3::game {

// The numbered audio curves TABLE_Scale(int, float) picks from (PSP: AudioTable[4]). This unit's .data.
AudioTable gAudioTables[4] = {
    { { 200.0f, 400.0f, 550.0f, 800.0f, 800.0f }, { 33.0f, 70.0f, 100.0f, 127.0f, 127.0f } },
    { { 100.0f, 1000.0f, 2000.0f, 4000.0f, 4000.0f }, { 20.0f, 70.0f, 100.0f, 127.0f, 127.0f } },
    { { 500.0f, 1000.0f, 1500.0f, 2000.0f, 2000.0f }, { 0.0f, 10.0f, 20.0f, 40.0f, 40.0f } },
    { { 500.0f, 1000.0f, 1500.0f, 2000.0f, 2500.0f }, { 60.0f, 75.0f, 90.0f, 100.0f, 127.0f } },
};

// Linear interpolation along the curve; below the first point its value, from the last point on the last value.
float TABLE_Scale(AudioTable* table, float value)
{
    for (int i = 1; i < 5; i++) {
        if (table->x[i - 1] <= value && value < table->x[i]) {
            float dy = table->y[i] - table->y[i - 1];
            return table->y[i - 1] + (value - table->x[i - 1]) * dy / (table->x[i] - table->x[i - 1]);
        }
    }
    if (value < table->x[0]) {
        return table->y[0];
    }
    if (table->x[4] <= value) {
        return table->y[4];
    }
    return 0.0f;
}

float TABLE_Scale(int table, float value)
{
    return TABLE_Scale(&gAudioTables[table], value);
}

// The volume of a rider's grunts, from curve 3 by the rider's speed.
int cSSXAudio::GetGruntVol(cSoundRider* rider)
{
    int vol = (int)TABLE_Scale(3, ~rider->getVelocity());
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    return vol;
}

// Plays a sound of the bank with no position, on volume control 5.
int cSSXAudio::SFX_Play2D(int bank, int patch)
{
    SFX_Begin(bank, patch);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    return SFX_End();
}

// 3 normally; in the air with at most 3 seconds left, 0 to 2 by how much trick power the view's rider has.
int cSSXAudio::GetCrowdTrickLevel(int view, int*, int*)
{
    int result = 3;
    cSoundRider* rider = GetFocusRider(view);

    if (rider->getMotionState() != 1) {
        return 3;
    }
    float power = mCurTrickPower[view];
    float timeLeft = rider->getAirPredictor()->isSimDone() ? rider->getAirPredictor()->getAirTimeLeft() : 4.0f;
    if (timeLeft <= 3.0f && power > 0.0f) {
        if (power < 0.25f) {
            result = 0;
        } else if (power < 0.5f) {
            result = 1;
        } else {
            result = 2;
        }
    }
    return result;
}

// Starts the wind loop once; its volume is mWindVolume.
void cSSXAudio::BeginWind()
{
    if (!mWindPlaying) {
        SFX_Begin(0, 32);
        GetStreamSys()->OPTS_VolControl(&mWindVolume);
        GetStreamSys()->OPTS_CloseOnEnd(false);
        GetStreamSys()->OPTS_Callback(kCB_HandleWind);
        SFX_End();
        mWindPlaying = true;
    }
}

void cSSXAudio::EndWind()
{
    GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleWind);
    mWindVolume = 0.0f;
    mWindPlaying = false;
}

void cSSXAudio::HandleWind(cBankMonitorInstance* instance, float value)
{
}

// Maps the surface under the rider to a sound surface group.
int cSSXAudio::Surface(cSoundRider* rider)
{
    int surface;
    if (rider->getMotionState() == 4) {
        surface = mRailType;
    } else {
        surface = rider->SurfaceType;
    }
    switch (surface) {
    case 2:
    case 3:
    case 13:
        return 1;
    case 1:
        return 2;
    case 4:
        return 3;
    case 7:
    case 8:
    case 18:
        return 7;
    case 9:
        return 5;
    case 10:
        return 4;
    case 11:
        return 8;
    case -1:
    case 19:
    default:
        return 0;
    }
}

int cSSXAudio::GetBoardBank(int surface)
{
    if (surface > 3) {
        return 1;
    }
    return 16;
}

// Starts a local human's board chatter loop, silent until HandleChatter sets its volume.
void cSSXAudio::BeginChatter(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(GetBoardBank(0), 0);
        GetStreamSys()->OPTS_Vol(0);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Board, 0));
        GetStreamSys()->OPTS_Position(&rider->Orientation.P);
        GetStreamSys()->OPTS_Callback(kCB_HandleChatter);
        GetStreamSys()->OPTS_Ptr(rider);
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        PanPlayer(rider);
        GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
        GetStreamSys()->OPTS_CloseOnEnd(false);
        SFX_End();
    }
}

// Starts a rider's glide loop for the surface, silent until its handler sets the volume. Computer riders get
// their own program and no viewport.
void cSSXAudio::BeginGlide(cSoundRider* rider, int surface)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(GetBoardBank(surface), surface * 8 + 4);
        GetStreamSys()->OPTS_Vol(0);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Board, 0));
        GetStreamSys()->OPTS_Position(&rider->Orientation.P);
        GetStreamSys()->OPTS_Callback(kCB_HandleGlide);
        GetStreamSys()->OPTS_Ptr(rider);
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        PanPlayer(rider);
        GetStreamSys()->OPTS_CloseOnEnd(false);
        GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
        SFX_End();
    } else {
        SFX_Begin(GetBoardBank(surface), surface * 8 + 6);
        GetStreamSys()->OPTS_Vol(0);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Board, 0));
        GetStreamSys()->OPTS_Position(&rider->Orientation.P);
        GetStreamSys()->OPTS_Callback(kCB_HandleAIGlide);
        GetStreamSys()->OPTS_CloseOnEnd(false);
        GetStreamSys()->OPTS_Ptr(rider);
        GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
        SFX_End();
    }
}

// Starts a local human's carve loop for the surface, silent until HandleCarve sets its volume.
void cSSXAudio::BeginCarve(cSoundRider* rider, int surface)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(GetBoardBank(surface), surface * 8 + 3);
        GetStreamSys()->OPTS_Vol(0);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Board, 0));
        GetStreamSys()->OPTS_Position(&rider->Orientation.P);
        GetStreamSys()->OPTS_Callback(kCB_HandleCarve);
        GetStreamSys()->OPTS_CloseOnEnd(false);
        GetStreamSys()->OPTS_Ptr(rider);
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        PanPlayer(rider);
        GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
        SFX_End();
    }
}

// Restarts the sounds of every rider in the event.
void cSSXAudio::BeginAllRiderSound()
{
    StopAllRiderSounds();
    for (int i = 0; i < SoundWorld->getNumRiders(); i++) {
        BeginRiderSound(SoundWorld->getRider(i));
    }
    mWindVolume = 0.0f;
}

void cSSXAudio::BeginRiderSound(cSoundRider* rider)
{
    eMotionState state = rider->getMotionState();
    int surface = Surface(rider);
    rider->LastMotionType[0] = state;
    rider->LastMotionType[1] = state;
    rider->LastSnowType[0] = surface;
    rider->LastSnowType[1] = surface;
    BeginChatter(rider);
    BeginGlide(rider, surface);
    BeginCarve(rider, surface);
}

// Stops the wind and every sound a rider's monitors drive, and the turbo sound.
void cSSXAudio::StopAllRiderSounds()
{
    EndWind();
    GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleChatter);
    GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleGlide);
    GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleAIGlide);
    GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleCarve);
    GetStreamSys()->MONITOR_DestroyAll(kCB_TurboUseCheck);
    if (mTurboRef > 0) {
        GetStreamSys()->BANKMONITOR_StopHandle(mTurboHandle, 0.0f, MONITOR_BANK);
        mTurboRef = 0;
    }
    GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleWipeoutSlide);
    GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleWipeoutTumble);
}

// The board chatter loop: its program sets the volume and pitch on the ground; silent in a wipeout, past the
// finish line and while the game is paused.
void cSSXAudio::HandleChatter(cBankMonitorInstance* instance, float value)
{
    cSoundRider* rider = static_cast<cSoundRider*>(instance->GetPtr());
    int vol = 0;
    int pitch = 0x40;
    if (rider->getMotionState() == MS_Ground) {
        ChatterProgram(rider, vol, pitch);
    }
    if (rider->getMotionState() == MS_Wipeout) {
        vol = 0;
    }
    if (rider->isPastFinishLine()) {
        vol = 0;
    }
    bool paused = SoundWorld->Paused;
    if (paused) {
        vol = 0;
    }
    instance->UpdateVol(vol);
    instance->PitchUpdate(pitch);
}

// The human riders' glide loop: restarts it when the surface changes, else runs the surface's program; in the
// air or a handplant a hard surface is remembered as 9. Silent in a wipeout and while the game is paused.
void cSSXAudio::HandleGlide(cBankMonitorInstance* instance, float value)
{
    cSoundRider* rider = static_cast<cSoundRider*>(instance->GetPtr());
    int state = rider->getMotionState();
    if (state != rider->LastMotionType[0]) {
        rider->LastMotionType[0] = state;
    }
    int vol = 0;
    int pitch = 0x40;
    if (state == MS_Air || state == MS_Handplant) {
        if (GetSurfaceProgramType(rider->LastSnowType[0], rider) == 2) {
            rider->LastSnowType[0] = 9;
        }
    } else {
        int surface = Surface(rider);
        if (surface != rider->LastSnowType[0]) {
            rider->LastSnowType[0] = surface;
            instance->Reset();
            BeginGlide(rider, surface);
        } else {
            GlideProgram(Surface(rider), rider, vol, pitch);
        }
    }
    if (rider->getMotionState() == MS_Wipeout) {
        vol = 0;
    }
    bool paused = SoundWorld->Paused;
    if (paused) {
        vol = 0;
    }
    instance->UpdateVol(vol);
    instance->PitchUpdate(pitch);
}

// The computer riders' glide loop: only on the ground or a rail, with no wipeout check.
void cSSXAudio::HandleAIGlide(cBankMonitorInstance* instance, float value)
{
    cSoundRider* rider = static_cast<cSoundRider*>(instance->GetPtr());
    int state = rider->getMotionState();
    if (state != rider->LastMotionType[0]) {
        rider->LastMotionType[0] = state;
    }
    int vol = 0;
    int pitch = 0x40;
    if (state == MS_Ground || state == MS_Railslide) {
        int surface = Surface(rider);
        if (surface != rider->LastSnowType[0]) {
            rider->LastSnowType[0] = surface;
            instance->Reset();
            BeginGlide(rider, Surface(rider));
        }
        AIGlideProgram(Surface(rider), rider, vol, pitch);
    }
    bool paused = SoundWorld->Paused;
    if (paused) {
        vol = 0;
    }
    instance->UpdateVol(vol);
    instance->PitchUpdate(pitch);
}

// The carve loop, like HandleGlide with the second surface slot.
void cSSXAudio::HandleCarve(cBankMonitorInstance* instance, float value)
{
    cSoundRider* rider = static_cast<cSoundRider*>(instance->GetPtr());
    int vol = 0;
    int pitch = 0x40;
    int state = rider->getMotionState();
    if (state == MS_Air || state == MS_Handplant) {
        if (GetSurfaceProgramType(rider->LastSnowType[1], rider) == 2) {
            rider->LastSnowType[1] = 9;
        }
    } else {
        int surface = Surface(rider);
        if (surface != rider->LastSnowType[1]) {
            rider->LastSnowType[1] = surface;
            instance->Reset();
            BeginCarve(rider, Surface(rider));
        } else {
            CarveProgram(Surface(rider), rider, vol, pitch);
        }
    }
    if (rider->getMotionState() == MS_Wipeout) {
        vol = 0;
    }
    bool paused = SoundWorld->Paused;
    if (paused) {
        vol = 0;
    }
    instance->UpdateVol(vol);
    instance->PitchUpdate(pitch);
}

// The board chatter's volume and pitch (in 1/4096) from the rider's audio speed.
void cSSXAudio::ChatterProgram(cSoundRider* rider, int& vol, int& pitch)
{
    float speed = rider->AudioSpeed;
    AudioTable volTable = {
        { 0.00024549f, 0.0025536099f, 0.02695501f, 0.1500098f, 0.19995706f },
        { 0.0f, 101.0f, 61.0f, 0.0f, 0.0f },
    };
    AudioTable pitchTable = {
        { 0.05f, 0.1f, 0.15f, 0.2f, 0.25f },
        { 1.0000762f, 1.2f, 1.5f, 2.0f, 2.0f },
    };
    vol = (int)TABLE_Scale(&volTable, speed);
    pitch = (int)(TABLE_Scale(&pitchTable, speed) * 4096.0f);
}

void cSSXAudio::GlideProgram(int surface, cSoundRider* rider, int& vol, int& pitch)
{
    vol = 0;
    pitch = 0x1000;
    int type = GetSurfaceProgramType(surface, rider);
    if (type == 0) {
        HardGlideProgram(rider, vol, pitch);
    } else if (type == 1) {
        SoftGlideProgram(rider, vol, pitch);
    } else if (type == 2) {
        RailGlideProgram(rider, vol, pitch);
    }
}

void cSSXAudio::AIGlideProgram(int surface, cSoundRider* rider, int& vol, int& pitch)
{
    vol = 0;
    pitch = 0x1000;
    int type = GetSurfaceProgramType(surface, rider);
    if (type == 0) {
        AIHardGlideProgram(rider, vol, pitch);
    } else if (type == 1) {
        AISoftGlideProgram(rider, vol, pitch);
    } else if (type == 2) {
        AIRailGlideProgram(rider, vol, pitch);
    }
}

void cSSXAudio::CarveProgram(int surface, cSoundRider* rider, int& vol, int& pitch)
{
    vol = 0;
    pitch = 0x1000;
    int type = GetSurfaceProgramType(surface, rider);
    if (type == 0) {
        HardCarveProgram(rider, vol, pitch);
    } else if (type == 1) {
        SoftCarveProgram(rider, vol, pitch);
    } else if (type == 2) {
        RailCarveProgram(rider, vol, pitch);
    }
}

int cSSXAudio::GetSurfaceProgramType(int surface, cSoundRider* rider)
{
    int type;
    switch (surface) {
    case 3:
        type = rider->getMotionState() == MS_Railslide ? 2 : 0;
        break;
    case 1:
    case 2:
        type = 1;
        break;
    case 4:
    case 5:
    case 6:
    case 7:
    case 8:
        type = 2;
        break;
    case 0:
    default:
        type = 0;
        break;
    }
    return type;
}

// Volume and pitch from the pressure the rider puts on the board (less while edging or braking, and less below
// a tenth of full speed), eased towards a quarter of each change bigger than 0.1.
void cSSXAudio::HardGlideProgram(cSoundRider* rider, int& vol, int& pitch)
{
    float pressure = rider->AudioPressure;
    pressure *= 1.0f - (rider->AudioEdging + rider->AudioBraking);
    float speed = rider->AudioSpeed;
    if (speed < 0.1f) {
        pressure = pressure * speed * 10.0f;
    }
    int index = rider->getAIIndex();
    float last = mLastGlide[index];
    float delta = last - pressure;
    if (fabsf(delta) > 0.1f) {
        if (pressure < last) {
            pressure = last - delta * 0.25f;
        } else if (last < pressure) {
            pressure = last + (pressure - last) * 0.25f;
        }
    }
    mLastGlide[index] = pressure;
    AudioTable volTable = {
        { 0.0185f, 0.094604343f, 0.3431811f, 0.70002645f, 1.0f },
        { 0.0f, 16.0f, 28.0f, 86.0f, 104.0f },
    };
    AudioTable pitchTable = {
        { 0.05f, 0.0f, 0.5f, 0.80544323f, 0.95f },
        { 1.0f, 0.5f, 0.5f, 0.5f, 0.5f },
    };
    vol = (int)TABLE_Scale(&volTable, pressure);
    pitch = (int)(TABLE_Scale(&pitchTable, pressure) * 4096.0f);
}

// As HardGlideProgram, with this surface's curves.
void cSSXAudio::SoftGlideProgram(cSoundRider* rider, int& vol, int& pitch)
{
    float pressure = rider->AudioPressure;
    pressure *= 1.0f - (rider->AudioEdging + rider->AudioBraking);
    float speed = rider->AudioSpeed;
    if (speed < 0.1f) {
        pressure = pressure * speed * 10.0f;
    }
    int index = rider->getAIIndex();
    float last = mLastGlide[index];
    float delta = last - pressure;
    if (fabsf(delta) > 0.1f) {
        if (pressure < last) {
            pressure = last - delta * 0.25f;
        } else if (last < pressure) {
            pressure = last + (pressure - last) * 0.25f;
        }
    }
    mLastGlide[index] = pressure;
    AudioTable volTable = {
        { 0.0185f, 0.1f, 0.5f, 0.70002532f, 0.95100772f },
        { 2.0f, 15.0f, 32.0f, 97.0f, 127.0f },
    };
    AudioTable pitchTable = {
        { 0.15556425f, 1.0f, 0.5f, 0.8f, 0.95f },
        { 0.99996835f, 0.93587768f, 0.75f, 0.64963967f, 0.5f },
    };
    vol = (int)TABLE_Scale(&volTable, pressure);
    pitch = (int)(TABLE_Scale(&pitchTable, pressure) * 4096.0f);
}

// As HardGlideProgram, with this surface's curves.
void cSSXAudio::RailGlideProgram(cSoundRider* rider, int& vol, int& pitch)
{
    float pressure = rider->AudioPressure;
    pressure *= 1.0f - (rider->AudioEdging + rider->AudioBraking);
    float speed = rider->AudioSpeed;
    if (speed < 0.1f) {
        pressure = pressure * speed * 10.0f;
    }
    int index = rider->getAIIndex();
    float last = mLastGlide[index];
    float delta = last - pressure;
    if (fabsf(delta) > 0.1f) {
        if (pressure < last) {
            pressure = last - delta * 0.25f;
        } else if (last < pressure) {
            pressure = last + (pressure - last) * 0.25f;
        }
    }
    mLastGlide[index] = pressure;
    AudioTable volTable = {
        { 0.0185f, 0.1f, 0.5f, 0.6f, 0.95f },
        { 2.0f, 15.0f, 30.0f, 50.0f, 80.0f },
    };
    AudioTable pitchTable = {
        { 0.05f, 0.2f, 0.5f, 0.8f, 0.95f },
        { 1.0f, 0.9f, 0.75f, 0.65f, 0.5f },
    };
    vol = (int)TABLE_Scale(&volTable, pressure);
    pitch = (int)(TABLE_Scale(&pitchTable, pressure) * 4096.0f);
}

// The computer riders use the human program.
void cSSXAudio::AIHardGlideProgram(cSoundRider* rider, int& vol, int& pitch)
{
    HardGlideProgram(rider, vol, pitch);
}

// The computer riders use the human program.
void cSSXAudio::AISoftGlideProgram(cSoundRider* rider, int& vol, int& pitch)
{
    SoftGlideProgram(rider, vol, pitch);
}

// The computer riders use the human program.
void cSSXAudio::AIRailGlideProgram(cSoundRider* rider, int& vol, int& pitch)
{
    RailGlideProgram(rider, vol, pitch);
}

// The volume follows how hard the rider edges and brakes (eased, quicker going down), the pitch the pressure;
// below a tenth of full speed the volume drops with the speed.
void cSSXAudio::HardCarveProgram(cSoundRider* rider, int& vol, int& pitch)
{
    float pressure = rider->AudioPressure;
    float carve = rider->AudioEdging + rider->AudioBraking;
    int index = rider->getAIIndex();
    float last = mLastCarveEdging[index];
    float delta = last - carve;
    if (fabsf(delta) > 0.1f) {
        if (carve < last) {
            carve = last - delta * 0.5f;
        } else if (last < carve) {
            carve = last + (carve - last) * 0.125f;
        }
    }
    mLastCarveEdging[index] = carve;
    AudioTable volTable = {
        { 0.01004235f, 0.25000069f, 0.49990532f, 0.75877541f, 1.0f },
        { 0.0f, 11.0f, 36.0f, 71.0f, 107.0f },
    };
    AudioTable pitchTable = {
        { 0.0f, 0.0f, 0.49995083f, 0.8f, 1.0f },
        { 1.0f, 0.5f, 0.5f, 0.5f, 0.5f },
    };
    vol = (int)TABLE_Scale(&volTable, carve);
    pitch = (int)(TABLE_Scale(&pitchTable, pressure) * 4096.0f);
    float speed = rider->AudioSpeed;
    if (speed < 0.1f) {
        vol = (int)((float)vol * speed * 10.0f);
    }
}

// As HardCarveProgram, but the low-speed cut applies to the carve amount before it is eased.
void cSSXAudio::SoftCarveProgram(cSoundRider* rider, int& vol, int& pitch)
{
    float carve = rider->AudioEdging + rider->AudioBraking;
    float speed = rider->AudioSpeed;
    if (speed < 0.1f) {
        carve = carve * speed * 10.0f;
    }
    float pressure = rider->AudioPressure;
    int index = rider->getAIIndex();
    float last = mLastCarveEdging[index];
    float delta = last - carve;
    if (fabsf(delta) > 0.1f) {
        if (carve < last) {
            carve = last - delta * 0.5f;
        } else if (last < carve) {
            carve = last + (carve - last) * 0.125f;
        }
    }
    mLastCarveEdging[index] = carve;
    AudioTable volTable = {
        { 0.01f, 0.250008225f, 0.500005841f, 0.9f, 1.0f },
        { 0.0f, 49.0f, 59.0f, 70.0f, 127.0f },
    };
    AudioTable pitchTable = {
        { 0.05f, 0.2f, 0.5f, 0.8f, 0.95f },
        { 0.601154745f, 0.5f, 0.567287743f, 0.5f, 0.5f },
    };
    vol = (int)TABLE_Scale(&volTable, carve);
    pitch = (int)(TABLE_Scale(&pitchTable, pressure) * 4096.0f);
}

// On a rail the carve sound plays at full volume (cut below a tenth of full speed); the carve amount is still
// eased and stored, and the pitch follows the pressure.
void cSSXAudio::RailCarveProgram(cSoundRider* rider, int& vol, int& pitch)
{
    float pressure = rider->AudioPressure;
    float carve = rider->AudioEdging + rider->AudioBraking;
    int index = rider->getAIIndex();
    float last = mLastCarveEdging[index];
    float delta = last - carve;
    if (fabsf(delta) > 0.1f) {
        if (carve < last) {
            carve = last - delta * 0.5f;
        } else if (last < carve) {
            carve = last + (carve - last) * 0.125f;
        }
    }
    mLastCarveEdging[index] = carve;
    vol = 127;
    AudioTable pitchTable = {
        { 0.05f, 0.15444331f, 0.5f, 0.8f, 0.95f },
        { 1.0f, 0.5f, 0.5f, 1.0003544f, 0.5f },
    };
    pitch = (int)(TABLE_Scale(&pitchTable, pressure) * 4096.0f);
    float speed = rider->AudioSpeed;
    if (speed < 0.1f) {
        vol = (int)((float)vol * speed * 10.0f);
    }
}

// A rider left the ground. For the rider being listened to, the takeoff sound for the surface replaces the
// last one; its volume follows the rider's speed.
void cSSXAudio::Lift(cSoundRider* rider)
{
    int view = -1;
    if (rider->isLocalHuman()) {
        view = rider->getViewIndex();
    }
    if (GetFocusRider(view) == rider) {
        int vol;
        if (SNDOPTS_MIN((int)(rider->getAudioSpeed_0_to_1() * 127.0f), 127) < 64) {
            vol = 64;
        } else {
            vol = 127;
            if ((int)(rider->getAudioSpeed_0_to_1() * 127.0f) < vol) {
                vol = (int)(rider->getAudioSpeed_0_to_1() * 127.0f);
            }
        }
        bool over = SoundWorld->Library->SNDover(mCharLiftHandle) != 0;
        if (!over) {
            GetStreamSys()->BANKMONITOR_StopHandle(mCharLiftHandle, 0.0f, MONITOR_BANK);
        }
        SFX_Begin(10, Surface(rider) * 8 + 2);
        GetStreamSys()->OPTS_Vol(vol);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Board, 0));
        GetStreamSys()->OPTS_Position(rider->getPositionPointer());
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        PanPlayer(rider);
        mCharLiftHandle = SFX_End();
    }
    LiftWithAirTime(rider);
}

// While the air prediction runs the rider needs a lift sound; once it is done, the long-air speech and, for the
// rider in focus after more than 2 seconds of air, the crowd's cheer.
void cSSXAudio::LiftWithAirTime(cSoundRider* rider)
{
    bool simDone = rider->getAirPredictor()->isSimDone();
    if (!simDone) {
        rider->NeedLift = true;
        return;
    }
    int view = -1;
    rider->NeedLift = false;
    float airTime = rider->getAirPredictor()->TotalAirTime;
    BigAirSpeech(rider);
    if (rider->isLocalHuman()) {
        view = rider->ViewIndex;
    }
    if (GetFocusRider(view) == rider && 2.0f < airTime) {
        CROWD_StartAnticipate(view);
    }
}

// Plays the lift sound for each rider that still needs it; a slot without a rider is cleared.
void cSSXAudio::UpdateLift()
{
    for (int i = 0; i < SoundWorld->getNumRiders(); i++) {
        cSoundRider* rider = SoundWorld->getRider(i);
        if (rider->NeedLift) {
            LiftWithAirTime(rider);
        }
    }
}

// A rider landed. For the rider being listened to the crowd reacts to the landing speed; the landing sound for
// the surface then replaces the rider's last one (PORT: retail kept one for all, so riders cut each other off) when the rider is a local human or a camera is in range, its volume
// from the rider's last landing speed.
void cSSXAudio::Land(cSoundRider* rider, float speed)
{
    int view = -1;
    if (rider->isLocalHuman()) {
        view = rider->ViewIndex;
    }
    if (GetFocusRider(view) == rider) {
        if (speed <= 0.0f) {
            CROWD_StopAnticipate(view);
        } else if (speed < 0.25f) {
            CROWD_PlayTrick(0, view);
        } else if (speed < 0.65f) {
            CROWD_PlayTrick(1, view);
        } else {
            CROWD_PlayTrick(2, view);
        }
    }
    if (rider->isComputer() || !rider->isLocal()) {
        if (CameraInRange(rider->getPosition(), 100.0f) < 0) {
            return;
        }
    }
    AudioTable volTable = {
        { 100.0f, 300.0f, 800.0f, 1200.0f, 2000.0f },
        { 10.0f, 28.0f, 34.0f, 80.0f, 127.0f },
    };
    int vol = (int)TABLE_Scale(&volTable, rider->LastLandSpeed);
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    int patch;
    if (rider->isLocalHuman()) {
        patch = Surface(rider) * 8 + 1;
    } else {
        patch = Surface(rider) * 8 + 5;
    }
    bool over = SoundWorld->Library->SNDover(rider->mPortLandHandle) != 0;
    if (!over) {
        GetStreamSys()->BANKMONITOR_StopHandle(rider->mPortLandHandle, 0.0f, MONITOR_BANK);
    }
    SFX_Begin(10, patch);
    GetStreamSys()->OPTS_Vol(vol);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Board, 0));
    GetStreamSys()->OPTS_Radius(30.0f, -1.0f);
    GetStreamSys()->OPTS_Position(&rider->Orientation.P);
    GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
    PanPlayer(rider);
    rider->mPortLandHandle = SFX_End();
}

// Whether the history holds a sound for this instance and mesh that is still playing (or had no handle).
int cSSXAudio::PlayHistoryExists(int instance, int mesh)
{
    int used = mPlayHistory.Used();
    for (int i = 0; i < used; i += 5) {
        int entryInstance = mPlayHistory.Peek(i);
        int entryMesh = mPlayHistory.Peek(i + 4);
        if (instance != entryInstance || mesh != entryMesh) {
            continue;
        }
        int handle = mPlayHistory.Peek(i + 1);
        if (handle == 0 || GetStreamSys()->BANKMONITOR_GetHandle(handle, MONITOR_BANK)) {
            return 1;
        }
    }
    return 0;
}

// Goes through the history once: entries whose sound has ended are dropped, entries whose time has not come
// (or that have no time) go back on the end, and the others are dropped, stopping the sound if they ask for it.
void cSSXAudio::PlayHistoryUpdate()
{
    int count = mPlayHistory.Used() / 5;
    for (int i = 0; i < count; i++) {
        int instance = mPlayHistory.Pop();
        int handle = mPlayHistory.Pop();
        int time = mPlayHistory.Pop();
        int stop = mPlayHistory.Pop();
        int mesh = mPlayHistory.Pop();
        if (handle < 0) {
            continue;
        }
        if (handle != 0 && !GetStreamSys()->BANKMONITOR_GetHandle(handle, MONITOR_BANK)) {
            continue;
        }
        if (GetStreamSys()->mCounter < time) {
            mPlayHistory.Push(instance);
            mPlayHistory.Push(handle);
            mPlayHistory.Push(time);
            mPlayHistory.Push(stop);
            mPlayHistory.Push(mesh);
        } else if (time == -1) {
            mPlayHistory.Push(instance);
            mPlayHistory.Push(handle);
            mPlayHistory.Push(time);
            mPlayHistory.Push(stop);
            mPlayHistory.Push(mesh);
        } else if (stop) {
            GetStreamSys()->BANKMONITOR_StopHandle(handle, 0.0f, MONITOR_BANK);
        }
    }
}

// Adds an entry, first dropping (and stopping) the oldest when the history is full.
void cSSXAudio::PlayHistoryAdd(int instance, int handle, int time, int unknown, int mesh)
{
    mPlayHistory.Fit(5);
    mPlayHistory.Push(instance);
    mPlayHistory.Push(handle);
    mPlayHistory.Push(time);
    mPlayHistory.Push(unknown);
    mPlayHistory.Push(mesh);
}

// A rider hit an instance with sounds: if the camera is within 100 and this mesh hasn't sounded recently, plays
// the mesh's sound (or the first one) at a volume from the rider's speed, and remembers it for 1000 ticks.
// ONLINE: own is whether it was the player who hears it. The game lets nobody's hit sound while anybody's does, so one of
// a rider far ahead, too far off to be heard, kept the player's own silent. Theirs only waits for their own.
void cSSXAudio::CollisionSound(const cSoundRider* rider, unsigned int inst, int mesh, bool own)
{
    const int kOwn = 0x10000; // over any mesh's number
    tInstanceAudio* audio = SoundWorld->WorldSound.Find(static_cast<int>(inst)); // ONLINE: the course's, by its id
    if (!audio) {
        return;
    }
    cSoundRider* being = const_cast<cSoundRider*>(rider);
    if (CameraInRange(being->getPosition(), 100.0f) < 0) {
        return;
    }
    const int struck = own ? mesh | kOwn : mesh;
    if (PlayHistoryExists(ThingKey(inst), struck) || (!own && PlayHistoryExists(ThingKey(inst), mesh | kOwn))) {
        return;
    }
    int vol = (int)TABLE_Scale(0, ~being->getVelocity());
    tInstanceAudioData* data = audio->Unknown10;
    if (vol >= 128) {
        vol = 127;
    }
    if (vol <= -1) {
        vol = 0;
    }
    int* sounds = reinterpret_cast<int*>(data->Unknown08);
    if (mesh >= data->NumUnknown00 || mesh < 0) { // ONLINE: or below
        mesh = 0;
    }
    if (sounds[mesh]) {
        sounds = &sounds[mesh];
    }
    int handle = gWorldTriggerManager->HandleCollision(static_cast<int>(inst), *sounds, rider, vol);
    if (handle < 0) {
        return;
    }
    PlayHistoryAdd(ThingKey(inst), handle, GetStreamSys()->mCounter + 1000, 0, struck);
}

// The rider being listened to wiped out: the crowd reacts to how much boost was lost.
void cSSXAudio::Wipeout(cSoundRider* rider, float boost)
{
    int view = -1;
    if (rider->isLocalHuman()) {
        view = rider->ViewIndex;
    }
    if (GetFocusRider(view) == rider) {
        if (EA::Math::fAbs(boost) <= 0.0f) {
            CROWD_StopAnticipate(view);
        } else if (EA::Math::fAbs(boost) < 0.25f) {
            CROWD_PlayFall(0, view);
        } else if (EA::Math::fAbs(boost) < 0.65f) {
            CROWD_PlayFall(1, view);
        } else {
            CROWD_PlayFall(2, view);
        }
        ResetMusicLevel(rider);
    }
}

// A wiping-out rider hit the ground: when the rider is a local human or a camera is in range, a hit sound with
// the volume from the rider's last landing speed; powder snow has its own sound, anything else one of three
// random ones. The two powder tests share one body but read the surface in two ways: written on one
// expression GCC folds them into a range test, which retail doesn't have.
void cSSXAudio::WipeoutHit(cSoundRider* rider)
{
    if (rider->isComputer() || !rider->isLocal()) {
        if (CameraInRange(rider->getPosition(), 100.0f) < 0) {
            return;
        }
    }
    AudioTable volTable = {
        { 100.0f, 800.0f, 1200.0f, 1400.0f, 1600.0f },
        { 127.0f, 127.0f, 127.0f, 127.0f, 127.0f },
    };
    int vol = (int)TABLE_Scale(&volTable, rider->LastLandSpeed);
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    int bank = 0;
    int patch;
    eSurfaceType surface = rider->SurfaceType;
    if (surface == eST_Snow_Powder || rider->SurfaceType == eST_Snow_DeepPowder) {
        bank = 10;
        patch = 9;
    } else {
        patch = (GetStreamSys()->SndRand() & 0x7FFF) * 3 / 0x7FFFu + 0x30;
    }
    SFX_Begin(bank, patch);
    GetStreamSys()->OPTS_Vol(vol);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    GetStreamSys()->OPTS_Position(&rider->Orientation.P);
    GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
    PanPlayer(rider);
    SFX_End();
}

// Starts the rider's wipeout slide loop, unless one is playing. Riders that aren't local humans' own need a
// camera within 100 units. The volume follows the landing speed.
void cSSXAudio::WipeoutSlideStart(cSoundRider* wipeout)
{
    if (wipeout->GetWipeoutSlideHandle() >= 0) {
        return;
    }
    if (wipeout->isComputer() || !wipeout->isLocal()) {
        if (CameraInRange(wipeout->getPosition(), 100.0f) < 0) {
            return;
        }
    }
    AudioTable volTable = {
        { 100.0f, 800.0f, 1200.0f, 1400.0f, 1600.0f },
        { 127.0f, 127.0f, 127.0f, 127.0f, 127.0f },
    };
    int vol = (int)TABLE_Scale(&volTable, wipeout->LastLandSpeed);
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    int patch = 0x33; // the PSP uses 0x54
    SFX_Begin(0, patch);
    GetStreamSys()->OPTS_Vol(vol);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    GetStreamSys()->OPTS_Position(wipeout->getPositionPointer());
    GetStreamSys()->OPTS_Viewport(GetClosestCamera(wipeout));
    PanPlayer(wipeout);
    GetStreamSys()->OPTS_Ptr(wipeout);
    GetStreamSys()->OPTS_Callback(kCB_HandleWipeoutSlide);
    GetStreamSys()->OPTS_CloseOnEnd(false);
    wipeout->SetWipeoutSlideHandle(SFX_End());
}

void cSSXAudio::HandleWipeoutSlide(cBankMonitorInstance* instance, float value)
{
}

// Fades out the rider's wipeout slide sound.
void cSSXAudio::WipeoutSlideEnd(cSoundRider* rider)
{
    if (rider->mWipeoutSlideHandle >= 0) {
        GetStreamSys()->BANKMONITOR_StopHandle(rider->mWipeoutSlideHandle, 0.75f, MONITOR_BANK);
        rider->mWipeoutSlideHandle = -1;
    }
}

// Starts a wiping-out rider's tumble sound (unless one is already playing) when the rider is a local human or a
// camera is in range; its volume comes from the rider's last landing speed and HandleWipeoutTumble updates it.
void cSSXAudio::WipeoutTumbleStart(cSoundRider* control)
{
    if (control->mWipeoutTumbleHandle >= 0) {
        return;
    }
    if (control->isComputer() || !control->isLocal()) {
        if (CameraInRange(control->getPosition(), 100.0f) < 0) {
            return;
        }
    }
    AudioTable volTable = {
        { 100.0f, 800.0f, 1200.0f, 1400.0f, 1600.0f },
        { 127.0f, 127.0f, 127.0f, 127.0f, 127.0f },
    };
    int vol = (int)TABLE_Scale(&volTable, control->LastLandSpeed);
    if (vol > 127) {
        vol = 127;
    }
    if (vol < 0) {
        vol = 0;
    }
    int bank = 0;
    int patch = 0x34;
    SFX_Begin(bank, patch);
    GetStreamSys()->OPTS_Vol(vol);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    GetStreamSys()->OPTS_Position(&control->Orientation.P);
    GetStreamSys()->OPTS_Viewport(GetClosestCamera(control));
    PanPlayer(control);
    GetStreamSys()->OPTS_Ptr(control);
    GetStreamSys()->OPTS_Callback(kCB_HandleWipeoutTumble);
    GetStreamSys()->OPTS_CloseOnEnd(false);
    control->mWipeoutTumbleHandle = SFX_End();
}

void cSSXAudio::HandleWipeoutTumble(cBankMonitorInstance* instance, float value)
{
}

// Fades out the rider's wipeout tumble sound.
void cSSXAudio::WipeoutTumbleEnd(cSoundRider* rider)
{
    if (rider->mWipeoutTumbleHandle >= 0) {
        GetStreamSys()->BANKMONITOR_StopHandle(rider->mWipeoutTumbleHandle, 0.75f, MONITOR_BANK);
        rider->mWipeoutTumbleHandle = -1;
    }
}

// Plays a world object's sound at the object, unless it played in the last moments. The sound number picks
// the bank: under 100 bank 2, 100-149 bank 8, 150-199 bank 9, the rest bank 4.
void cSSXAudio::WorldSound(unsigned int inst, const t4Vector& at, int sound)
{
    if (sound == 0) {
        return;
    }
    if (sound == 102) {
        if (SoundWorld->Location == kLOCATION_ARA1) {
            return;
        }
    }
    if (Unknown62A8 >= 0) {
        return;
    }
    if (PlayHistoryExists(ThingKey(inst), 0)) {
        return;
    }
    int maxVol = 80;
    t4Vector pos = at;
    int bank = 2;
    int patch;
    if (sound < 100) {
        patch = sound;
    } else if (sound < 150) {
        patch = sound - 100;
        bank = 8;
    } else if (sound < 200) {
        patch = sound - 150;
        bank = 9;
    } else {
        patch = sound - 200;
        bank = 4;
    }
    SFX_Begin(bank, patch);
    GetStreamSys()->OPTS_Vol(127);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    GetStreamSys()->OPTS_Position(&pos);
    GetStreamSys()->OPTS_StaticPos();
    GetStreamSys()->OPTS_Radius(300.0f, -1.0f);
    GetStreamSys()->OPTS_Viewport(GetClosestCamera(&pos));
    GetStreamSys()->OPTS_MapToMaxVol(maxVol);
    int handle = SFX_End();
    PlayHistoryAdd(ThingKey(inst), handle, GetStreamSys()->mCounter + 50, 0, 0);
}

// Attaches a looping bank sound to a world instance (at its root transform, one of its animated meshes, or
// its own transform), replacing the same sound already on it. Sound ids pick the bank in ranges of 50-100
// as in the play-at-instance sounds above.
void cSSXAudio::AttachSound(unsigned int inst, const t4Vector& at, int sound, int mesh)
{
    if (sound == 0) {
        return;
    }
    if (sound == 102) {
        if (SoundWorld->Location == kLOCATION_ARA1) {
            return;
        }
    }
    if (Unknown62A8 >= 0) {
        return;
    }
    int i;
    for (i = 0; i < static_cast<int>(AttachedSounds.size()); i++) {
        if (AttachedSounds[i].used == true && AttachedSounds[i].inst == inst && AttachedSounds[i].patch == sound) {
            GetStreamSys()->BANKMONITOR_StopHandle(AttachedSounds[i].handle, 0.0f, MONITOR_BANK);
            AttachedSounds[i].used = false;
            break;
        }
    }
    for (i = 0; i < static_cast<int>(AttachedSounds.size()); i++) {
        if (!AttachedSounds[i].used) {
            AttachedSounds[i].used = true;
            break;
        }
    }
    if (i == static_cast<int>(AttachedSounds.size())) {
        AttachedSounds.emplace_back();
        AttachedSounds[i].used = true;
    }
    AttachedSounds[i].inst = inst;
    AttachedSounds[i].pos = at; // ONLINE: where the ride says it is
    AttachedSounds[i].mesh = mesh;
    int bank;
    int patch;
    if (sound < 100) {
        bank = 2;
        patch = sound;
    } else if (sound < 150) {
        bank = 8;
        patch = sound - 100;
    } else if (sound < 200) {
        bank = 9;
        patch = sound - 150;
    } else {
        bank = 4;
        patch = sound - 200;
    }
    AttachedSounds[i].patch = sound;
    float radius = 300.0f;
    int maxVol = 80;
    if (sound == 201) {
        if (SoundWorld->Location == kLOCATION_ABA1) {
            radius = 400.0f;
            maxVol = 50;
        }
    }
    SFX_Begin(bank, patch);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    GetStreamSys()->OPTS_Position(&AttachedSounds[i].pos);
    GetStreamSys()->OPTS_Radius(radius, -1.0f);
    GetStreamSys()->OPTS_MapToMaxVol(maxVol);
    AttachedSounds[i].handle = SFX_End();
}

// Stops the sound attached to the instance. mesh is not looked at.
void cSSXAudio::DetachSound(unsigned int inst, int soundId, int mesh)
{
    for (int i = 0; i < static_cast<int>(AttachedSounds.size()); i++) {
        if (AttachedSounds[i].used == true && AttachedSounds[i].inst == inst && AttachedSounds[i].patch == soundId) {
            GetStreamSys()->BANKMONITOR_StopHandle(AttachedSounds[i].handle, 0.0f, MONITOR_BANK);
            AttachedSounds[i].used = false;
        }
    }
    while (!AttachedSounds.empty() && !AttachedSounds.back().used) { // ONLINE: what isn't needed any more goes
        AttachedSounds.pop_back();
    }
}

// A punch thrown by or at a local human, played at the rider unless one played in the last moments.
void cSSXAudio::Punch(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        if (!PlayHistoryExists(5, 0)) {
            SFX_Begin(0, 90);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
            GetStreamSys()->OPTS_Position(&rider->Orientation.P);
            GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
            int slot = SFX_End();
            PlayHistoryAdd(5, slot, GetStreamSys()->mCounter + 50, 0, 0);
        }
    }
}

// Two riders hit each other near a camera, one of them a local human: played at the first rider, as loud as
// their speeds add up to, unless one played in the last moments.
void cSSXAudio::RiderCollision(cSoundRider* rider, float together)
{
    float range = 100.0f;
    if (CameraInRange(rider->getPosition(), range) < 0) {
        return;
    }
    if (rider->isLocalHuman()) {
        if (!PlayHistoryExists(7, 0)) {
            int patch = 54;
            int speed = (int)together;
            int vol = (int)TABLE_Scale(1, speed);
            SFX_Begin(0, patch);
            GetStreamSys()->OPTS_Vol(vol);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
            GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
            GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
            GetStreamSys()->OPTS_Position(&rider->Orientation.P);
            int slot = SFX_End();
            PlayHistoryAdd(7, slot, GetStreamSys()->mCounter + 50, 0, 0);
        }
    }
}

// A local human hit a wall: played at the rider, unless one played in the last moments.
void cSSXAudio::WallCollision(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        if (!PlayHistoryExists(6, 0)) {
            SFX_Begin(0, 54);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
            GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
            GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
            GetStreamSys()->OPTS_Position(&rider->Orientation.P);
            int slot = SFX_End();
            PlayHistoryAdd(6, slot, GetStreamSys()->mCounter + 50, 0, 0);
        }
    }
}

void cSSXAudio::KnockdownSFX(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        GetStreamSys()->MONITOR_Create(250, kCB_Play2DCallback, GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0), 0,
                                      0x72, 0x7F, 0);
    }
}

// The turbo monitor's callback: always keeps the instance.
int cSSXAudio::TurboUseCheck(cMonitorInstance* instance)
{
    return 1;
}

// A local human's turbo came on: starts the looping turbo sound if it isn't running, and plays the start
// sound when asked to.
void cSSXAudio::TurboOn(cSoundRider* rider, bool on)
{
    if (rider->isLocalHuman()) {
        GetStreamSys()->MONITOR_DestroyAll(kCB_TurboUseCheck);
        int loopPatch = 122;
        if (mTurboRef == 0) {
            SFX_Begin(0, loopPatch);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
            mTurboHandle = SFX_End();
        }
        if (on) {
            SFX_Begin(0, 74);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
            SFX_End();
        }
        mTurboRef++;
    }
}

// Stops the turbo sound once the last local human's turbo ends.
void cSSXAudio::TurboOff(cSoundRider* rider)
{
    if (!rider->isLocalHuman()) {
        return;
    }
    if (--mTurboRef > 0) {
        return;
    }
    if (mTurboRef == 0) {
        GetStreamSys()->BANKMONITOR_StopHandle(mTurboHandle, 0.0f, MONITOR_BANK);
    }
    mTurboRef = 0;
}

// A local human asked for turbo with none left: drops the turbo monitor and plays the deny sound.
void cSSXAudio::TurboDeny(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        GetStreamSys()->MONITOR_DestroyAll(kCB_TurboUseCheck);
        SFX_Begin(0, 108);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        SFX_End();
    }
}

// A local human reached an uber state: plays the sound after a delay, queues the speech for the state, and
// restarts the turbo use check if no turbo is on.
void cSSXAudio::MaxPowerEvent(cSoundRider* rider)
{
    if (!rider->isLocalHuman()) {
        return;
    }
    if (rider->isPastFinishLine()) {
        return;
    }
    GetStreamSys()->MONITOR_Create(400, kCB_Play2DCallback, GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0), 0,
                                  0x6B, 0x7F, 0);
    if (rider->UberState == eUS_SuperUberMax) {
        PlayFinishSpeech(rider, 16);
    } else if (rider->UberState >= eUS_SuperUberCapable) {
        PlayFinishSpeech(rider, 8);
    } else {
        PlayFinishSpeech(rider, 4);
    }
    GetStreamSys()->MONITOR_DestroyAll(kCB_TurboUseCheck);
    if (mTurboRef == 0) {
        GetStreamSys()->MONITOR_Create(
            3000, kCB_TurboUseCheck, rider, 0, 0, 0, 0);
    }
}

// A local human's uber state ran out: plays the sound, unless the game is paused or not in the race state.
void cSSXAudio::LoseMaxPowerEvent(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        bool play = true;
        if (rider->isPastFinishLine()) {
            play = false;
        }
        if (SoundWorld->Paused) {
            play = false;
        }
        if (SoundWorld->State != 4) {
            play = false;
        }
        if (play) {
            SFX_Begin(0, 105);
            GetStreamSys()->OPTS_Vol(127);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
            SFX_End();
        }
    }
}

// A local human tried an uber rail trick they can't do: plays the deny sound.
void cSSXAudio::UberRailDeny(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 108);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        SFX_End();
    }
}

// A local human (or the rider being watched) changed race position: plays the position sound when the rider
// took the lead, and the pass speech for whoever was passed.
void cSSXAudio::ChangePosition(cSoundRider* rider1, cSoundRider* rider2, cSoundRider* rider3, int unknown1, int unknown2)
{
    if (SoundWorld->State != 4) {
        return;
    }
    if (!rider1->isLocalHuman()) {
        if (GetFocusRider(-1) != rider1) {
            return;
        }
    }
    int riders = SoundWorld->getNumRiders();
    if (riders < 2) {
        return;
    }
    if (unknown2 == 0 && !PlayHistoryExists(1, 0)) {
        SFX_Begin(0, 109);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        int slot = SFX_End();
        PlayHistoryAdd(1, slot, GetStreamSys()->mCounter + 200, 0, 0);
    }
}

// A rider was put back on the track: plays the reset sound for a local human and ends the rider's wipeout
// and turbo sounds.
void cSSXAudio::PlayerResetEvent(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 123);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
        SFX_End();
    }
    WipeoutSlideEnd(rider);
    WipeoutTumbleEnd(rider);
    if (mTurboRef > 0) {
        TurboOff(rider);
    }
    if (rider == GetFocusRider(-1)) {
        ResetMusicLevel(rider);
    }
}

// A local human tweaked a grab.
void cSSXAudio::Tweak(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 119);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        SFX_End();
    }
}

// A local human's trick points changed: plays the points sound each time the count passes a hundred.
void cSSXAudio::PointsEvent(cSoundRider* rider, int points)
{
    if (rider->isLocalHuman()) {
        int value = points % 100;
        if (value < mPointsLastValue) {
            bool over = SoundWorld->Library->SNDover(mPointsEventHandle) != 0;
            if (!over) {
                GetStreamSys()->BANKMONITOR_StopHandle(mPointsEventHandle, 0.0f, MONITOR_BANK);
            }
            SFX_Begin(0, 77);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
            mPointsEventHandle = SFX_End();
        }
        mPointsLastValue = value;
    }
}

void cSSXAudio::BoostBar(cSoundRider* rider, float bar, float amount)
{
    bool localHuman = rider->Human && rider->Local;
    if (localHuman) {
        mBoostBarPitchMult[rider->ViewIndex] = 0x1000;
    }
}

// For each local human rider: ticks as the boost bar fills past each tenth (each tick a semitone-ish step
// higher, per view), and counts down the last seconds of uber time with a beep on each whole second, and
// on each half second in the last two, while the race runs unpaused.
void cSSXAudio::UpdateBoostBar()
{
    int count = SoundWorld->getNumPlayers();
    for (int i = 0; i < count; i++) {
        if (!SoundWorld->getRider(i)->isLocalHuman()) {
            continue;
        }
        cSoundRider* rider = SoundWorld->getRider(i);
        int bar = (int)EA::Math::fFloor(rider->BoostBar * 10.0f);
        if (mBoostBarPreviousValue[i] < bar && bar > 0) {
            GetStreamSys()->MONITOR_Create(150, kCB_Play2DCallbackWithPitchMult, GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0),
                                           0, 0x65, 0x7F, mBoostBarPitchMult[rider->ViewIndex]);
            mBoostBarPitchMult[rider->ViewIndex] += 0x100;
        }
        mBoostBarPreviousValue[i] = bar;
        int uber = (int)EA::Math::fFloor(rider->UberStateSec * 2.0f);
        if (uber > 0 && uber == mUberSecPreviousValue[i] - 1 && uber < 13 && ((uber & 1) == 0 || uber < 5)) {
            bool play = true;
            if (rider->isPastFinishLine()) {
                play = false;
            }
            if (SoundWorld->Paused) {
                play = false;
            }
            if (SoundWorld->State != 4) {
                play = false;
            }
            if (play) {
                SFX_Begin(0, 0x68); // the PSP uses 0x93
                GetStreamSys()->OPTS_Vol(127);
                GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
                SFX_End();
            }
        }
        mUberSecPreviousValue[i] = uber;
    }
}

// A local human started an uber spin: restarts the looping spin sound.
void cSSXAudio::StartUberSpin(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        if (mUberSpinHandle != -1) {
            GetStreamSys()->BANKMONITOR_StopHandle(mUberSpinHandle, 0.0f, MONITOR_BANK);
        }
        SFX_Begin(0, 102);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        mUberSpinHandle = SFX_End();
    }
}

// Stops the uber spin loop (for the local human rider, or unconditionally without one).
void cSSXAudio::EndUberSpin(cSoundRider* rider)
{
    if (rider == 0 || rider->isLocalHuman()) {
        if (mUberSpinHandle != -1) {
            GetStreamSys()->BANKMONITOR_StopHandle(mUberSpinHandle, 0.0f, MONITOR_BANK);
            mUberSpinHandle = -1;
        }
    }
}

// A local human landed uber tricks: plays the sound, and queues the speech when the total reaches four.
void cSSXAudio::LandedUberTrick(cSoundRider* rider, int numUbers, int totalUbers)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 103);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        SFX_End();
        int total = totalUbers + numUbers;
        if (totalUbers < 4 && total >= 4) {
            if (total < 9) {
                ArcadeUberSpeech(rider, 1);
            }
        }
    }
}

// Plays speech 2 when the focus rider reaches the top uber level while riding (not right after the focus moved
// to another view).
void cSSXAudio::UpdateLandedUber()
{
    cSoundRider* rider = GetFocusRider(-1);
    if (rider->ViewIndex == mLastUberView) {
        if (rider->UberState == eUS_SuperUberMax && mLastUberState != eUS_SuperUberMax
            && SoundWorld->State == 4) {
            ArcadeUberSpeech(rider, 2);
        }
    } else {
        mLastUberView = rider->ViewIndex;
    }
    mLastUberState = rider->UberState;
}

// Passes a local human rider on to ArcadeUberSpeech with 8.
void cSSXAudio::LandedMonsterCombo(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        ArcadeUberSpeech(rider, 8);
    }
}

// A local human's bindings sounds (patches 80 to 82), played at the rider.
void cSSXAudio::BindingsOn(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 80);
        GetStreamSys()->OPTS_Vol(127);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
        GetStreamSys()->OPTS_Position(&rider->Orientation.P);
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

void cSSXAudio::BindingsOff(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 81);
        GetStreamSys()->OPTS_Vol(127);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
        GetStreamSys()->OPTS_Position(&rider->Orientation.P);
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

void cSSXAudio::UndoBindings(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 82);
        GetStreamSys()->OPTS_Vol(127);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
        GetStreamSys()->OPTS_Position(&rider->Orientation.P);
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        SFX_End();
    }
}

// One beep of the start countdown. At 3 the menu music starts fading out; at 1 the race music is picked and
// started.
void cSSXAudio::CountdownBeep(int count)
{
    SFX_Begin(0, 78);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    SFX_End();
    if (count == 3) {
        int state = GetMusicSys()->MUSIC_GetState();
        if (state == 0xC9 || state == 1 || state == 2 || state == 3) {
            if (Unknown627C) {
                GetMusicSys()->MUSIC_FadeOut(2.0f);
            }
        }
    }
    if (count == 1) {
        int state = GetMusicSys()->MUSIC_GetState();
        if (!GetMusicSys()->mSongPlaying || state == 0xC9 || state == 1 || state == 2 || state == 3) {
            if (Unknown627C) {
                PickRandomSong();
                StartEventMusic(0);
                GetMusicSys()->MUSIC_Pause();
            }
        }
    }
}

// ONLINE: a part of CountdownGateDrop, also for a race by another game's rules.
void cSSXAudio::GateDropSFX()
{
    SFX_Play2D(0, 98);
    SFX_Begin(0, 94);
    GetStreamSys()->OPTS_Vol(127);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
    SFX_End();
}

// The start gate drops: plays the gate sounds, starts the event's music and has the DJ open it.
void cSSXAudio::CountdownGateDrop()
{
    MUSIC_Resume();
    GateDropSFX();
    if (Unknown627C) {
        GetMusicSys()->MUSIC_EventIfChanged(0);
    }
    if (!PlayHistoryExists(0, 0)) { // there is one once the race was begun again
        StartGateDropSpeech();
    }
}

void cSSXAudio::PauseSFX()
{
    if (!mSFXPaused) {
        mSFXPaused = true;
        cMonitor::mPaused = 1;
        GetStreamSys()->BANKMONITOR_Pause();
    }
}

void cSSXAudio::ResumeSFX()
{
    if (mSFXPaused) {
        mSFXPaused = false;
        GetStreamSys()->BANKMONITOR_Resume();
        cMonitor::mPaused = 0;
        GetStreamSys()->BANKMONITOR_CameraChange();
    }
}

// A pickup icon was collected (by a local human, when a rider is given). A trick multiplier also queues the
// speech for its size.
void cSSXAudio::PlayIconSound(int type, cSoundRider* rider, float multiplier)
{
    if (rider && !rider->isLocalHuman()) {
        return;
    }
    int patch = 116;
    if (type == keIcon_SpeedBoost) {
        patch = 112;
    } else if (type == keIcon_TrickBoost) {
        patch = 113;
    } else if (type == keIcon_TrickMultiplier) {
        patch = 117;
    } else if (type == keIcon_Points) {
        patch = 118;
    }
    SFX_Begin(0, patch);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
    SFX_End();
    if (type == keIcon_TrickMultiplier) {
        if (multiplier == 2.0f) {
            ArcadeIconSpeech(rider, 1);
        } else if (multiplier == 3.0f) {
            ArcadeIconSpeech(rider, 2);
        } else if (multiplier == 5.0f) {
            ArcadeIconSpeech(rider, 4);
        } else if (multiplier == 10.0f) {
            ArcadeIconSpeech(rider, 8);
        }
    }
}

// When the first rider moves onto a patch of another section: starts the tone in the first 22 sections, and
// otherwise fades out the tone and the sounds of the two attached banks.
// PSP name (a tweakable there): cfm_sav::Audio_SFX_kTrackBankFadeTime (confman/cmaudio.h).
static const float kTrackBankFadeTime = 5.029984f;

void cSSXAudio::UpdateTrackBanks()
{
    cSoundRider* rider = SoundWorld->getRider(0);
    if (rider->PatchSection < 0) {
        return;
    }
    if (rider->PatchSection == mLastPatchSection) {
        return;
    }
    mLastPatchSection = rider->PatchSection;
    if (rider->SectionID < 22) {
        StartTone();
    } else {
        StopTone(kTrackBankFadeTime);
        BANKMONITOR_StopBank(8, kTrackBankFadeTime);
        BANKMONITOR_StopBank(9, kTrackBankFadeTime);
    }
}

// Starts the section's looping tone from the second attached bank, if one is attached.
void cSSXAudio::StartTone()
{
    if (mTrackBankLoaded[1]) {
        SFX_Begin(9, 0);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
        mToneHandle = SFX_End();
    }
    mPlayingTone = 1;
}

// Stops the tone once its sound has finished.
void cSSXAudio::UpdateTone()
{
    if (!mPlayingTone) {
        return;
    }
    bool over = SoundWorld->Library->SNDover(mToneHandle) != 0;
    if (over) {
        StopTone(0.0f);
        StartTone();
    }
}

void cSSXAudio::StopTone(float fadeTime)
{
    if (!mPlayingTone) {
        return;
    }
    if (mToneHandle >= 0) {
        GetStreamSys()->BANKMONITOR_StopHandle(mToneHandle, fadeTime, MONITOR_BANK);
        mToneHandle = -1;
    }
    mPlayingTone = 0;
}

void cSSXAudio::HandPlantSound(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        SFX_Begin(0, 97);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        SFX_End();
    }
}

// Counts the avalanches in progress. The first starts the avalanche loop at the avalanche's average position
// near the focus rider; when the last ends, the loop fades out over 2 seconds and the hit sounds are forgotten.
void cSSXAudio::PlayThunder(float)
{
    if (mThunderHandle >= 0 && !SoundWorld->Library->SNDover(mThunderHandle)) {
        GetStreamSys()->BANKMONITOR_StopHandle(mThunderHandle, 0.0f, MONITOR_BANK);
    }
    SFX_Begin(8, 16);
    GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
    mThunderHandle = SFX_End();
}

void cSSXAudio::Avalanche(bool start)
{
    if (start) {
        if (++mAvalancheInstanceCount == 1) {
            cSoundRider* rider = GetFocusRider(-1);
            mpAvalancheRiderIndex = rider->getAIIndex();
            mAvalancheData = rider->AvalancheNear;
            SFX_Begin(8, 2);
            GetStreamSys()->OPTS_Vol(GetAvalancheVolume(&mAvalancheData));
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_SFX, 0));
            GetStreamSys()->OPTS_Position(&mAvalancheData.m_averagePosition);
            GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
            GetStreamSys()->OPTS_Callback(kCB_HandleAvalanche);
            GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
            GetStreamSys()->OPTS_ExternalVol(true);
            mAvalancheLoopHandle = SFX_End();
        }
    } else if (--mAvalancheInstanceCount == 0) {
        GetStreamSys()->BANKMONITOR_StopHandle(mAvalancheLoopHandle, 2.0f, MONITOR_BANK);
        GetStreamSys()->BANKMONITOR_DestroyAll(kCB_HandleAvalanche);
        for (int i = 0; i < 3; i++) {
            mAvalancheHitHandles[i] = -1;
        }
    }
}

// The avalanche loop's volume: louder the nearer and the bigger the avalanche.
int cSSXAudio::GetAvalancheVolume(tAvalancheNear* avalancheData)
{
    float volume = (100.0f - avalancheData->m_distance * 0.01f) * 1.27f * avalancheData->m_averageScale;
    volume = SNDOPTS_MAX(SNDOPTS_MIN((int)(volume * 8.466667f), 127), 0);
    return (int)volume;
}

// Keeps the avalanche loop's volume up to date with the avalanche around the listening rider.
void cSSXAudio::HandleAvalanche(cBankMonitorInstance* Inst, float Time)
{
    if (mpAvalancheRiderIndex < SoundWorld->getNumRiders()) {
        cSoundRider* pRider = SoundWorld->getRider(mpAvalancheRiderIndex);
        mAvalancheData = pRider->AvalancheNear;
        Inst->UpdateVol(GetAvalancheVolume(&mAvalancheData));
    }
}

void cSSXAudio::ResetWipeoutRecoverHit(cSoundRider* rider)
{
    if (rider->isLocalHuman()) { // ONLINE: the others have no view, and wrote before the array
        mLastWipeoutRecoverPercent[rider->getViewIndex()] = 0.0f;
    }
}

// A local human's wipeout recovery bar went up: the pitch rises with how full the bar is.
void cSSXAudio::PlayWipeoutRecoverHit(cSoundRider* rider, float percent)
{
    if (rider->isLocalHuman()) {
        int view = rider->getViewIndex();
        unsigned short pitch = (int)((ps2_min(percent, mLastWipeoutRecoverPercent[view])) * 5.0f) * 80 + 0x1000;
        SFX_Begin(0, 95);
        GetStreamSys()->OPTS_Vol(127);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
        GetStreamSys()->OPTS_PitchMult(pitch);
        SFX_End();
        mLastWipeoutRecoverPercent[view] = percent;
    }
}

// A local human's wipeout recovery bar filled up: played once per recovery.
void cSSXAudio::PlayWipeoutRecoverFull(cSoundRider* rider)
{
    if (rider->isLocalHuman()) {
        int view = rider->getViewIndex();
        if (mLastWipeoutRecoverPercent[view] != 1.0f) {
            SFX_Begin(0, 96);
            GetStreamSys()->OPTS_Vol(127);
            GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_ArcadeSFX, 0));
            SFX_End();
            mLastWipeoutRecoverPercent[view] = 1.0f;
        }
    }
}

// cSSXAudio's override of the speech system's GetSpeechVolumeIdentifier: speech instance 0 is classed by its
// file name: "DJ_" is the DJ control in game (2) and 11 in the front end, "PA_" the PA (3), "Arcade" 10, anything else
// the character (4). Other instances give -1.
int cSSXAudio::GetSpeechVolumeIdentifier(int channel, char* name)
{
    if (channel == 0) {
        if (name[0] == 'D' && name[1] == 'J' && name[2] == '_') {
            mSpeechVolumeID = 2; // ONLINE: in a race
        } else if (name[0] == 'P' && name[1] == 'A' && name[2] == '_') {
            mSpeechVolumeID = 3;
        } else if (name[0] == 'A' && name[1] == 'r' && name[2] == 'c' && name[3] == 'a' && name[4] == 'd' &&
                   name[5] == 'e') {
            mSpeechVolumeID = 10;
        } else {
            mSpeechVolumeID = 4;
        }
        return mSpeechVolumeID;
    }
    return -1;
}

// cSSXAudio's override of the speech system's UpdateSpeechVolume: the applied volume of the control the
// identifier names, for speech instance 0 only; control 2 ducks the music first, control 11 has its own value.
float* cSSXAudio::UpdateSpeechVolume(int channel, int identifier, int unknown2)
{
    if (!channel) {
        if (identifier == 2) {
            DuckToStream(0, 0.99990249f, 0.64999938f); // cfm_sav's Audio_Speech_kDJDuckMusicTime and Level
        }
        if (identifier == 11) {
            return &Unknown5730;
        }
        return GetCurrAppliedVolumePtr(static_cast<eVolumeControl>(identifier), unknown2);
    }
    return 0;
}

// How near the camera a rider has to be to be heard speaking.
float gSpeechRepeatDelay = 30.0f;

// Plays the sound for a menu event; the front-end and in-game menus share their sounds, and the text scrolling
// and selecting events have none on the PS2.
void cSSXAudio::MenuSound(eMenuSoundType type)
{
    int sound = -1;
    switch (type) {
    case keMenuSoundType_FEScrollText:
    case keMenuSoundType_FESelectText:
        sound = -1;
        break;
    case keMenuSoundType_FEChallenge:
        sound = 0x10;
        break;
    case keMenuSoundType_FEMail:
        sound = 0x11;
        break;
    case keMenuSoundType_FEForward:
    case keMenuSoundType_IGForward:
        sound = 3;
        break;
    case keMenuSoundType_FEBack:
    case keMenuSoundType_IGBack:
        sound = 4;
        break;
    case keMenuSoundType_FELeftRight:
    case keMenuSoundType_IGLeftRight:
        sound = 2;
        break;
    case keMenuSoundType_FEUpDown:
    case keMenuSoundType_IGUpDown:
        sound = 1;
        break;
    case keMenuSoundType_FEError:
    case keMenuSoundType_IGError:
        sound = 0xD;
        break;
    case keMenuSoundType_IGOverlayPopup:
        sound = 0x12;
        break;
    case keMenuSoundType_SnowSwoosh:
        sound = 7;
        break;
    }
    if (sound != -1) {
        SFX_Play2D(0, sound);
    }
}

// ---- sound/ssxSpeech.cpp: the grunts. What riders and the announcers say is in ssxSpeech.cpp.

int GetGruntIdentity(int identity) // ONLINE: by the number, as the bank is chosen before there is a rider
{
    if (identity < 10) {
        return identity;
    }
    switch (identity) {
    case 14:
    case 16:
    case 21:
        return 6;
    default:
        return 7;
    }
}

int cSSXAudio::GetGruntBank(cSoundRider* rider)
{
    return rider->getAIIndex() != 0 ? 0xF : 0xE;
}

// A rider says one line of the given kind (unnamed): picks the grunt bank and patch, sets up the play options and
// plays it. Unless forced, someone other than a local human stays quiet while already speaking.
void cSSXAudio::PlayGrunt(cSoundRider* rider, int kind, int force)
{
    if (GetCurrSetVolume(keVolumeControl_Character) != 0.0f) {
        bool finished = rider->PostFinishSec >= 0.0f;
        if (finished) {
            return;
        }
        if (PlayHistoryExists(3, 0)) {
            return;
        }
        if (rider->Guest) { // ONLINE
            if (force || CameraInRange(rider->getPosition(), 100.0f) >= 0) {
                SoundWorld->Remarks.push_back({cSoundWorld::kGrunt, rider});
            }
            return;
        }
        int bank = GetGruntBank(rider);
        int patch;
        if (bank == 0xE) {
            if (kind == 1) {
                patch = (GetStreamSys()->SndRand() & 0x7FFF) * 3 / 0x7FFFu;
            } else if (kind == 0) {
                patch = (GetStreamSys()->SndRand() & 0x7FFF) * 3 / 0x7FFFu + 3;
            } else {
                patch = Unknown5734;
                Unknown5734 = patch + 1;
                if (Unknown5734 >= 6) {
                    Unknown5734 = 0;
                }
            }
        } else if (kind == 1) {
            patch = GetGruntIdentity(rider->getIdentity()) * 2 + 1;
        } else {
            patch = GetGruntIdentity(rider->getIdentity()) * 2;
        }
        int volume = GetGruntVol(rider);
        SFX_Begin(bank, patch);
        GetStreamSys()->OPTS_Vol(volume);
        GetStreamSys()->OPTS_Viewport(GetClosestCamera(rider));
        PanPlayer(rider);
        GetStreamSys()->OPTS_VolControl(GetCurrAppliedVolumePtr(keVolumeControl_Character, rider->getIdentity()));
        if (rider->isLocalHuman()) {
            GetStreamSys()->OPTS_Radius(kCharSpeechRadius, -1.0f);
        } else {
            GetStreamSys()->OPTS_Radius(100.0f, -1.0f);
        }
        GetStreamSys()->OPTS_Position(&rider->getPosition());
        int slot = SFX_End();
        PlayHistoryAdd(3, slot, GetStreamSys()->mCounter + 50, 0, 0);
    }
}

void cSSXAudio::PlayBumpGrunt(cSoundRider* rider, int local)
{
    if (GetCurrSetVolume(keVolumeControl_Character) != 0.0f) {
        bool other = false;
        if (rider->isComputer() || !rider->Local) {
            other = true;
        }
        if (other && GetFocusRider(-1) != rider) {
            return;
        }
        bool finished = rider->PostFinishSec >= 0.0f;
        if (finished) {
            return;
        }
        if (GetSpeechSys()->SPEECH_IsReady(0)) {
            if (CameraInRange(rider->getPosition(), gSpeechRepeatDelay) >= 0) {
                PlayGrunt(rider, keCharGruntLength_Cycle, 0);
                if (local && rider->isLocalHuman()) {
                    int speaker = GetRiderSpeakerBit(rider);
                    if (GetSpeechSys()->SPEECH_AddEntry(0, 0x2077, rider, rider->getIdentity(),
                                                     0.0f, 0, false)) {
                        gSPCH_AddEvent(SPCH_MakeEventSpec(1, 0, 0x2077), 1, speaker);
                    }
                }
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
