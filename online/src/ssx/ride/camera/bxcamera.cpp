// Copied from SSX (2000)'s decomp (camera/bxcamera.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderanim.h"
#include "ai/boarder.h"
#include "camera/camera.h"
#include "camera/camdirector.h"
#include "camera/camregion.h"
#include "math/eamath.h"
#include "math/matrix3.h"
#include "main/gametable.h"
#include "path/pathsys.h"
#include <string.h>
#include "camera/bxcamera.h"
#include "camera/camdata.h"
#include "camera/camfile.h"
#include "camera/campath.h"
#include "math/quat.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// The camera director: cBxCamera, which picks between CamCamera, CamScene, CamAnimation and CamRegion (SSX
// Tricky's _Unknown/tu_001731F8 and tu_00175450). Evidence: strings, calls, the opcode pairing.

static inline t3Vector divided(const t3Vector& v, float by)
{
    return t3Vector(v.Vector.X / by, v.Vector.Y / by, v.Vector.Z / by);
}

// The unit vector, or the vector itself when its length is 0 (SSX Tricky's operator!).
static inline t3vect operator!(const t3vect& v)
{
    float length = ~v;
    if (length != 0.0f) {
        return v / length;
    }
    return v;
}

// Two tests of one member stay two comparisons when each goes through an inline getter.
static inline eMotionState getMotionState(const cBoarder* rider) { return rider->MotionState; }
static inline const t4Vector& riderVelocity(const cBoarder* boarder)
{
    return boarder->Velocity;
}

static inline t3Vector scaled(const t3vect& v, float scale)
{
    return t3Vector(v.Vector.X * scale, v.Vector.Y * scale, v.Vector.Z * scale);
}
// The first three components as they lie: retail reads them through the address of the vector.
static inline int getControlState(const cBoarder* rider) { return rider->ControlState; }
static inline const t3Vector& toThree(const t4Vector& v)
{
    return reinterpret_cast<const t3Vector&>(v);
}
static inline t4Vector riderPosition(const cBoarder* rider)
{
    const float* f = ps2_ptr_cast<const float*>(&rider->RiderMatrix);
    return t4Vector(f[12], f[13], f[14], f[15]);
}
// Follows the rider: his position and speed, and the direction he goes in, smoothed
// unless restart is set.
void tCamTarget::followRider(int restart)
{
    if (Boarder) {
        if ((Direction.Vector.X == 0.0f && Direction.Vector.Y == 0.0f)
            || ~static_cast<const t3vect&>(Direction) < 0.5f) {
            restart = 1;
        }
        if (getControlState(Boarder) != CS_GetupFromSit && getMotionState(Boarder) == MS_Wipeout) {
            if (!restart) {
                Direction = scaled(!static_cast<const t3vect&>(Direction), tickKeep(0.99f)) * ~riderVelocity(Boarder)
                            + toThree(riderVelocity(Boarder) * tickPart(0.01f));
            } else {
                Direction = reinterpret_cast<const t3Vector&>(riderVelocity(Boarder));
            }
        } else if (getControlState(Boarder) != CS_GetupFromSit && getMotionState(Boarder) == MS_WipeoutRecover) {
            if (!restart) {
                Direction = scaled(!static_cast<const t3vect&>(Direction), tickKeep(0.95f)) * ~riderVelocity(Boarder)
                            + toThree(riderVelocity(Boarder) * tickPart(0.05f));
            } else {
                Direction = reinterpret_cast<const t3Vector&>(riderVelocity(Boarder));
            }
        } else {
            Heading = Boarder->Heading;
            if (~riderVelocity(Boarder) > 10.0f) {
                if (!restart) {
                    // Turns a tenth of the way to the velocity, in pitch and then in heading.
                    float heading = EA::Math::fATan2(Direction.Vector.X, Direction.Vector.Y);
                    float pitch = EA::Math::fATan2(
                        Direction.Vector.Z, EA::Math::fSqrt(Direction.Vector.X * Direction.Vector.X
                                                            + Direction.Vector.Y * Direction.Vector.Y));
                    t3Vector unit = toThree(!riderVelocity(Boarder));
                    float wayHeading = EA::Math::fATan2(unit.Vector.X, unit.Vector.Y);
                    float wayPitch = EA::Math::fATan2(
                        unit.Vector.Z,
                        EA::Math::fSqrt(unit.Vector.X * unit.Vector.X + unit.Vector.Y * unit.Vector.Y));
                    float newHeading = heading + angleFromCentre(wayHeading, heading) / tickDivisor(10.0f);
                    float newPitch = pitch + angleFromCentre(wayPitch, pitch) / tickDivisor(10.0f);
                    t3Matrix turn;
                    turn.setIdentity();
                    turn.rotate(t3Vector(0.0f, 0.0f, 1.0f) % Direction, newPitch - pitch);
                    Direction = turn * Direction;
                    turn.setIdentity();
                    turn.rotate(t3Vector(0.0f, 0.0f, 1.0f), newHeading - heading);
                    Direction = turn * Direction;
                } else {
                    Direction = reinterpret_cast<const t3Vector&>(riderVelocity(Boarder));
                }
            } else {
                Direction = reinterpret_cast<const t3Vector&>(Boarder->Forward);
            }
        }
        t4Vector position = riderPosition(Boarder);
        Position = position;
    }
    Direction = !static_cast<const t3vect&>(Direction);
}

