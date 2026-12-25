// Copied from SSX Tricky's decomp (camera/camlook.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camera.h"
#include "math/eamath.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"

namespace ssx::online::tricky::ride {
// Descriptive names: the speed into the ground from which on a landing makes the view dip, and how much more dips it fully.
#define DIP_LANDING_SPEED 1000.0f
#define DIP_SPEED_RANGE 3000.0f

// The component of v along the unit vector onto.
static inline t3Vector projectedOnto(const t3vect& v, const t3vect& onto)
{
    return (v.Vector.X * onto.Vector.X + v.Vector.Y * onto.Vector.Y + v.Vector.Z * onto.Vector.Z) *
           static_cast<const t3Vector&>(onto);
}

// Descriptive name.
static inline t4Matrix* getMatrices(cBoarderModelPart* part)
{
    if (part) {
        return part->Matrices;
    }
    return 0;
}

// The cross product.
static inline t3Vector operator%(const t3vect& a, const t3vect& b)
{
    return t3Vector(a.Vector.Y * b.Vector.Z - a.Vector.Z * b.Vector.Y, a.Vector.Z * b.Vector.X - a.Vector.X * b.Vector.Z,
                    a.Vector.X * b.Vector.Y - a.Vector.Y * b.Vector.X);
}

// Descriptive name: the dot product in line (the operator is a call).
static inline float dot(const t3vect& a, const t3vect& b)
{
    return a.Vector.X * b.Vector.X + a.Vector.Y * b.Vector.Y + a.Vector.Z * b.Vector.Z;
}

// Descriptive names: the last direction to the target in the ground plane.

void tCamLook::aimShot(tCamShot* shot, tCamTarget* targets, int snap, float* sinceLanding, int leansFully,
                       int dipsOnLanding, float yaw)
{
    t3Vector target(0.0f, 0.0f, 0.0f);
    t3Vector position = shot->Position;
    target += t3Vector(OwnValues.Offset.Vector.X, OwnValues.Offset.Vector.Y, OwnValues.Offset.Vector.Z);
    if (OwnValues.LooksAtTarget) {
        if (OwnValues.Bone != kCamLook_AboveBoard) {
            target += targets[OwnValues.Target].Position;
        } else {
            target += asVector3(targets[OwnValues.Target].Boarder->SurfacePos);
        }
        if (OwnValues.LooksAtBone && targets[OwnValues.Target].Boarder) {
            if (OwnValues.Bone != kCamLook_Root && OwnValues.Bone != kCamLook_AboveBoard) {
                t4Matrix* bones = getMatrices(targets[OwnValues.Target].Boarder->Model.Parts[0]);
                target += asVector3(bones[OwnValues.Bone].getOffset());
                target -= targets[OwnValues.Target].Position;
            } else if (OwnValues.Bone == kCamLook_Root) {
                t4Matrix* root = getMatrices(targets[OwnValues.Target].Boarder->Model.Parts[1]);
                target += reinterpret_cast<const t3Vector&>(static_cast<const t4Vector&>(root[0].getOffset())) -
                          targets[OwnValues.Target].Position;
            } else {
                target += t3Vector(targets[OwnValues.Target].Boarder->BoardMatrix.getOffset().Vector.X,
                                   targets[OwnValues.Target].Boarder->BoardMatrix.getOffset().Vector.Y,
                                   targets[OwnValues.Target].Boarder->SurfacePos.Vector.Z -
                                       targets[OwnValues.Target].Boarder->Entry->Scale * 195.0f * -0.4f);
                target -= asVector3(targets[OwnValues.Target].Boarder->SurfacePos);
            }
        }

        float x = target.Vector.X - position.Vector.X;
        float y = target.Vector.Y - position.Vector.Y;
        float distance = EA::Math::fSqrt(x * x + y * y);
        if (distance >= 0.01f) {
            cRace::Now->Cameras.LastTargetX = x;
            cRace::Now->Cameras.LastTargetY = y;
        } else {
            distance = EA::Math::fSqrt(cRace::Now->Cameras.LastTargetX * cRace::Now->Cameras.LastTargetX + cRace::Now->Cameras.LastTargetY * cRace::Now->Cameras.LastTargetY);
        }
        shot->Yaw = EA::Math::kPi / 2.0f - EA::Math::fATan2(cRace::Now->Cameras.LastTargetX, cRace::Now->Cameras.LastTargetY);
        shot->Yaw += OwnValues.Yaw;

        if (targets[OwnValues.Target].Boarder) {
            int motion = targets[OwnValues.Target].Boarder->MotionState;
            if (motion == MS_Air && targets[OwnValues.Target].Boarder->AirPredictor.AirTimeLeft < 2.0f / 60.0f) {
                t3Vector velocity = asVector3(targets[OwnValues.Target].Boarder->AirPredictor.GuessLandVelocity);
                t3Vector normal = asVector3(!targets[OwnValues.Target].Boarder->AirPredictor.GuessLandNormal);
                if (dot(-velocity, normal) > DIP_LANDING_SPEED) {
                    *sinceLanding = 0.0f;
                }
            } else if (dipsOnLanding == 1 && motion == MS_Ground && *sinceLanding < 5.0f / 60.0f) {
                t3Vector velocity = asVector3(targets[OwnValues.Target].Boarder->AirPredictor.GuessLandVelocity);
                t3Vector normal = asVector3(!targets[OwnValues.Target].Boarder->AirPredictor.GuessLandNormal);
                float amount = dot(-velocity, normal);
                amount = (amount - DIP_LANDING_SPEED) / DIP_SPEED_RANGE;
                if (amount > 1.0f) {
                    amount = 1.0f;
                }
                // How far the view dips: less far on soft snow, and further on a hard surface.
                float height = 200.0f;
                switch (targets[OwnValues.Target].Boarder->SurfaceType) {
                case eST_Snow_Powder:
                    height = 166.0f;
                    break;
                case eST_Snow_DeepPowder:
                    height = 125.0f;
                    break;
                case eST_Wood_Surface:
                case eST_Metal_Surface:
                case eST_Glass_Surface:
                    height = 250.0f;
                    break;
                }
                target.Vector.Z -= height * amount;
            }
        }

        shot->Pitch = EA::Math::fATan2(target.Vector.Z - position.Vector.Z, distance);
        shot->Pitch += OwnValues.Pitch;
        shot->Roll = 0.0f;

        cBoarder* rider = targets[OwnValues.Target].Boarder;
        if (rider) {
            int motion = rider->MotionState;
            if ((OwnValues.LeansWithRider || leansFully == 1) && motion != MS_Air && motion != MS_Railslide &&
                motion != MS_Wipeout && motion != MS_WipeoutRecover) {
                t3Vector up = asVector3(rider->GroundNormal);
                t3Vector direction = !(target - position);
                t3Vector tipped = !(up - projectedOnto(up, direction));
                t3Vector level(0.0f, 0.0f, 1.0f);
                level = !(level - projectedOnto(level, direction));
                float cosine = dot(level, tipped);
                if (cosine < -1.0f || cosine > 1.0f) {
                    cosine = 1.0f;
                }
                float angle = EA::Math::fACos(cosine);
                if (dot(direction % level, tipped) < 0.0f) {
                    angle = -angle;
                }
                // Nothing uses it: the original works it out, too.
                float lean = dot(up, asVector3(targets[OwnValues.Target].Boarder->Up)) /
                             (~up * ~targets[OwnValues.Target].Boarder->Up);
                if (lean > 1.0f) {
                    lean = 1.0f;
                }
                if (lean < -1.0f) {
                    lean = -1.0f;
                }
                float divisor = leansFully ? 1.0f : OwnValues.LeanDivisor;
                shot->Roll = angle / divisor;
            }
        }
        shot->Roll += OwnValues.Roll;
    } else {
        shot->Yaw = OwnValues.Yaw;
        shot->Pitch = OwnValues.Pitch;
        shot->Roll = OwnValues.Roll;
    }

    if (OwnValues.LooksBack) {
        shot->Yaw += EA::Math::kPi;
        shot->Pitch = -shot->Pitch;
    }
    if (OwnValues.LooksAtTarget && OwnValues.ZoomsWithDistance) {
        float fieldOfView = OwnValues.ZoomDistance / (~(target - position) * OwnValues.FieldOfView);
        if (fieldOfView < 0.25f) {
            fieldOfView = 0.25f;
        } else if (fieldOfView > 2.0f) {
            fieldOfView = 2.0f;
        }
        shot->FieldOfView = fieldOfView;
    } else {
        shot->FieldOfView = OwnValues.FieldOfView;
    }
    shot->Yaw += yaw;
    shot->TurnFrames = OwnValues.TurnFrames;
    if (shot->TurnFrames < 1.0f) {
        shot->TurnFrames = 1.0f;
    }
}

void tCamLook::setAngles(float yaw, float pitch, float roll, float fieldOfView)
{
    OwnValues.Yaw = yaw;
    OwnValues.Pitch = pitch;
    OwnValues.Roll = roll;
    OwnValues.FieldOfView = fieldOfView;
}

void tCamLook::func_001730D8()
{
}

} // namespace ssx::online::tricky::ride
