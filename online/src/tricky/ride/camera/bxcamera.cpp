// Copied from SSX Tricky's decomp (camera/bxcamera.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "math/matrix.h"
#include "camera/camera.h"
#include "camera/bxcamera.h"
#include "camera/camdirector.h"
#include "camera/camregion.h"
#include "camera/camfile.h"
#include "math/eamath.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"
#include <stdio.h>
#include <string.h>

namespace ssx::online::tricky::ride {
// Order matters for the match.


// Descriptive name: t3Vector's operator/, in line.
static inline t3Vector divided(const t3Vector& v, float scale)
{
    float inverse = 1.0f / scale;
    return t3Vector(v.Vector.X * inverse, v.Vector.Y * inverse, v.Vector.Z * inverse);
}

// Descriptive name.
static inline eControlState getControlState(const cBoarder* boarder) { return boarder->ControlState; }

// Descriptive name: the point that is amount of the way from a to b.
static inline t3Vector mixed(const t3Vector& a, const t3Vector& b, float amount)
{
    return (1.0f - amount) * a + amount * b;
}

// Descriptive names: how long the last picture fades out, and how much of the view's movement a wipeout holds back at most.
#define FADE_SECONDS 0.6f
#define MAX_WIPEOUT_AMOUNT 0.98f

void tCamTarget::updatePosition()
{
    if (Boarder) {
        Position = getRow(Boarder->RiderMatrix, 3);
        Heading = Boarder->Heading;
        Direction = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    }
}

// The direction is smoothed unless restart is set.
void tCamTarget::update(int restart)
{
    if (Boarder) {
        if ((Direction.x() == 0.0f && Direction.y() == 0.0f) || ~Direction < 0.5f) {
            restart = 1;
        }
        if (getControlState(Boarder) != CS_GetupFromSit && Boarder->getMotionState() == MS_Wipeout) {
            if (!restart) {
                Direction = (tickKeep(0.99f) * (!Direction)) * ~Boarder->Velocity + asVector3(tickPart(0.01f) * Boarder->Velocity);
            } else {
                Direction = Boarder->Velocity;
            }
        } else if (getControlState(Boarder) != CS_GetupFromSit && Boarder->getMotionState() == MS_WipeoutRecover) {
            if (!restart) {
                Direction = (tickKeep(0.95f) * (!Direction)) * ~Boarder->Velocity + asVector3(tickPart(0.05f) * Boarder->Velocity);
            } else {
                Direction = Boarder->Velocity;
            }
        } else {
            Heading = Boarder->Heading;
            if (restart) {
                if (~Boarder->Velocity < 10.0f) {
                    Direction = Boarder->Forward;
                } else {
                    Direction = Boarder->Velocity;
                }
            } else {
                if (~Boarder->Velocity < 10.0f) {
                    Direction = (tickKeep(0.95f) * (!Direction)) + asVector3(tickPart(0.05f) * Boarder->Forward);
                } else {
                    Direction = (tickKeep(0.95f) * (!Direction)) + asVector3(tickPart(0.05f) * !Boarder->Velocity);
                }
            }
        }
        Position = getRow(Boarder->RiderMatrix, 3);
    }
    Direction = !Direction;
}

cBxCamera::cBxCamera()
{
    cRace::Now->Cameras.HoldFrames = 0;
    cRace::Now->Cameras.FadeRunning = false;
    cRace::Now->Cameras.FadeTime = 0.0f;
    resetToDefault();
}

void cBxCamera::restartActiveView()
{
    restartView();
}

void cBxCamera::resetToDefault()
{
    View = kCameraView_ChaseNear;
    reset();
}

void cBxCamera::reset()
{
    applyView();
    WipeoutAmount = 0.0f;
    Restart = 1;
    RestartTwice = 1;
    PreviousMode = kCameraMode_ChaseNear;
    StillFrames = 0;
    HasTargets = 0;
    IgnoresRegions = false;
    HasBlended = 0;
    HasMoved = 0;
    IsScripted = 0;
    KeepsCamera = false;
    IsWaiting = 0;
    IsOnPath = 0;
    HasUnusedValue = false;
    WaitsForNarrator = false;
    IsReplay = false;
    IsBlocked = 0;
    NumCallers = 0;
    LeansFully = false;
    Shot.Position.Vector.X = 0.0f;
    Shot.Position.Vector.Y = 0.0f;
    Shot.Position.Vector.Z = 0.0f;
    Shot.Yaw = 0.0f;
    Shot.Roll = 0.0f;
    Shot.Pitch = 0.0f;
    Shot.FieldOfView = 1.5f;
    Shot.PlaceYaw = 0.0f;
    Shot.PlacePitch = 0.0f;
    WantedShot = Shot;
    SmoothPosition = Shot.Position;
}

const tCamShot* cBxCamera::getShot() { return &Shot; }

// Descriptive name: the target of a rider's character, from 14 on, is that rider.
static inline void setCharacterTarget(cBxCamera* camera, int index)
{
    for (int i = kCamActor_FirstCharacter; i < NUM_CAMERA_TARGETS; i++) {
        if (cAppMan::TheAppMan->Game->getRider(index)->Entry->Rider == i - kCamActor_FirstCharacter) {
            camera->Targets[i].Boarder = cAppMan::TheAppMan->Game->getRider(index);
            return;
        }
    }
}

// Sets the targets up for a rider: themselves first, the others after them, then the ones before and after them in the
// list of riders, and from kCamActor_FirstCharacter on the place of each rider's character.
void cBxCamera::setRider(cBoarder* rider)
{
    Targets[0].Boarder = rider;
    for (int j = kCamActor_FirstCharacter; j < NUM_CAMERA_TARGETS; j++) {
        Targets[j].Boarder = 0;
    }
    Targets[kCamActor_BeforePlayer1].Boarder = 0;
    Targets[kCamActor_AfterPlayer1].Boarder = 0;
    int next = 1;
    for (int i = 0; i < cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated; i++) {
        if (cAppMan::TheAppMan->Game->getRider(i) != Targets[0].Boarder) {
            if (next < kCamTarget_Landing) { // ONLINE: there can be more of them than the game has
                Targets[next++].Boarder = cAppMan::TheAppMan->Game->getRider(i);
            }
        } else {
            if (i > 0) {
                Targets[kCamActor_BeforePlayer1].Boarder = cAppMan::TheAppMan->Game->getRider(i - 1);
            }
            if (i < cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated - 1) {
                Targets[kCamActor_AfterPlayer1].Boarder = cAppMan::TheAppMan->Game->getRider(i + 1);
            }
        }
        setCharacterTarget(this, i);
    }
}

int cBxCamera::getViewNumber()
{
    int view = kCameraView_ChaseNear;
    switch (Mode) {
    case kCameraMode_Board:
        view = kCameraView_Board;
        break;
    case kCameraMode_ChaseNear:
        view = kCameraView_ChaseNear;
        break;
    case kCameraMode_ChaseFar:
        view = kCameraView_ChaseFar;
        break;
    case kCameraMode_ChaseOverHead:
        view = kCameraView_ChaseOverHead;
        break;
    }
    return view;
}

void cBxCamera::changeView(int back)
{
    if (back) {
        View--;
        if (View < 0) {
            View = kNumCameraViews - 1;
        }
    } else {
        View++;
        if (View >= kNumCameraViews) {
            View = 0;
        }
    }
    applyView();
}

void cBxCamera::setView(int view)
{
    View = view;
    applyView();
}

void cBxCamera::applyView()
{
    switch (View) {
    case kCameraView_Board:
        Mode = kCameraMode_Board;
        stopScript(1);
        break;
    case kCameraView_ChaseNear:
        Mode = kCameraMode_ChaseNear;
        stopScript(1);
        break;
    case kCameraView_ChaseFar:
        Mode = kCameraMode_ChaseFar;
        stopScript(1);
        break;
    case kCameraView_ChaseOverHead:
        Mode = kCameraMode_ChaseOverHead;
        stopScript(1);
        break;
    default:
        Mode = kCameraMode_ChaseNear;
        stopScript(1);
        break;
    }
    Restart = 1;
}

int cBxCamera::getTargetRider(int target)
{
    const tCamTarget& entry = Targets[target];
    for (int i = 0; i < cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated; i++) {
        if (entry.Boarder == cAppMan::TheAppMan->Game->getRider(i)) {
            return i;
        }
    }
    return 0;
}

cBoarder* cBxCamera::getRider() { return Targets[0].Boarder; }

void cBxCamera::updateTargets()
{
    int i;
    for (i = 0; i < NUM_CAMERA_TARGETS; i++) {
        LastTargets[i] = Targets[i];
    }
    HasTargets = 1;
    for (i = 0; i < cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated && i < kCamTarget_Landing; i++) { // ONLINE: as in setRider
        Targets[i].update(Restart);
    }
    if (Targets[0].Boarder) {
        Targets[kCamTarget_Landing].Boarder = Targets[0].Boarder;
        Targets[kCamTarget_Landing].Position = Targets[0].Boarder->AirPredictor.getLandPosition();
    }
    for (i = 0; i < NUM_CAMERA_TARGETS - kCamActor_Player2; i++) {
        Targets[kCamActor_Player2 + i].updatePosition();
    }
    if (StillFrames < MAX_STILL_FRAMES) {
        for (i = 0; i < NUM_CAMERA_TARGETS; i++) {
            ViewTargets[i] = Targets[i];
        }
    }
}

// Descriptive name: the difference of two angles, within half a turn.
float angleDifference(float angle, float centre) { return minradian(angle - centre); }

// Moves the view (Shot) towards where the camera wants it (WantedShot), or puts it there.
void cBxCamera::moveView()
{
    HasMoved = 1;
    t3Vector target = WantedShot.Position;
    if (StillFrames < MAX_STILL_FRAMES) {
        Shot.Unknown34 = CAMSHOT_UNSET;
    }
    if (!Restart && !WantedShot.Restart) {
        if (!HasBlended || (WantedShot.HasPositionSmoothing && WantedShot.PositionSmoothing > 0)) {
            SmoothPosition = mixed(SmoothPosition, WantedShot.Position, tickPart(0.2f));
            target = SmoothPosition;
        } else {
            SmoothPosition = WantedShot.Position;
        }
        // How long the position takes, as frames is for the angles.
        float positionFrames = 1.0f;
        float frames = WantedShot.TurnFrames;
        if (frames < 50.0f && WipeoutAmount > 0.0f) {
            frames = WipeoutAmount * 20.0f + 10.0f;
        }
        frames = (frames);
        if (StillFrames < MAX_STILL_FRAMES) {
            Shot.Position += divided(target - Shot.Position, positionFrames);
        }
        if (WantedShot.HasTargetDirection) {
            if (WipeoutAmount > 0.0f) {
                pushOffGround(&Shot.Position, &WantedShot.TargetDirection, 50.0f);
            }
            if (angleDifference(WantedShot.Yaw, WantedShot.PlaceYaw) < 0.0f) {
                WantedShot.Yaw = angleDifference(WantedShot.Yaw + EA::Math::kPi, 0.0f);
                WantedShot.Pitch = angleDifference(EA::Math::kPi, WantedShot.Pitch);
            }
        }
        if (StillFrames == MAX_STILL_FRAMES) {
            WantedShot = Shot;
        }
        Shot.Yaw += angleDifference(WantedShot.Yaw, Shot.Yaw) / frames;
        Shot.Pitch += angleDifference(WantedShot.Pitch, Shot.Pitch) / frames;
        Shot.Roll += angleDifference(WantedShot.Roll, Shot.Roll) / (25.0f);
        Shot.FieldOfView += (WantedShot.FieldOfView - Shot.FieldOfView) / frames;
    } else {
        WantedShot.Restart = CAMSHOT_UNSET;
        if (WantedShot.HasTargetDirection) {
            if (angleDifference(WantedShot.Yaw, WantedShot.PlaceYaw) < 0.0f) {
                WantedShot.Yaw = angleDifference(WantedShot.Yaw + EA::Math::kPi, 0.0f);
                WantedShot.Pitch = angleDifference(EA::Math::kPi, WantedShot.Pitch);
            }
        }
        if (StillFrames == MAX_STILL_FRAMES) {
            WantedShot = Shot;
        }
        Shot = WantedShot;
        SmoothPosition = WantedShot.Position;
        if (WantedShot.HasTargetDirection && WipeoutAmount > 0.0f) {
            pushOffGround(&Shot.Position, &WantedShot.TargetDirection, 50.0f);
        }
        SinceLanding = 500.0f; // long enough ago that the view doesn't dip
    }
    if (!RestartTwice) {
        Restart = 0;
    }
    RestartTwice = 0;
    HasBlended = 0;
}

void cBxCamera::updateCamera(const char* name)
{
    CamCamera camera(name);
    if (!Restart) {
        if (HasMoved) {
            return;
        }
        tCamShot before = WantedShot;
        IsBlocked = camera.getPosition()->placeShot(&WantedShot, ViewTargets, Restart, 0);
        WantedShot.Position = before.Position + (WantedShot.Position - before.Position) * (1.0f - WipeoutAmount);
    } else {
        camera.getPosition()->placeShot(&WantedShot, ViewTargets, Restart, 0);
    }
    switch (Mode) {
    case kCameraMode_Board:
    case kCameraMode_ChaseEyes:
    case kCameraMode_ChaseNear:
    case kCameraMode_ChaseFar:
    case kCameraMode_ChaseOverHead:
        camera.getLook()->aimShot(&WantedShot, ViewTargets, Restart, &SinceLanding, LeansFully, 1, 0.0f);
        break;
    default:
        camera.getLook()->aimShot(&WantedShot, ViewTargets, Restart, &SinceLanding, LeansFully, 0, 0.0f);
        break;
    }
    moveView();
}

void cBxCamera::updateFade()
{
    if (cRace::Now->Cameras.FadeRunning) {
        Shot.LastPicture = hermite(0.7f, 0.0f, 1.6f, 0.0f, cRace::Now->Cameras.FadeTime / FADE_SECONDS);
        if (Shot.LastPicture > 0.99f) {
            Shot.LastPicture = 0.99f;
        }
        cRace::Now->Cameras.FadeTime += TICK_DT;
        if (cRace::Now->Cameras.FadeTime >= FADE_SECONDS) {
            cRace::Now->Cameras.FadeRunning = false;
        }
    } else {
        Shot.LastPicture = 0.0f;
    }
    if (cRace::Now->Cameras.HoldFrames > 0) {
        cRace::Now->Cameras.HoldFrames -= tickFrame60();
        Shot.LastPicture = 1.0f;
    }
}

void startFade()
{
    cRace::Now->Cameras.FadeTime = 0.0f;
    cRace::Now->Cameras.FadeRunning = true;
}

void holdPicture() { cRace::Now->Cameras.HoldFrames = 10; }

void cBxCamera::finishShot(CamCamera& camera)
{
    Shot.NearPlane = camera.Data->NearPlane;
    updateFade();
}

void cBxCamera::useCameraIfFree(const char* name)
{
    if (!IsScripted && !IsOnPath) {
        useCamera(name);
    }
}

void cBxCamera::useCamera(const char* name)
{
    strcpy(Name, name);
    CamCamera camera(name);
    if (camera.Data->StandsStill) {
        StillFrames += tickFrame60();
        if (StillFrames > MAX_STILL_FRAMES) {
            StillFrames = MAX_STILL_FRAMES;
        }
    } else {
        StillFrames = 0;
    }
    updateCamera(name);
    finishShot(camera);
}


static const char kNoCameraName[] = "";
tCamModeName kCameraModeNames[8] = {
    { kCameraMode_Reverse, "chase reverse" },
    { kCameraMode_Board, "chase board" },
    { kCameraMode_ChaseEyes, "chase eyes" },
    { kCameraMode_ChaseNear, "chase near" },
    { kCameraMode_ChaseFar, "chase far" },
    { kCameraMode_ChaseOverHead, "chase over" },
    { kCameraMode_Manual, "replay start" },
    { kCameraMode_End, kNoCameraName },
};

// Moves the view from one camera to another; amount goes from 0 to 1. Returns whether it is there.
int cBxCamera::blendCameras(const char* from, const char* to, float amount)
{
    tCamShot& first = BlendFirst; // ONLINE: of this camera, not of all
    tCamShot& second = BlendSecond;
    int restart = 0;
    if (amount <= 0.0f) {
        first = WantedShot;
        second = WantedShot;
        restart = 1;
    }
    float time = 0.0f;
    CamCamera firstCamera(from);
    firstCamera.getPosition()->placeShot(&first, ViewTargets, Restart, &time);
    firstCamera.getLook()->aimShot(&first, ViewTargets, Restart, &SinceLanding, LeansFully, 0, time);
    CamCamera secondCamera(to);
    secondCamera.getPosition()->placeShot(&second, ViewTargets, restart, &time);
    secondCamera.getLook()->aimShot(&second, ViewTargets, restart, &SinceLanding, LeansFully, 0, time);
    if (amount >= 1.0f) {
        WantedShot = second;
        WantedShot.HasTargetDirection = CAMSHOT_UNSET;
        moveView();
        finishShot(secondCamera);
        HasBlended = 1;
        return 1;
    }
    WantedShot.Position = (second.Position - first.Position) * amount + first.Position;
    WantedShot.Yaw = first.Yaw + angleDifference(second.Yaw, first.Yaw) * amount;
    WantedShot.Pitch = first.Pitch + angleDifference(second.Pitch, first.Pitch) * amount;
    WantedShot.Roll = first.Roll + angleDifference(second.Roll, first.Roll) * amount;
    WantedShot.FieldOfView = first.FieldOfView + (second.FieldOfView - first.FieldOfView) * amount;
    WantedShot.HasTargetDirection = CAMSHOT_UNSET;
    moveView();
    finishShot(firstCamera);
    return 0;
}

int cBxCamera::blendValues(const char* from, const char* to, int longWayRound, float amount)
{
    CamCamera first(from);
    CamCamera second(to);
    CamCamera blend("replay cam");
    tCamData* firstData = first.getPosition();
    tCamData* secondData = second.getPosition();
    tCamData* data = blend.getPosition();
    tCamLook* look = blend.getLook();

    data->OwnValues = firstData->OwnValues;
    look->OwnValues = first.getLook()->OwnValues;

    float turn = angleDifference(secondData->OwnValues.Yaw, firstData->OwnValues.Yaw);
    if (longWayRound) {
        if (turn < 0.0f) {
            turn += 2.0f * EA::Math::kPi;
        } else {
            turn += -2.0f * EA::Math::kPi;
        }
    }
    turn = firstData->OwnValues.Yaw + turn * amount;
    data->OwnValues.Yaw = turn;
    float angle = firstData->OwnValues.Pitch;
    data->OwnValues.Pitch = angle + angleDifference(secondData->OwnValues.Pitch, angle) * amount;
    data->OwnValues.Distance =
        firstData->OwnValues.Distance +
        (secondData->OwnValues.Distance - firstData->OwnValues.Distance) * amount;

    tCamShot shot;
    data->placeShot(&WantedShot, ViewTargets, Restart, 0);
    look->aimShot(&WantedShot, ViewTargets, Restart, &SinceLanding, LeansFully, 0, 0.0f);
    shot = WantedShot;
    second.getLook()->aimShot(&shot, ViewTargets, Restart, &SinceLanding, LeansFully, 0, 0.0f);
    WantedShot.Yaw += angleDifference(shot.Yaw, WantedShot.Yaw) * amount;
    WantedShot.Pitch += angleDifference(shot.Pitch, WantedShot.Pitch) * amount;
    WantedShot.Roll += angleDifference(shot.Roll, WantedShot.Roll) * amount;
    WantedShot.FieldOfView += (shot.FieldOfView - WantedShot.FieldOfView) * amount;
    moveView();
    finishShot(first);
    if (amount >= 1.0f) {
        HasBlended = 1;
        return 1;
    }
    return 0;
}

int cBxCamera::blendTimed(const char* from, const char* to, float start, float time, float end, int type,
                             int blendsValues, int longWayRound)
{
    if (time < start) {
        time = start;
    } else if (end < time) {
        time = end;
    }
    float amount = (time - start) / (end - start);
    if (0.0f < amount && amount < 1.0f) {
        switch (type) {
        case kCamEase_None:
            break;
        case kCamEase_In:
            amount = hermite(0.0f, 1.0f, 0.0f, 1.0f, amount);
            break;
        case kCamEase_InOut:
            amount = hermite(0.0f, 1.0f, 0.0f, 0.0f, amount);
            break;
        case kCamEase_Out:
            amount = hermite(0.0f, 1.0f, 1.0f, 0.0f, amount);
            break;
        }
    }
    if (1.0f < amount) {
        amount = 1.0f;
    }
    int result;
    if (blendsValues) {
        result = blendValues(from, to, longWayRound, amount);
    } else {
        result = blendCameras(from, to, amount);
    }
    if (amount >= 1.0f) {
        strcpy(Name, to);
    }
    return result;
}

void cBxCamera::startPath(const char* name, float speed, int easeMode)
{
    IsOnPath = 1;
    CamPath path(name);
    Path = path;
    CamPath& current = Path;
    current.start(Targets);
    current.Speed = speed;
    current.EaseMode = easeMode;
}

void cBxCamera::stopPath()
{
    if (IsOnPath == 1) {
        restartView();
    }
    IsOnPath = 0;
}

void cBxCamera::updatePath()
{
    if (IsOnPath == 1) {
        bool ended = false;
        Restart = 1;
        WantedShot = Path.update(Targets, &ended);
        moveView();
        updateFade();
        if (ended) {
            stopPath();
        }
    }
}

void cBxCamera::startScript(const char* name, int enabled)
{
    if (enabled) {
        stopPath();
        StillFrames = 0;
        WipeoutAmount = 0.0f;
        KeepsCamera = false;
        HasUnusedValue = false;
        WaitsForNarrator = false;
        IsScripted = 1;
        setScript(name);
        NumCallers = 0;
    }
}

int cBxCamera::isScriptPlaying()
{
    if (IsScripted == 1 && IsWaiting == 1 && IsHolding == 1) {
        return 0;
    }
    return IsScripted;
}

void cBxCamera::setScript(const char* name)
{
    Script.Time = 0.0f;
    strcpy(Script.Name, name);
    Script.Index = 0;
}

void cBxCamera::stopScript(int stopsNarrator)
{
    if (IsScripted == 1) {
        if (strcmp(Name, "chase near") || Mode != kCameraMode_ChaseNear) {
            restartView();
        }
    }
    stopPath();
    IgnoresRegions = false;
    IsScripted = 0;
    KeepsCamera = false;
    IsWaiting = 0;
    HasUnusedValue = false;
    WaitsForNarrator = false;
}

// Moves the camera's script on by a frame and does what its cues say. A script that has ended goes back to the one that
// called it.
void cBxCamera::updateScript()
{
    float time = Script.Time;
    int& index = Script.Index;
    tCamProgress& current = Script;
    IsWaiting = 0;
    if (IsScripted != 1 || IsOnPath) {
        return;
    }
    if (++Depth > 64) { // ONLINE: scripts that call each other without an end
        stopScript(1);
        return;
    }
    current.Time = time + TICK_DT;
    CamDirector director(Script.Name);
    if (!director.Data) {
        stopScript(1);
        return;
    }
    // Carries out the cues up to now.
    bool moved = false; // on to another cue in this frame
    while (index < director.Data->Count /* ONLINE */ && director.Data->Cues[index].Start < current.Time) {
        int done = 0;
        if (WaitsForNarrator) {
            done = 1; // ONLINE: nobody narrates
            WaitsForNarrator = false;
        }
        if (!done) {
            switch (director.Data->Cues[index].Type) {
            case kCue_Camera:
                if (moved || (index == 0 && time == 0.0f)) {
                    if (strcmp(Name, director.Data->Cues[index].Name) != 0) {
                        restartView();
                    }
                }
                useCamera(director.Data->Cues[index].Name);
                break;
            case kCue_Blend:
            case kCue_Blend2:
                done = blendTimed(Name, director.Data->Cues[index].Name, director.Data->Cues[index].Start,
                    current.Time, director.Data->Cues[index].End, director.Data->Cues[index].EaseMode, 0, 0);
                break;
            case kCue_BlendValues:
                done = blendTimed(Name, director.Data->Cues[index].Name, director.Data->Cues[index].Start,
                    current.Time, director.Data->Cues[index].End, director.Data->Cues[index].EaseMode, 1, 0);
                break;
            case kCue_BlendValuesLongWay:
                done = blendTimed(Name, director.Data->Cues[index].Name, director.Data->Cues[index].Start,
                    current.Time, director.Data->Cues[index].End, director.Data->Cues[index].EaseMode, 1, 1);
                break;
            case kCue_Path:
                if (moved || (index == 0 && time == 0.0f)) {
                    startPath(director.Data->Cues[index].Name, director.Data->Cues[index].Speed,
                        director.Data->Cues[index].EaseMode);
                    return;
                }
                break;
            case kCue_ChaseNear:
                setMode(kCameraMode_ChaseNear);
                break;
            case kCue_ChaseFar:
                setMode(kCameraMode_ChaseFar);
                break;
            case kCue_RandomScript:
                if ((tickFrame60() || director.Data->Cues[index].End <= current.Time) && // PORT: a chance each 60th of a second
                    BXrand() % 100 < fabsf(director.Data->Cues[index].Chance)) {
                    setScript(director.Data->Cues[index].Name);
                    updateScript();
                    return;
                }
                break;
            case kCue_CallScript:
                if (NumCallers < 16) {
                    Callers[NumCallers++] = Script;
                    setScript(director.Data->Cues[index].Name);
                    updateScript();
                    return;
                }
                stopScript(1);
                return;
            case kCue_Hold:
                IsWaiting = 1;
                IsHolding = 1;
                useCamera(Name);
                return;
            case kCue_KeepCamera:
                KeepsCamera = true;
                break;
            case kCue_ReleaseCamera:
                KeepsCamera = false;
                break;
            case kCue_Restart:
                restartView();
                break;
            case kCue_UseCamera:
                if (!KeepsCamera) {
                    useCamera(Name);
                }
                break;
            case kCue_LeanFully:
                LeansFully = true;
                break;
            case kCue_LeanNormally:
                LeansFully = false;
                break;
            case kCue_Stop:
                IsScripted = 0;
                stopScript(1);
                return;
            case kCue_IgnoreRegions:
                IgnoresRegions = true;
                break;
            case kCue_StopAfterFinish:
                if (Targets[0].Boarder && !Targets[0].Boarder->LapsLeft) {
                    stopScript(1);
                    return;
                }
                break;
            case kCue_UnusedValue:
                UnusedValue = director.Data->Cues[index].Chance;
                HasUnusedValue = true;
                break;
            case kCue_Fade:
                cRace::Now->Cameras.FadeRunning = true;
                cRace::Now->Cameras.FadeTime = 0.0f;
                break;
            case kCue_WaitForNarrator:
                WaitsForNarrator = true;
                break;
            // These do nothing.
            default: // ONLINE: nor do those about scenes, the narrator, other sounds and the pause
            case 0x10:
            case 0x13:
            case 0x14:
            case 0x15:
            case 0x1A:
            case 0x1D:
            case 0x23:
            case 0x24:
            case 0x2C:
                break;
            }
        }
        if (director.Data->Cues[index].End <= current.Time) {
            done = 1;
        }
        if (!done) {
            break;
        }
        if (StillFrames == MAX_STILL_FRAMES) {
            StillFrames = 0;
        }
        moved = true;
        if (index < director.Data->Count - 1) {
            index++;
        } else {
            // The script has ended: back to the one that called it, behind the call.
            for (;;) {
                if (NumCallers == 0) {
                    stopScript(0);
                    return;
                }
                Script = Callers[NumCallers - 1];
                NumCallers--;
                CamDirector caller(Script.Name);
                int last = index++;
                if (last < caller.Data->Count - 1) {
                    updateScript();
                    return;
                }
            }
        }
    }
}

// Descriptive name: whether the rider has finished (FinishTime is -1 until then).
static inline bool hasFinished(cBoarder* boarder)
{
    return boarder->FinishTime >= 0;
}

void cBxCamera::update()
{
    int i = 0;
    updateTargets();
    if (HasTargets == 1 && !IgnoresRegions) {
        // The regions of the three files: the first one that the target has entered or left, or is in, starts its script.
        int inReplay = IsReplay; // ONLINE
        while (i < 3) {
            void** file;
            if (i == 0) {
                file = &(cRace::Now->Cameras.Track);
            } else if (i == 1) {
                file = &(cRace::Now->Cameras.Common);
            } else {
                file = &(cRace::Now->Cameras.Scripts);
            }
            i++;
            tCamRegionData* data = static_cast<tCamRegionData*>(getFirstRecord(file, kCamFile_Region));
            while (data) {
                CamRegion region(data);
                if ((!inReplay && region.isForRiding() == true) ||
                    (inReplay == 1 && Mode == kCameraMode_Demo && region.isForDemo() == true)) {
                    int skip = 0;
                    cBoarder* boarder = Targets[region.Data->Target].Boarder;
                    if (boarder) {
                        if (region.isAfterFinish() == true && !hasFinished(boarder)) {
                            skip = 1;
                        }
                        if (region.Data->NeedsLapsLeft && !boarder->LapsLeft) {
                            skip = 1;
                        }
                        if (region.Data->NeedsTrick && !boarder->isHoldingTrick()) {
                            skip = 1;
                        }
                    }
                    if (!skip) {
                        if (region.Data->HasEnterScript && region.check(Targets, LastTargets, kCamRegion_Entered)) {
                            startScript(region.Data->EnterScript, 1);
                            break;
                        }
                        if (region.Data->HasLeaveScript && region.check(Targets, LastTargets, kCamRegion_Left)) {
                            startScript(region.Data->LeaveScript, 1);
                            break;
                        }
                        if (region.Data->HasInsideScript && !isScriptPlaying() &&
                            region.check(Targets, LastTargets, kCamRegion_Inside)) {
                            if (!IsScripted || strcmp(region.Data->InsideScript, Script.Name)) {
                                startScript(region.Data->InsideScript, 1);
                            }
                            break;
                        }
                    }
                }
                data = static_cast<tCamRegionData*>(getNextRecord(file, data, kCamFile_Region));
            }
        }
    }

    SinceLanding += TICK_DT;
    int running = IsScripted;
    HasMoved = 0;
    Depth = 0; // ONLINE
    updateScript();
    updatePath();
    if (running && HasMoved) {
        return;
    }

    // The further the wipeout goes on, the higher this rises; afterwards it goes back more slowly.
    int mode = Mode;
    if (mode != kCameraMode_Reverse && Targets[0].Boarder &&
        Targets[0].Boarder->ControlState != CS_GetupFromSit) {
        if (!IsBlocked && (Targets[0].Boarder->getMotionState() == MS_Wipeout ||
                           Targets[0].Boarder->getMotionState() == MS_WipeoutRecover)) {
            WipeoutAmount += tickStep(1.75f / 60.0f);
            if (WipeoutAmount > MAX_WIPEOUT_AMOUNT) {
                WipeoutAmount = MAX_WIPEOUT_AMOUNT;
            }
        } else if (WipeoutAmount > 0.0f) {
            WipeoutAmount -= tickStep(0.003f);
            if (WipeoutAmount < 0.0f) {
                WipeoutAmount = 0.0f;
            }
        }
    }
    if (Targets[0].Boarder->getMotionState() != MS_Wipeout && Targets[0].Boarder->getMotionState() != MS_WipeoutRecover) {
        IsBlocked = 0;
    }

    // The camera of the mode the player has chosen.
    const char* name = "replay cam";
    for (int i = 0; kCameraModeNames[i].Mode != kCameraMode_End; i++) {
        if (kCameraModeNames[i].Mode == mode) {
            name = kCameraModeNames[i].Name;
        }
    }
    switch (mode) {
    case kCameraMode_Reverse:
    case kCameraMode_Board:
    case kCameraMode_ChaseEyes:
    case kCameraMode_ChaseNear:
    case kCameraMode_ChaseFar:
    case kCameraMode_ChaseOverHead:
        useCameraIfFree(name);
        break;
    case kCameraMode_Manual:
        useCameraIfFree("replay cam");
        break;
    case kCameraMode_Demo:
    case 9: // its name is not known
    default:
        useCameraIfFree("chase far");
        break;
    }
}

void cBxCamera::changeMode(int back)
{
    if (!IsScripted && Mode != kCameraMode_Reverse) {
        if (back) {
            Mode--;
            if (Mode == kCameraMode_ChaseEyes) {
                Mode--;
            }
            if (Mode < kCameraMode_Board) {
                Mode = kCameraMode_ChaseOverHead;
            }
        } else {
            Mode++;
            if (Mode == kCameraMode_ChaseEyes) {
                Mode++;
            }
            if (Mode > kCameraMode_ChaseOverHead) {
                Mode = kCameraMode_Board;
            }
        }
        Restart = 1;
    }
}

void cBxCamera::setMode(int mode)
{
    if (mode != Mode) {
        Restart = 1;
        RestartTwice = 1;
    }
    Mode = mode;
}

void cBxCamera::setEyesView(int on)
{
    if (!IsScripted) {
        if (on == 1 && Mode != kCameraMode_ChaseEyes) {
            PreviousMode = Mode;
            WipeoutAmount = 0.0f;
            setMode(kCameraMode_ChaseEyes);
        } else if (on == 0 && Mode == kCameraMode_ChaseEyes) {
            setMode(PreviousMode);
        }
    }
}

void cBxCamera::startShake(float time, float strength)
{
    CamCamera camera(Name);
    camera.getPosition()->setShake(time, strength * camera.getPosition()->OwnValues.Distance);
}

// Descriptive name: takes a position from the frame of the start area's model or the finish area's to the course's, and
// gives the direction the model faces. Whether there is such a model.
// ONLINE: the course says where they are.
int stageAreaToWorld(int area, t4Vector* position, float* angle)
{
    t4Matrix matrix;
    if (area != kCamStageArea_None && gCourseData.findStageArea(area, matrix)) {
        position->Vector.W = 1.0f;
        *position = matrix * *position;
        t4Vector direction = matrix * t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
        *angle = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
        return 1;
    }
    return 0;
}
} // namespace ssx::online::tricky::ride