cBxCamera::cBxCamera()
{
    gHoldFrames = 0;
    gFadeRunning = 0;
    gFadeTime = 0.0f;
    gUnusedFadeValue = 0.0f;
    reset();
}

// Puts the view at the start of the course's first event path.
void cBxCamera::setAtStart()
{
    Shot.Position = t4Vector(gPaths.getMainPath()->Start, 1.0f);
}

// Resets the camera.
void cBxCamera::reset()
{
    setMode(kCamMode_ChaseNear);
    WipeoutAmount = 0.0f;
    Restart = 1;
    RestartTwice = 1;
    PreviousMode = kCamMode_ChaseNear;
    StillFrames = 0;
    HasTargets = 0;
    IgnoresRegions = 0;
    IsScripted = kFalse;
    KeepsCamera = 0;
    IsWaiting = 0;
    IsOnPath = 0;
    HasUnusedValue = 0;
    IsBlocked = 0;
    NumCallers = 0;
    LeansFully = 0;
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
    for (int i = 0; i < kLastShots; i++) {
        LastWantedShots[i] = Shot;
    }
}

// Where a camera's shot is.
char* getSharedShot(char* camera)
{
    ASSERT(camera);
    return ps2_ptr_cast<char*>(&ps2_ptr_cast<cBxCamera*>(camera)->Shot);
}

const tCamShot* cBxCamera::getShot()
{
    return &Shot;
}

// Makes the rider the camera's first target and the others the targets after it.
void setCameraRider(cBxCamera* camera, cBoarder* rider)
{
    camera->Targets[0].Boarder = rider;
    int count = 0;
    for (int i = 0; i < gApplication.getGame()->AI->getNumRiders(); i++) {
        if (gApplication.getGame()->getRider(i) != camera->Targets[0].Boarder) {
            if (count + 1 < kCamTarget_LandPosition) { // ONLINE: there can be more of them than the game has
                camera->Targets[count + 1].Boarder = gApplication.getGame()->getRider(i);
                count++;
            }
        }
    }
}

// The index of a target's rider.
int cBxCamera::getTargetRider(int target)
{
    const tCamTarget& entry = Targets[target]; // looked up once, before the search: the match needs it
    for (int i = 0; i < gApplication.getGame()->AI->getNumRiders(); i++) {
        if (entry.Boarder == gApplication.getGame()->getRider(i)) {
            return i;
        }
    }
    return 0;
}

cBoarder* cBxCamera::getRider()
{
    return Targets[0].Boarder;
}

// Keeps the targets of the last frame and brings them up to date.
void cBxCamera::updateTargets()
{
    int i;
    for (i = 0; i < kNumCamTargets; i++) {
        LastTargets[i] = Targets[i];
    }
    HasTargets = 1;
    for (i = 0; i < gApplication.getGame()->AI->getNumRiders() && i < kCamTarget_LandPosition; i++) { // ONLINE: as in setCameraRider
        Targets[i].followRider(Restart);
    }
    if (Targets[0].Boarder) {
        Targets[8].Boarder = Targets[0].Boarder;
        Targets[8].Position = Targets[0].Boarder->AirPredictor.getGuessLandPosition();
    }
    if (StillFrames < 2) {
        for (i = 0; i < kNumCamTargets; i++) {
            ViewTargets[i] = Targets[i];
        }
    }
}

// The angle from centre to angle, between -pi and pi.
float angleFromCentre(float angle, float centre)
{
    float turn = angle - centre;
    while (turn > 3.1415927f) {
        turn -= 6.2831855f;
    }
    while (turn < -3.1415927f) {
        turn += 6.2831855f;
    }
    return turn;
}

