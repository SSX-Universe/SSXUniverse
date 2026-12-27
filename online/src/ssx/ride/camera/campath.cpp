// Copied from SSX (2000)'s decomp (camera/campath.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "camera/camera.h"
#include "math/eamath.h"
#include "camera/bxcamera.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
CamPath::CamPath(const char* name, void** file, void** fallback)
{
    Data = static_cast<tCamPathData*>(find(name, file, fallback, kCamRecord_Path));
}

// A cubic between two values with a slope at each.
float hermite(float from, float to, float fromSlope, float toSlope, float amount)
{
    float square = amount * amount;
    float cube = square * amount;
    return (2.0f * cube - 3.0f * square) * from + from + (-2.0f * cube + 3.0f * square) * to +
           (cube - 2.0f * square + amount) * fromSlope + (cube - square) * toSlope;
}

// Puts the path at its first camera.
void CamPath::start(tCamTarget* targets)
{
    if (Data->Count > 0) {
        Index = 0;
        Amount = 0.0f;
        LastStep = 0.05f;
        tCamShot shot;
        CamCamera camera(Data->Names[0], &gpTrackCameraFile, &gpCommonCameraFile);
        camera.getPosition()->placeShot(&shot, targets, 1);
        Position = shot.Position;
    }
}

// The position between two cameras of the path. The slopes come from the cameras beside them, scaled by the ratio of the
// distances, which it hands back.
t3Vector CamPath::getPosition(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                                float amount, float* first, float* last)
{
    t3Vector position;
    float fromX;
    float fromY;
    float fromZ;
    float toX;
    float toY;
    float toZ;
    if (Index == 0) {
        fromX = to.Position.Vector.X - from.Position.Vector.X;
        fromY = to.Position.Vector.Y - from.Position.Vector.Y;
        fromZ = to.Position.Vector.Z - from.Position.Vector.Z;
    } else {
        float ratio = ~(to.Position - from.Position) / ~(to.Position - before.Position);
        *first = ratio;
        fromX = (to.Position.Vector.X - before.Position.Vector.X) * ratio;
        fromY = (to.Position.Vector.Y - before.Position.Vector.Y) * ratio;
        fromZ = (to.Position.Vector.Z - before.Position.Vector.Z) * ratio;
    }
    if (Index >= Data->Count - 2) {
        toX = to.Position.Vector.X - from.Position.Vector.X;
        toY = to.Position.Vector.Y - from.Position.Vector.Y;
        toZ = to.Position.Vector.Z - from.Position.Vector.Z;
    } else {
        float ratio = ~(to.Position - from.Position) / ~(after.Position - from.Position);
        *last = ratio;
        toX = (after.Position.Vector.X - from.Position.Vector.X) * ratio;
        toY = (after.Position.Vector.Y - from.Position.Vector.Y) * ratio;
        toZ = (after.Position.Vector.Z - from.Position.Vector.Z) * ratio;
    }
    position.Vector.X = hermite(from.Position.Vector.X, to.Position.Vector.X, fromX, toX, amount);
    position.Vector.Y = hermite(from.Position.Vector.Y, to.Position.Vector.Y, fromY, toY, amount);
    position.Vector.Z = hermite(from.Position.Vector.Z, to.Position.Vector.Z, fromZ, toZ, amount);
    return position;
}

// The shot between two cameras of the path: position, angles, fov.
tCamShot CamPath::getShot(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                                float amount)
{
    tCamShot shot;
    float first;
    float last;
    shot.Position = getPosition(before, from, to, after, amount, &first, &last);
    float from0C;
    float from10;
    float from14;
    float from18;
    float to0C;
    float to10;
    float to14;
    float to18;
    if (Index == 0) {
        from0C = angleFromCentre(to.Yaw, from.Yaw);
        from10 = angleFromCentre(to.Pitch, from.Pitch);
        from14 = angleFromCentre(to.Roll, from.Roll);
        from18 = to.FieldOfView - from.FieldOfView;
    } else {
        from0C = angleFromCentre(to.Yaw, before.Yaw) * first;
        from10 = angleFromCentre(to.Pitch, before.Pitch) * first;
        from14 = angleFromCentre(to.Roll, before.Roll) * first;
        from18 = to.FieldOfView - before.FieldOfView;
    }
    if (Index >= Data->Count - 2) {
        to0C = angleFromCentre(to.Yaw, from.Yaw);
        to10 = angleFromCentre(to.Pitch, from.Pitch);
        to14 = angleFromCentre(to.Roll, from.Roll);
        to18 = to.FieldOfView - from.FieldOfView;
    } else {
        to0C = angleFromCentre(after.Yaw, from.Yaw) * last;
        to10 = angleFromCentre(after.Pitch, from.Pitch) * last;
        to14 = angleFromCentre(after.Roll, from.Roll) * last;
        to18 = after.FieldOfView - from.FieldOfView;
    }
    shot.Yaw = hermite(from.Yaw, from.Yaw + angleFromCentre(to.Yaw, from.Yaw), from0C,
                                    to0C, amount);
    shot.Pitch = hermite(from.Pitch, from.Pitch + angleFromCentre(to.Pitch, from.Pitch), from10,
                                    to10, amount);
    shot.Roll = hermite(from.Roll, from.Roll + angleFromCentre(to.Roll, from.Roll), from14,
                                    to14, amount);
    shot.FieldOfView = hermite(from.FieldOfView, to.FieldOfView, from18, to18, amount);
    return shot;
}

