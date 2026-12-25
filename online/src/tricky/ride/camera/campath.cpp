// Copied from SSX Tricky's decomp (camera/campath.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/camfile.h"
#include "camera/camdirector.h"
#include "math/eamath.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"

namespace ssx::online::tricky::ride {
// Descriptive name: the first guess at how far a frame moves the view between two cameras of the path.
#define FIRST_PATH_STEP 0.05f

CamPath::CamPath(const char* name)
{
    Data = static_cast<tCamPathData*>(find(name, kCamFile_Path));
}

// Descriptive name: a cubic between two values with a slope at each.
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
        LastStep = FIRST_PATH_STEP;
        tCamShot shot;
        CamCamera camera(Data->Names[0]);
        camera.getPosition()->placeShot(&shot, targets, 1, 0);
        Position = shot.Position;
    }
}

// The position between two cameras of the path. The slopes come from the cameras beside them, scaled by the ratio of the
// distances, which it hands back.
t3Vector CamPath::getPosition(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                                float amount, float* fromScale, float* toScale)
{
    t3Vector position;
    float fromXSlope;
    float fromYSlope;
    float fromZSlope;
    float toXSlope;
    float toYSlope;
    float toZSlope;
    if (Index == 0) {
        fromXSlope = to.Position.Vector.X - from.Position.Vector.X;
        fromYSlope = to.Position.Vector.Y - from.Position.Vector.Y;
        fromZSlope = to.Position.Vector.Z - from.Position.Vector.Z;
    } else {
        float ratio = ~(to.Position - from.Position) / ~(to.Position - before.Position);
        *fromScale = ratio;
        fromXSlope = (to.Position.Vector.X - before.Position.Vector.X) * ratio;
        fromYSlope = (to.Position.Vector.Y - before.Position.Vector.Y) * ratio;
        fromZSlope = (to.Position.Vector.Z - before.Position.Vector.Z) * ratio;
    }
    if (Index >= Data->Count - 2) {
        toXSlope = to.Position.Vector.X - from.Position.Vector.X;
        toYSlope = to.Position.Vector.Y - from.Position.Vector.Y;
        toZSlope = to.Position.Vector.Z - from.Position.Vector.Z;
    } else {
        float ratio = ~(to.Position - from.Position) / ~(after.Position - from.Position);
        *toScale = ratio;
        toXSlope = (after.Position.Vector.X - from.Position.Vector.X) * ratio;
        toYSlope = (after.Position.Vector.Y - from.Position.Vector.Y) * ratio;
        toZSlope = (after.Position.Vector.Z - from.Position.Vector.Z) * ratio;
    }
    position.Vector.X = hermite(from.Position.Vector.X, to.Position.Vector.X, fromXSlope, toXSlope, amount);
    position.Vector.Y = hermite(from.Position.Vector.Y, to.Position.Vector.Y, fromYSlope, toYSlope, amount);
    position.Vector.Z = hermite(from.Position.Vector.Z, to.Position.Vector.Z, fromZSlope, toZSlope, amount);
    return position;
}