// Moves the view (Shot) towards where the camera wants it (WantedShot), or puts it there, and keeps the views
// of the last 16 frames.
void cBxCamera::moveView()
{
    int i;
    t3Vector target = WantedShot.Position;
    Shot.Unknown34 = kCamFalse;
    if (!Restart && !WantedShot.Restart) {
        if (WantedShot.HasPositionSmoothing && WantedShot.PositionSmoothing > 0) {
            int shots = tickFrames(WantedShot.PositionSmoothing); // PORT: the last shots, in 60ths of a second
            if (shots > kLastShots) {
                shots = kLastShots;
            }
            for (i = 0; i < shots; i++) {
                target += LastWantedShots[i].Position;
            }
            target *= 1.0f / (shots + 1);
        }
        float divisor = 1.0f;
        float frames = WantedShot.TurnFrames;
        if (frames < 50.0f && WipeoutAmount > 0.0f) {
            frames = WipeoutAmount * 20.0f + 10.0f;
        }
        if (WantedShot.HasPositionDivisor && WantedShot.PositionDivisor != 0.0f) {
            divisor = WantedShot.PositionDivisor;
        }
        frames = tickDivisor(frames);
        divisor = tickDivisor(divisor);
        Shot.Position += divided(target - Shot.Position, divisor);
        if (WantedShot.HasTargetDirection) {
            if (WipeoutAmount > 0.0f) {
                pushOffGround(&Shot.Position, WantedShot.TargetDirection, 50.0f);
            }
            if (angleFromCentre(WantedShot.Yaw, WantedShot.PlaceYaw) < 0.0f) {
                WantedShot.Yaw = angleFromCentre(WantedShot.Yaw + 3.1415927f, 0.0f);
                WantedShot.Pitch = angleFromCentre(3.1415927f, WantedShot.Pitch);
            }
        }
        Shot.Yaw += angleFromCentre(WantedShot.Yaw, Shot.Yaw) / frames;
        Shot.Pitch += angleFromCentre(WantedShot.Pitch, Shot.Pitch) / frames;
        Shot.Roll += angleFromCentre(WantedShot.Roll, Shot.Roll) / tickDivisor(25.0f);
        Shot.FieldOfView += (WantedShot.FieldOfView - Shot.FieldOfView) / frames;
    } else {
        WantedShot.Restart = kCamFalse;
        if (WantedShot.HasTargetDirection) {
            if (angleFromCentre(WantedShot.Yaw, WantedShot.PlaceYaw) < 0.0f) {
                WantedShot.Yaw = angleFromCentre(WantedShot.Yaw + 3.1415927f, 0.0f);
                WantedShot.Pitch = angleFromCentre(3.1415927f, WantedShot.Pitch);
            }
        }
        Shot = WantedShot;
        if (WantedShot.HasTargetDirection && WipeoutAmount > 0.0f) {
            pushOffGround(&Shot.Position, WantedShot.TargetDirection, 50.0f);
        }
        for (i = 0; i < kLastShots; i++) {
            LastWantedShots[i] = WantedShot;
        }
        SinceLanding = 500.0f;
    }
    if (!RestartTwice) {
        Restart = 0;
    }
    RestartTwice = 0;
    for (i = kLastShots - 2; i >= 0; i--) {
        LastWantedShots[i + 1] = LastWantedShots[i];
    }
    LastWantedShots[0] = WantedShot;
}

// Works out where a camera wants the view and moves the view.
void cBxCamera::updateShot(const char* name)
{
    CamCamera camera(name, &gpTrackCameraFile, &gpCommonCameraFile);
    if (!Restart) {
        tCamShot before = WantedShot;
        int blocked = camera.getPosition()->placeShot(&WantedShot, ViewTargets, Restart);
        WantedShot.Position = before.Position + (WantedShot.Position - before.Position) * (1.0f - WipeoutAmount);
        IsBlocked = blocked;
    } else {
        camera.getPosition()->placeShot(&WantedShot, ViewTargets, Restart);
    }
    switch (Mode) {
    case kCamMode_ChaseBoard:
    case kCamMode_ChaseEyes:
    case kCamMode_ChaseNear:
    case kCamMode_ChaseFar:
    case kCamMode_ChaseOver:
        camera.getLook()->aimShot(&WantedShot, ViewTargets, Restart, &SinceLanding, LeansFully, 1);
        break;
    default:
        camera.getLook()->aimShot(&WantedShot, ViewTargets, Restart, &SinceLanding, LeansFully, 0);
        break;
    }
    moveView();
}