// Moves along the path by one frame's distance and returns the shot there. Sets *ended after the last camera.
tCamShot CamPath::update(tCamTarget* targets, int* ended)
{
    int first = 1;
    if (Data->Count < 2) {
        *ended = 1;
        return tCamShot();
    }
    *ended = 0;
    tCamShot shots[4];
    t3Vector position;
    float ratio;
    int found;
    float amount;
    do {
        for (int i = 0; i < 4; i++) {
            int index = i - 1;
            if (Index + index >= 0 && Index + index < Data->Count) {
                CamCamera camera(Data->Names[Index - 1 + i], &gpTrackCameraFile, &gpCommonCameraFile);
                camera.getPosition()->placeShot(&shots[i], targets, 1);
                float time = 0.0f;
                camera.getLook()->aimShot(&shots[i], targets, 1, &time, 0, 0);
            }
        }
        if (first) {
            first = 0;
            Position = getPosition(shots[0], shots[1], shots[2], shots[3], Amount, &ratio, &ratio);
        }
        found = 0;
        int back = 0;
        float previous = 0.0f;
        amount = Amount;
        float step = LastStep;
        amount += step;
        // Looks for the point that is one frame's distance from the last one.
        while (true) {
            if (amount > 1.0f) {
                amount = 1.0f;
            } else if (amount < 0.0f) {
                amount = 0.0f;
            }
            if (EA::Math::fAbs(step) < 0.000001f) {
                found = 1;
                break;
            }
            position = getPosition(shots[0], shots[1], shots[2], shots[3], amount, &ratio, &ratio);
            float speed = Speed;
            if (speed == 0.0f) {
                speed = Data->Speed;
            }
            float excess = ~(position - Position) - speed / port_tick_hz;
            if (!(fabsf(excess) > speed / port_tick_hz / 10.0f)) {
                found = 1;
                break;
            }
            if (excess > 0.0f) {
                back = 1;
                step = -EA::Math::fAbs(step) * 0.5f;
            } else {
                if (!(amount < 1.0f)) {
                    break;
                }
                if (back) {
                    step = fabsf(excess * step / (excess - previous));
                }
            }
            amount += step;
            previous = excess;
        }
        if (!found) {
            if (Index >= Data->Count - 2) {
                found = 1;
                amount = 1.0f;
                *ended = 1;
            } else {
                Index++;
                amount = 0.0f;
                LastStep = 0.05f;
                Amount = amount;
            }
        }
    } while (found != 1);
    LastStep = amount - Amount;
    Amount = amount;
    Position = position;
    if (Index == 0) {
        switch (EaseMode) {
        case kCamEase_Linear:
            break;
        case kCamEase_AccelDecel:
            if (Data->Count < 3) {
                amount = hermite(0.0f, 1.0f, 0.0f, 0.0f, amount);
                break;
            }
            // falls through
        case kCamEase_Accel:
            amount = hermite(0.0f, 1.0f, 0.0f, 1.0f, amount);
            break;
        case kCamEase_Decel:
            if (Data->Count < 3) {
                amount = hermite(0.0f, 1.0f, 1.0f, 0.0f, amount);
            }
            break;
        }
    } else if (Index >= Data->Count - 2) {
        switch (EaseMode) {
        case kCamEase_Linear:
            break;
        case kCamEase_AccelDecel:
        case kCamEase_Decel:
            amount = hermite(0.0f, 1.0f, 1.0f, 0.0f, amount);
            break;
        }
    }
    return getShot(shots[0], shots[1], shots[2], shots[3], amount);
}

// No C++: this file's copy of ~CamCamera, whose name another address has, so the compiled one can't be paired with it.
// compiled as: _$_9CamCamera

// No C++: this file's copy of ~cOfflineObject, whose name another address has, so the compiled one can't be paired with it.
// compiled as: _$_14cOfflineObject

// This file's out-of-line copy of the dot product of two vectors.
float camPathDot(const float* a, const float* b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

} // namespace ssx::online::ssx1::ride