// The shot between two cameras of the path: the position, the three angles and the field of view.
tCamShot CamPath::getShot(const tCamShot& before, const tCamShot& from, const tCamShot& to, const tCamShot& after,
                                float amount)
{
    tCamShot shot;
    float fromScale;
    float toScale;
    shot.Position = getPosition(before, from, to, after, amount, &fromScale, &toScale);
    float fromYawSlope;
    float fromPitchSlope;
    float fromRollSlope;
    float fromFieldOfViewSlope;
    float toYawSlope;
    float toPitchSlope;
    float toRollSlope;
    float toFieldOfViewSlope;
    if (Index == 0) {
        fromYawSlope = angleDifference(to.Yaw, from.Yaw);
        fromPitchSlope = angleDifference(to.Pitch, from.Pitch);
        fromRollSlope = angleDifference(to.Roll, from.Roll);
        fromFieldOfViewSlope = to.FieldOfView - from.FieldOfView;
    } else {
        fromYawSlope = angleDifference(to.Yaw, before.Yaw) * fromScale;
        fromPitchSlope = angleDifference(to.Pitch, before.Pitch) * fromScale;
        fromRollSlope = angleDifference(to.Roll, before.Roll) * fromScale;
        fromFieldOfViewSlope = to.FieldOfView - before.FieldOfView;
    }
    if (Index >= Data->Count - 2) {
        toYawSlope = angleDifference(to.Yaw, from.Yaw);
        toPitchSlope = angleDifference(to.Pitch, from.Pitch);
        toRollSlope = angleDifference(to.Roll, from.Roll);
        toFieldOfViewSlope = to.FieldOfView - from.FieldOfView;
    } else {
        toYawSlope = angleDifference(after.Yaw, from.Yaw) * toScale;
        toPitchSlope = angleDifference(after.Pitch, from.Pitch) * toScale;
        toRollSlope = angleDifference(after.Roll, from.Roll) * toScale;
        toFieldOfViewSlope = after.FieldOfView - from.FieldOfView;
    }
    shot.Yaw = hermite(from.Yaw, from.Yaw + angleDifference(to.Yaw, from.Yaw), fromYawSlope,
                                    toYawSlope, amount);
    shot.Pitch = hermite(from.Pitch, from.Pitch + angleDifference(to.Pitch, from.Pitch), fromPitchSlope,
                                    toPitchSlope, amount);
    shot.Roll = hermite(from.Roll, from.Roll + angleDifference(to.Roll, from.Roll), fromRollSlope,
                                    toRollSlope, amount);
    shot.FieldOfView = hermite(from.FieldOfView, to.FieldOfView, fromFieldOfViewSlope, toFieldOfViewSlope, amount);
    return shot;
}

// Moves along the path by one frame's distance and returns the shot there. Sets *ended after the last camera.
tCamShot CamPath::update(tCamTarget* targets, bool* ended)
{
    int first = 1;
    if (Data->Count < 2) {
        *ended = true;
        return tCamShot();
    }
    *ended = false;
    tCamShot shots[4];
    t3Vector position;
    float ratio;
    int found;
    float amount;
    do {
        for (int i = 0; i < 4; i++) {
            int index = i - 1;
            if (Index + index >= 0 && Index + index < Data->Count) {
                CamCamera camera(Data->Names[Index - 1 + i]);
                camera.getPosition()->placeShot(&shots[i], targets, 1, 0);
                float time = 0.0f;
                camera.getLook()->aimShot(&shots[i], targets, 1, &time, 0, 0, 0.0f);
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
            float excess = ~(position - Position) - speed / 60.0f;
            // Near enough: within a tenth of the frame's distance.
            if (!(EA::Math::fAbs(excess) > speed / 60.0f / 10.0f)) {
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
                    step = EA::Math::fAbs(excess * step / (excess - previous));
                }
            }
            amount += step;
            previous = excess;
        }
        if (!found) {
            if (Index >= Data->Count - 2) {
                found = 1;
                amount = 1.0f;
                *ended = true;
            } else {
                Index++;
                amount = 0.0f;
                LastStep = FIRST_PATH_STEP;
                Amount = amount;
            }
        }
    } while (found != 1);
    LastStep = amount - Amount;
    Amount = amount;
    Position = position;
    if (Index == 0) {
        switch (EaseMode) {
        case kCamEase_None:
            break;
        case kCamEase_InOut:
            if (Data->Count < 3) {
                amount = hermite(0.0f, 1.0f, 0.0f, 0.0f, amount);
                break;
            }
            // falls through
        case kCamEase_In:
            amount = hermite(0.0f, 1.0f, 0.0f, 1.0f, amount);
            break;
        case kCamEase_Out:
            if (Data->Count < 3) {
                amount = hermite(0.0f, 1.0f, 1.0f, 0.0f, amount);
            }
            break;
        }
    } else if (Index >= Data->Count - 2) {
        switch (EaseMode) {
        case kCamEase_None:
            break;
        case kCamEase_InOut:
        case kCamEase_Out:
            amount = hermite(0.0f, 1.0f, 1.0f, 0.0f, amount);
            break;
        }
    }
    return getShot(shots[0], shots[1], shots[2], shots[3], amount);
}

} // namespace ssx::online::tricky::ride