// Fades from the last picture into the new one over 0.6 seconds, or holds the last picture for as many frames as
// holdPicture asked for.
void cBxCamera::updateFade()
{
    if (gFadeRunning) {
        Shot.LastPicture = hermite(0.7f, 0.0f, 1.6f, 0.0f, gFadeTime / 0.6f);
        if (Shot.LastPicture > 0.99f) {
            Shot.LastPicture = 0.99f;
        }
        gFadeTime += TICK_DT;
        if (gFadeTime >= 0.6f) {
            gFadeRunning = 0;
        }
    } else {
        Shot.LastPicture = 0.0f;
    }
    if (gHoldFrames > 0) {
        gHoldFrames -= tickFrame60();
        Shot.LastPicture = 1.0f;
    }
}

// Starts a fade from the last picture.
void startFade()
{
    gFadeTime = 0.0f;
    gFadeRunning = 1;
}

// Keeps the last picture on the screen for ten frames.
void holdPicture()
{
    gHoldFrames = 10;
}

// Takes the near plane from the camera's record and brings the fade up to date.
void cBxCamera::finishShot(CamCamera& camera)
{
    Shot.NearPlane = camera.Data->NearPlane;
    updateFade();
}

// Uses the camera of the name unless a script or a path is in charge.
void cBxCamera::useCameraIfFree(const char* name)
{
    if (!IsScripted && !IsOnPath) {
        useCamera(name);
    }
}

// Cuts to the camera of the name.
void cBxCamera::useCamera(const char* name)
{
    libc__strcpy_newlib_(Name, name);
    CamCamera camera(name, &gpTrackCameraFile, &gpCommonCameraFile);
    if (camera.Data->StandsStill) {
        StillFrames += tickFrame60();
        if (StillFrames >= 3) {
            StillFrames = 2;
        }
    } else {
        StillFrames = 0;
    }
    updateShot(name);
    finishShot(camera);
}

// Moves the view from one camera to another; amount goes from 0 to 1.
void cBxCamera::blendCameras(const char* from, const char* to, float amount)
{
    tCamShot& first = BlendFirst; // ONLINE: of this camera, not of all
    tCamShot& second = BlendSecond;
    int restart = 0;
    if (amount < 0.0001f) {
        first = WantedShot;
        second = WantedShot;
        restart = 1;
    }
    CamCamera firstCamera(from, &gpTrackCameraFile, &gpCommonCameraFile);
    firstCamera.getPosition()->placeShot(&first, ViewTargets, Restart);
    firstCamera.getLook()->aimShot(&first, ViewTargets, Restart, &SinceLanding, LeansFully, 0);
    CamCamera secondCamera(to, &gpTrackCameraFile, &gpCommonCameraFile);
    secondCamera.getPosition()->placeShot(&second, ViewTargets, restart);
    secondCamera.getLook()->aimShot(&second, ViewTargets, restart, &SinceLanding, LeansFully, 0);
    if (0.99999f < amount) {
        WantedShot = second;
    }
    WantedShot.Position = (second.Position - first.Position) * amount + first.Position;
    WantedShot.Yaw = first.Yaw + angleFromCentre(second.Yaw, first.Yaw) * amount;
    WantedShot.Pitch = first.Pitch + angleFromCentre(second.Pitch, first.Pitch) * amount;
    WantedShot.Roll = first.Roll + angleFromCentre(second.Roll, first.Roll) * amount;
    WantedShot.FieldOfView = first.FieldOfView + (second.FieldOfView - first.FieldOfView) * amount;
    WantedShot.HasTargetDirection = kCamFalse;
    moveView();
    finishShot(firstCamera);
}

// Moves the pole of one camera to that of another: its two angles, its length and what the camera looks at. far turns
// it the long way round. The record of the "replay cam" holds the mixed values.
void cBxCamera::blendValues(const char* from, const char* to, float amount, int far)
{
    CamCamera first(from, &gpTrackCameraFile, &gpCommonCameraFile);
    CamCamera second(to, &gpTrackCameraFile, &gpCommonCameraFile);
    CamCamera blend("replay cam", &gpTrackCameraFile, &gpCommonCameraFile);
    tCamData* firstData = first.getPosition();
    tCamData* secondData = second.getPosition();
    tCamData* data = blend.getPosition();
    tCamLook* look = blend.getLook();

    data->OwnValues = firstData->OwnValues;
    look->OwnValues = first.getLook()->OwnValues;

    float turn = angleFromCentre(secondData->OwnValues.Yaw, firstData->OwnValues.Yaw);
    if (far) {
        if (turn < 0.0f) {
            turn += 6.2831855f;
        } else {
            turn += -6.2831855f;
        }
    }
    turn = firstData->OwnValues.Yaw + turn * amount;
    data->OwnValues.Yaw = turn;
    float angle = firstData->OwnValues.Pitch;
    data->OwnValues.Pitch = angle + angleFromCentre(secondData->OwnValues.Pitch, angle) * amount;
    data->OwnValues.Distance =
        firstData->OwnValues.Distance +
        (secondData->OwnValues.Distance - firstData->OwnValues.Distance) * amount;

    tCamShot shot;
    data->placeShot(&WantedShot, ViewTargets, Restart);
    look->aimShot(&WantedShot, ViewTargets, Restart, &SinceLanding, LeansFully, 0);
    shot = WantedShot;
    second.getLook()->aimShot(&shot, ViewTargets, Restart, &SinceLanding, LeansFully, 0);
    WantedShot.Yaw += angleFromCentre(shot.Yaw, WantedShot.Yaw) * amount;
    WantedShot.Pitch += angleFromCentre(shot.Pitch, WantedShot.Pitch) * amount;
    WantedShot.Roll += angleFromCentre(shot.Roll, WantedShot.Roll) * amount;
    WantedShot.FieldOfView += (shot.FieldOfView - WantedShot.FieldOfView) * amount;
    moveView();
    finishShot(first);
}

// Plays a blend from one camera to another between two times of the script.
void cBxCamera::blendTimed(const char* from, const char* to, float start, float time, float end, int ease,
                           int onPole, int far)
{
    if (time < start) {
        time = start;
    } else if (end < time) {
        time = end;
    }
    float amount = (time - start) / (end - start);
    switch (ease) {
    case kCamEase_Linear:
        break;
    case kCamEase_Accel:
        amount = hermite(0.0f, 1.0f, 0.0f, 1.0f, amount);
        break;
    case kCamEase_AccelDecel:
        amount = hermite(0.0f, 1.0f, 0.0f, 0.0f, amount);
        break;
    case kCamEase_Decel:
        amount = hermite(0.0f, 1.0f, 1.0f, 0.0f, amount);
        break;
    }
    if (1.0f < amount) {
        amount = 1.0f;
    }
    if (onPole) {
        blendValues(from, to, amount, far);
    } else {
        blendCameras(from, to, amount);
    }
    if (end <= time) {
        libc__strcpy_newlib_(Name, to);
    }
}

// Follows the camera path of the name.
void cBxCamera::startPath(const char* name, float speed, int ease)
{
    IsOnPath = 1;
    CamPath path(name, &gpTrackCameraFile, &gpCommonCameraFile);
    CamPath* state = &(Path = path);
    state->start(Targets);
    state->Speed = speed;
    state->EaseMode = ease;
}

// Leaves the camera path.
void cBxCamera::stopPath()
{
    if (IsOnPath == 1) {
        restartView(this);
    }
    IsOnPath = 0;
}

// A frame of the camera path.
void cBxCamera::updatePath()
{
    if (IsOnPath == 1) {
        Restart = 1;
        int ended = 0;
        WantedShot = Path.update(Targets, &ended);
        moveView();
        updateFade();
        if (ended) {
            stopPath();
        }
    }
}

// Starts the camera script of the name.
void cBxCamera::startScript(const char* name)
{
    stopPath();
    StillFrames = 0;
    WipeoutAmount = 0.0f;
    KeepsCamera = 0;
    HasUnusedValue = 0;
    IsScripted = kTrue;
    setScript(name);
    NumCallers = 0;
}

// Whether a camera script is in charge; one that only waits does not count.
int isScriptPlaying(cBxCamera* camera)
{
    if (camera->IsScripted == 1 && camera->IsWaiting == 1 && camera->IsHolding == 1) {
        return 0;
    }
    return camera->IsScripted;
}

// ONLINE: the camera of the start may wait for the rider to leave the region they start in. On Untracked that is around the
// first two places in the helicopter, and whoever starts at another one never leaves it: they have left as they start.
// Gives the script that is for leaving it, or null while there is nothing to make up for.
static const char* scriptOfLeavingStart(const cBxCamera& camera, tCamTarget* targets)
{
    constexpr float kNear = 2000.0f; // cm, about the helicopter's length
    if (libc__strcmp(camera.Script.Name, "RaceStarted")) {
        return 0;
    }
    const char* script = 0;
    for (void* record = getFirstRecord(&gpTrackCameraFile, kCamRecord_Region); record;
         record = getNextRecord(&gpTrackCameraFile, record, kCamRecord_Region)) {
        CamRegion region(ps2_ptr_cast<tCamRegionData*>(record));
        const tCamRegionData& data = *region.Data;
        if (data.GameplayOnOff != 1 || !data.ExitOnOff) {
            continue;
        }
        if (region.isTargetInside(targets)) {
            return 0; // they are still to leave it
        }
        t3Vector middle;
        middle.Vector.X = data.Place.OwnValues.X;
        middle.Vector.Y = data.Place.OwnValues.Y;
        middle.Vector.Z = data.Place.OwnValues.Z;
        if (~(middle - targets[data.Target].Position) < kNear) {
            script = data.ExitScript;
        }
    }
    return script;
}

// Goes to the beginning of the script of the name.
void cBxCamera::setScript(const char* name)
{
    Script.Time = 0.0f;
    libc__strcpy_newlib_(Script.Name, name);
    Script.Index = 0;
}

// Ends the camera script.
void stopScript(cBxCamera* camera)
{
    if (camera->IsScripted == 1) {
        if (libc__strcmp(camera->Name, "chase near") || camera->Mode != kCamMode_ChaseNear) {
            restartView(camera);
        }
    }
    camera->stopPath();
    camera->IgnoresRegions = 0;
    camera->IsScripted = kFalse;
    camera->KeepsCamera = 0;
    camera->IsWaiting = 0;
    camera->HasUnusedValue = 0;
}

// Moves the camera's script on by a frame and does what its cues say. A script that has ended goes back to the one
// that called it.
void cBxCamera::updateScript()
{
    int& index = Script.Index;
    float& now = Script.Time;
    float time = now;
    IsWaiting = 0;
    if (IsScripted != 1 || IsOnPath) {
        return;
    }
    if (++Depth > 64) { // ONLINE: scripts that call each other without an end
        stopScript(this);
        return;
    }
    now = time + TICK_DT;
    CamDirector director(Script.Name, &gpTrackCameraFile, &gpCommonCameraFile);
    bool moved = false;
    while (index < director.Data->Count /* ONLINE */ && director.Data->Cues[index].Start < now) {
        switch (director.Data->Cues[index].Type) {
        case kCamCue_Cut:
            if (moved || (index == 0 && time == 0.0f)) {
                if (libc__strcmp(Name, director.Data->Cues[index].Name)) {
                    restartView(this);
                }
            }
            useCamera(director.Data->Cues[index].Name);
            break;
        case kCamCue_Blend:
            blendTimed(Name, director.Data->Cues[index].Name, director.Data->Cues[index].Start, now,
                          director.Data->Cues[index].End, director.Data->Cues[index].EaseMode, 0, 0);
            break;
        case kCamCue_PoleBlendNear:
            blendTimed(Name, director.Data->Cues[index].Name, director.Data->Cues[index].Start, now,
                          director.Data->Cues[index].End, director.Data->Cues[index].EaseMode, 1, 0);
            break;
        case kCamCue_PoleBlendFar:
            blendTimed(Name, director.Data->Cues[index].Name, director.Data->Cues[index].Start, now,
                          director.Data->Cues[index].End, director.Data->Cues[index].EaseMode, 1, 1);
            break;
        case kCamCue_Path:
            if (moved || (index == 0 && time == 0.0f)) {
                startPath(director.Data->Cues[index].Name, director.Data->Cues[index].Speed,
                              director.Data->Cues[index].EaseMode);
                return;
            }
            break;
        case kCamCue_ChaseNear:
            setMode(kCamMode_ChaseNear);
            break;
        case kCamCue_ChaseFar:
            setMode(kCamMode_ChaseFar);
            break;
        case kCamCue_Goto:
                if ((tickFrame60() || director.Data->Cues[index].End <= now) && // PORT: a chance each 60th of a second
                    BXrand() % 100 < fabsf(director.Data->Cues[index].Chance)) {
                setScript(director.Data->Cues[index].Name);
                updateScript();
                return;
            }
            break;
        case kCamCue_Gosub:
            if (NumCallers < 16) {
                Callers[NumCallers++] = Script;
                setScript(director.Data->Cues[index].Name);
                updateScript();
                return;
            }
            stopScript(this);
            return;
        case kCamCue_Wait:
            if (const char* left = scriptOfLeavingStart(*this, Targets)) { // ONLINE
                startScript(left);
                updateScript();
                return;
            }
            IsWaiting = 1;
            IsHolding = 1;
            useCamera(Name);
            return;
        case kCamCue_LockCam:
            KeepsCamera = 1;
            break;
        case kCamCue_UnlockCam:
            KeepsCamera = 0;
            break;
        case kCamCue_Snap:
            restartView(this);
            break;
        case kCamCue_PlayScene:
            break; // ONLINE: no scenes
        case kCamCue_StopScene:
                    break;
        case kCamCue_Pause:
            if (!KeepsCamera) {
                useCamera(Name);
            }
            break;
        case kCamCue_LoopDLoopOn:
            LeansFully = 1;
            break;
        case kCamCue_LoopDLoopOff:
            LeansFully = 0;
            break;
        case kCamCue_ExitWithoutSnap:
            IsScripted = kFalse;
            stopScript(this);
            return;
        case kCamCue_DisableRegions:
            IgnoresRegions = 1;
            break;
        case kCamCue_WaitForActor1: // ONLINE: nobody plays a scene
            break;
        case kCamCue_ExitOnFinalLap:
            if (Targets[0].Boarder
                && !Targets[0].Boarder->LapsLeft) {
                stopScript(this);
                return;
            }
            break;
        case kCamCue_EndSpeech:
            gpBXAudio->EndPreraceAmbience();
            break;
        case kCamCue_BeginSpeech:
            gpBXAudio->StartPreraceAmbience();
            break;
        case kCamCue_UnusedValue:
            UnusedValue = director.Data->Cues[index].Chance;
            HasUnusedValue = 1;
            break;
        case kCamCue_Crossfade:
            gFadeRunning = 1;
            gUnusedFadeValue = 0.5f;
            gFadeTime = 0.0f;
            break;
        case 16:
        case 19:
        case 20:
        case 21:
        case 26:
        case 28:
        case 29:
            break;
        }
        if (!(director.Data->Cues[index].End < now)) {
            break;
        }
        moved = true;
        if (index < director.Data->Count - 1) {
            index++;
        } else {
            for (;;) {
                if (NumCallers == 0) {
                    stopScript(this);
                    return;
                }
                Script = Callers[NumCallers - 1];
                NumCallers--;
                CamDirector caller(Script.Name, &gpTrackCameraFile, &gpCommonCameraFile);
                int last = index++;
                if (last < caller.Data->Count - 1) {
                    updateScript();
                    return;
                }
            }
        }
    }
}

// A camera for a mode of the camera.

// Descriptive names, all of these.
static inline tCamRegionData* getRecord(const CamRegion& region) { return region.Data; }
static inline bool hasFinished(const cBoarder* boarder) { return boarder->FinishTime >= 0; }

// A frame of the camera: starts the scripts of the regions the riders are in, moves the view and, when nothing else
// runs, picks the camera of the rider's mode.
void cBxCamera::update()
{
    int i = 0;
    updateTargets();
    if (HasTargets == 1 && !IgnoresRegions) {
        int single = IsReplay;
        do {
            i++;
            void** file = i == 1 ? &gpTrackCameraFile : &gpCommonCameraFile;
            void* record = getFirstRecord(file, kCamRecord_Region);
            while (record) {
                CamRegion region(ps2_ptr_cast<tCamRegionData*>(record));
                if ((!single && getRecord(region)->GameplayOnOff == 1) || (single == 1 && Mode == kCamMode_Replay && getRecord(region)->ReplayOnOff == single)) {
                    int skip = 0;
                    cBoarder* boarder = Targets[getRecord(region)->Target].Boarder;
                    if (boarder) {
                        if (getRecord(region)->AfterFinishOnOff == 1 && !hasFinished(boarder)) {
                            skip = 1;
                        }
                        if (getRecord(region)->NotFinalLapOnOff && !boarder->LapsLeft) {
                            skip = 1;
                        }
                    }
                    if (!skip) {
                        if (getRecord(region)->EnterOnOff && region.check(Targets, LastTargets, kCamRegion_Enter)) {
                            startScript(getRecord(region)->EnterScript);
                            break;
                        }
                        if (getRecord(region)->ExitOnOff && region.check(Targets, LastTargets, kCamRegion_Exit)) {
                            startScript(getRecord(region)->ExitScript);
                            break;
                        }
                        if (getRecord(region)->InsideOnOff && !isScriptPlaying(this) && region.check(Targets, LastTargets, kCamRegion_Inside)) {
                            if (!IsScripted || libc__strcmp(getRecord(region)->InsideScript, Script.Name)) {
                                startScript(getRecord(region)->InsideScript);
                            }
                            break;
                        }
                    }
                }
                record = getNextRecord(file, record, kCamRecord_Region);
            }
        } while (i < 2);
    }

    SinceLanding += TICK_DT;
    int running = IsScripted;
    Depth = 0; // ONLINE
    updateScript();
    updatePath();
    if (running) {
        return;
    }

    int mode = Mode;
    cBoarder* rider = Targets[0].Boarder;
    if (mode != 1 && !IsReplay && rider && rider->ControlState != CS_GetupFromSit) {
        if (!IsBlocked && (getMotionState(rider) == MS_Wipeout || getMotionState(rider) == MS_WipeoutRecover)) {
            WipeoutAmount += tickStep(0.029166667f);
            if (WipeoutAmount > 0.98f) {
                WipeoutAmount = 0.98f;
            }
        } else if (WipeoutAmount > 0.0f) {
            WipeoutAmount -= tickStep(0.003f);
            if (WipeoutAmount < 0.0f) {
                WipeoutAmount = 0.0f;
            }
        }
    }
    if (getMotionState(rider) != MS_Wipeout && getMotionState(rider) != MS_WipeoutRecover) {
        IsBlocked = 0;
    }

    const char* name = "replay cam";
    if (!IsReplay) {
        for (int j = 0; kCameraModeNames[j].Mode != kNumCamModes; j++) {
            if (kCameraModeNames[j].Mode == mode) {
                name = kCameraModeNames[j].Name;
            }
        }
    }
    switch (mode) {
    case kCamMode_ChaseReverse:
    case kCamMode_ChaseBoard:
    case kCamMode_ChaseEyes:
    case kCamMode_ChaseNear:
    case kCamMode_ChaseFar:
    case kCamMode_ChaseOver:
        useCameraIfFree(name);
        break;
    case kCamMode_ManualTarget: {
        {
            const float* shot = ps2_ptr_cast<const float*>(getSharedShot(reinterpret_cast<char*>(this)));
            CamCamera camera("manual target", &gpTrackCameraFile, &gpCommonCameraFile);
            tCamData* data = camera.getPosition();
            tCamLook* look = camera.getLook();
            data->setPosition(shot[0], shot[1], shot[2]);
            look->setAngles(0.0f, 0.0f, 0.0f, shot[6]);
        }
        useCameraIfFree("manual target");
        break;
    }
    case kCamMode_ReplayStart:
        useCameraIfFree("replay cam");
        break;
    case kCamMode_Replay:
    case 9:
    default:
        useCameraIfFree("chase far");
        break;
    }
}

// Changes to the next camera mode.
void cBxCamera::changeMode()
{
    if (!IsScripted && Mode != kCamMode_ChaseReverse) {
        if (++Mode > kCamMode_ChaseOver) {
            Mode = kCamMode_ChaseBoard;
        }
        if (Mode == kCamMode_ChaseEyes) {
            Mode = kCamMode_ChaseNear;
        }
        Restart = 1;
    }
}

// Changes the camera mode; the view jumps there.
void cBxCamera::setMode(int mode)
{
    if (mode != Mode) {
        Restart = 1;
        RestartTwice = 1;
    }
    Mode = mode;
}

// Looks back from the rider while back is 1, and returns to the mode before that.
void cBxCamera::setReverseView(int back)
{
    if (!IsScripted && !IsReplay) {
        if (back == 1 && Mode != back) {
            PreviousMode = Mode;
            WipeoutAmount = 0.0f;
            setMode(kCamMode_ChaseReverse);
        } else if (!back && Mode == kCamMode_ChaseReverse) {
            setMode(PreviousMode);
        }
    }
}

// The file's own camera's destructor call and the file's static initialiser: compiler-made from the objects at the
// end of the file.

// This file's copy of an inline destructor of a camera class, whose name another address has.
// compiled as: _$_9CamRegion

// This file's copy of an inline destructor of a camera class, whose name another address has.
// compiled as: _$_11CamDirector

// Whether the script waits for something (kCamCue_Wait and kCamCue_WaitForActor1).
int cBxCamera::isWaiting()
{
    return IsWaiting;
}

// Makes the view jump to the camera in the next two frames instead of moving there, and tells the sound code of the
// cut.
void restartView(cBxCamera* camera)
{
    camera->Restart = 1;
    camera->RestartTwice = 1;
    gpBXAudio->BANKMONITOR_CameraChange();
}

int cBxCamera::getMode()
{
    return Mode;
}

cBxCamera::~cBxCamera()
{
}

// No C++: this file's copy of ~CamPath, whose name another address has, so the compiled one can't be paired with it.
// compiled as: _$_7CamPath

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
// The camera modes by name; kNumCamModes ends the list.
tCamModeName kCameraModeNames[8] = {
    { kCamMode_ChaseReverse, "chase reverse" }, { kCamMode_ChaseBoard, "chase board" }, { kCamMode_ChaseEyes, "chase eyes" }, { kCamMode_ChaseNear, "chase near" }, { kCamMode_ChaseFar, "chase far" },
    { kCamMode_ChaseOver, "chase over" }, { kCamMode_ReplayStart, "replay start" }, { kNumCamModes, "" },
};

} // namespace ssx::online::ssx1::ride
