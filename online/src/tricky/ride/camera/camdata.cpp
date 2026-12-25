// Copied from SSX Tricky's decomp (camera/camdata.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camera.h"
#include "math/eamath.h"
#include "math/matrix3.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"
#include "intersect/intersect.h"
#include "intersect/worldline.h"

namespace ssx::online::tricky::ride {

// Descriptive name: moves a camera so that the course isn't between it and its target.
int keepInView(t3Vector* position, const t3Vector* target, float distance);

// Descriptive name.
static inline float getComponent(const t3Vector& v, int i)
{
    return (&v.Vector.X)[i];
}

// Not equal, component by component.
static inline bool operator!=(const t3Vector& a, const t3Vector& b)
{
    return a.Vector.X != b.Vector.X || a.Vector.Y != b.Vector.Y || a.Vector.Z != b.Vector.Z;
}

void tCamData::setShake(float time, float strength)
{
    OwnValues.ShakeTime = time;
    OwnValues.ShakeStrength = strength;
}

// Places the shot's camera: behind the target it follows, or where the file says. snap: at once, not smoothly. Whether the
// course was in the way.
int tCamData::placeShot(tCamShot* shot, tCamTarget* targets, int snap, float* angle)
{
    float areaAngle = 0.0f;
    t3Vector position(OwnValues.X, OwnValues.Y, OwnValues.Z);
    t3Vector offset(0.0f, 0.0f, 0.0f);
    if (OwnValues.StageArea) {
        t4Vector moved(position, 1.0f);
        if (stageAreaToWorld(OwnValues.StageArea, &moved, &areaAngle)) {
            position = asVector3(moved);
        }
    }
    if (angle) {
        *angle = areaAngle;
    }
    shot->HasTargetDirection = CAMSHOT_UNSET;
    if (OwnValues.StaysBehind) {
        int follows = 0;
        float distance = OwnValues.Distance;
        if (OwnValues.FollowsTarget && targets[OwnValues.Target].Boarder) {
            distance += OwnValues.BoostDistance * targets[OwnValues.Target].Boarder->BoostWarp;
        }
        offset += t3Vector(0.0f, -distance, 0.0f);
        t3Matrix rotation = t3Matrix::Identity;
        float pitch = OwnValues.Pitch;
        if (OwnValues.TipsWithTarget && OwnValues.FollowsTarget && targets[OwnValues.Target].Boarder) {
            shot->HasTargetDirection = CAMSHOT_SET;
            shot->TargetDirection = targets[OwnValues.Target].Direction;
            float x = getComponent(targets[OwnValues.Target].Direction, 0);
            float y = getComponent(targets[OwnValues.Target].Direction, 1);
            float z = getComponent(targets[OwnValues.Target].Direction, 2);
            float slope = EA::Math::kPi / 2.0f - EA::Math::fATan2(EA::Math::fSqrt(x * x + y * y), z);
            slope /= z < 0.0f ? OwnValues.DownhillDivisor : OwnValues.UphillDivisor;
            pitch += slope;
            if (OwnValues.LimitsPitch) {
                if (pitch < OwnValues.MinPitch) {
                    pitch = OwnValues.MinPitch;
                } else if (pitch > OwnValues.MaxPitch) {
                    pitch = OwnValues.MaxPitch;
                }
            }
            follows = 1;
        }
        if (OwnValues.TipsWithBone && OwnValues.FollowsTarget && targets[OwnValues.Target].Boarder &&
            OwnValues.Bone != kCamFollow_Board && OwnValues.Bone != kCamFollow_Root) {
            cBoarderModelPart* part = targets[OwnValues.Target].Boarder->Model.Parts[0];
            t4Matrix* bones = part ? part->Matrices : 0;
            t4Vector direction(0.0f, 100.0f, 0.0f, 0.0f);
            direction = bones[OwnValues.Bone] * direction;
            pitch += EA::Math::fATan2(direction.Vector.Z, EA::Math::fSqrt(direction.Vector.X * direction.Vector.X +
                                                                         direction.Vector.Y * direction.Vector.Y));
            follows = 1;
        }
        if (follows && !snap && OwnValues.IsSmooth && OwnValues.SmoothFrames != 0.0f) {
            pitch = shot->PlacePitch + (pitch - shot->PlacePitch) / OwnValues.SmoothFrames;
        }
        shot->PlacePitch = pitch;
        rotation.rotate(t3Vector(1.0f, 0.0f, 0.0f), -pitch);
        offset = rotation * offset;

        follows = 0;
        rotation = t3Matrix::Identity;
        float yaw = OwnValues.Yaw;
        if (OwnValues.MirrorsForGoofy && targets[OwnValues.Target].Boarder->Entry->IsGoofy) {
            yaw = angleDifference(EA::Math::kPi, yaw) + EA::Math::kPi;
        }
        if (OwnValues.TurnsWithTarget && OwnValues.FollowsTarget && targets[OwnValues.Target].Boarder) {
            const tCamTarget& target = targets[OwnValues.Target];
            float x = target.Direction.Vector.X;
            float turn;
            if (x == 0.0f && target.Direction.Vector.Y == 0.0f) {
                turn = target.Heading;
            } else {
                turn = -EA::Math::fATan2(x, target.Direction.Vector.Y);
            }
            yaw += turn;
            if (yaw < 0.0f) {
                yaw += 2.0f * EA::Math::kPi;
            }
            follows = 1;
        }
        if (OwnValues.TurnsWithBone && OwnValues.FollowsTarget && targets[OwnValues.Target].Boarder &&
            OwnValues.Bone != kCamFollow_Board && OwnValues.Bone != kCamFollow_Root) {
            cBoarderModelPart* part = targets[OwnValues.Target].Boarder->Model.Parts[0];
            t4Matrix* bones = part ? part->Matrices : 0;
            t4Vector direction(0.0f, 100.0f, 0.0f, 0.0f);
            direction = bones[OwnValues.Bone] * direction;
            yaw -= EA::Math::fATan2(direction.Vector.X, direction.Vector.Y);
            follows = 1;
        }
        if (OwnValues.StageArea && !OwnValues.TurnsWithTarget && !OwnValues.TurnsWithBone) {
            yaw = angleDifference(yaw + areaAngle, 0.0f);
        }
        if (follows == 1 && !snap && OwnValues.IsSmooth && OwnValues.SmoothFrames != 0.0f) {
            yaw = shot->PlaceYaw + angleDifference(yaw, shot->PlaceYaw) / (OwnValues.SmoothFrames);
        }
        shot->PlaceYaw = yaw;
        rotation.rotate(t3Vector(0.0f, 0.0f, 1.0f), -yaw);
        offset = rotation * offset;
    }
    offset += position;

    t3Vector centre(0.0f, 0.0f, 0.0f);
    if (OwnValues.FollowsTarget) {
        if (OwnValues.Bone != kCamFollow_Root) {
            centre += targets[OwnValues.Target].Position;
        } else {
            centre += asVector3(targets[OwnValues.Target].Boarder->SurfacePos);
        }
        offset += centre;
        if (OwnValues.FollowsBone && targets[OwnValues.Target].Boarder) {
            cBoarder* boarder = targets[OwnValues.Target].Boarder;
            if (OwnValues.Bone != kCamFollow_Board && OwnValues.Bone != kCamFollow_Root) {
                cBoarderModelPart* part = boarder->Model.Parts[0];
                t4Matrix* bones = part ? part->Matrices : 0;
                offset += asVector3(bones[OwnValues.Bone].getOffset());
                offset -= targets[OwnValues.Target].Position;
            } else if (OwnValues.Bone == kCamFollow_Board) {
                offset += reinterpret_cast<const t3Vector&>(
                              static_cast<const t4Vector&>(boarder->BoardMatrix.getOffset())) -
                          targets[OwnValues.Target].Position;
            } else {
                cBoarderModelPart* part = boarder->Model.Parts[1];
                t4Matrix* bones = part ? part->Matrices : 0;
                offset += asVector3(bones->getOffset());
                offset -= targets[OwnValues.Target].Position;
            }
        }
    }
    if (OwnValues.HasPositionSmoothing) {
        shot->HasPositionSmoothing = CAMSHOT_SET;
        shot->PositionSmoothing = OwnValues.PositionSmoothing;
    } else {
        shot->HasPositionSmoothing = CAMSHOT_UNSET;
    }
    if (OwnValues.Unknown020) {
        shot->Unknown40 = CAMSHOT_SET;
        shot->Unknown44 = OwnValues.Unknown024;
    } else {
        shot->Unknown40 = CAMSHOT_UNSET;
    }
    int moved = 0;
    if (OwnValues.StaysBehind) {
        moved = keepInView(&offset, &centre, OwnValues.Distance);
    }
    shot->Position = offset;
    if (OwnValues.ShakeTime > 0.0f) {
        shot->Position += t3Vector(cRace::Now->Cameras.ShakeOffsets[cRace::Now->Cameras.ShakeIndexX] * OwnValues.ShakeStrength, 0.0f,
                                    cRace::Now->Cameras.ShakeOffsets[cRace::Now->Cameras.ShakeIndexZ] * OwnValues.ShakeStrength);
        cRace::Now->Cameras.ShakeIndexX += tickFrame60() ? 3 : 0;
        if (cRace::Now->Cameras.ShakeIndexX >= NUM_SHAKE_OFFSETS) {
            cRace::Now->Cameras.ShakeIndexX = 0;
        }
        cRace::Now->Cameras.ShakeIndexZ += tickFrame60() ? 3 : 0;
        if (cRace::Now->Cameras.ShakeIndexZ >= NUM_SHAKE_OFFSETS) {
            cRace::Now->Cameras.ShakeIndexZ = 0;
        }
        OwnValues.ShakeTime -= TICK_DT;
    }
    return moved;
}

// Puts a camera on the ground or wall that is within size of it, size off the surface: above and below as seen towards the
// target, then to the sides. Whether there is one.
int pushOffGround(t3Vector* position, const t3Vector* target, float size)
{
    t4Vector from(*position, 1.0f);
    tIntersectInfo info;
    t4Vector toTarget = t4Vector(*target, 1.0f) - from;
    t4Vector front = !toTarget;
    t4Vector up(0.0f, 0.0f, 1.0f, 0.0f);
    up = !(up - (up * front) * front);
    up *= size;
    cWorldLine line(from + up, from - up, 0.5f, kIntPrecision_Med);
    if (terrainIntersect(&gCourseData, &line, &info, 0) > 0.0f) {
        *position = asVector3(info.Ipos + info.Inorm * size);
        return 1;
    }
    up = up % front;
    line = cWorldLine(from + up, from - up, 0.5f, kIntPrecision_Med);
    if (terrainIntersect(&gCourseData, &line, &info, 0) > 0.0f) {
        *position = asVector3(info.Ipos + info.Inorm * size);
        return 1;
    }
    return 0;
}

// Keeps a camera out of the course on its way from the target, distance away. Whether something was in the way.
int keepInView(t3Vector* position, const t3Vector* target, float distance)
{
    int moved = 0;
    t4Vector from(*position, 1.0f);
    t3Vector centre = *target;
    tIntersectInfo info;
    if (centre != t3Vector(0.0f, 0.0f, 0.0f)) {
        cWorldLine line(t4Vector(centre, 1.0f), t4Vector(centre, 1.0f) + t4Vector(0.0f, 0.0f, 150.0f, 0.0f), 0.0f,
                        kIntPrecision_High);
        if (terrainIntersect(&gCourseData, &line, &info, 0) > 0.0f && info.Inorm.Vector.Z > 0.0f) {
            centre = asVector3(info.Ipos + 20.0f * info.Inorm);
        }
        line = cWorldLine(t4Vector(centre, 1.0f), from, 0.0f, kIntPrecision_High);
        if (hitsSolid(&gCourseData, &line, &info)) {
            t4Vector pastHit = from - info.Ipos;
            *position -= asVector3((pastHit * info.Inorm) * info.Inorm);
            from = t4Vector(*position, 1.0f);
            line = cWorldLine(t4Vector(centre, 1.0f), from, 0.0f, kIntPrecision_High);
            if (hitsSolid(&gCourseData, &line, &info)) {
                *position = asVector3(info.Ipos);
                from = t4Vector(*position, 1.0f);
            }
            if (distance > 500.0f) {
                *position += asVector3(info.Inorm * 60.0f);
            } else {
                *position += asVector3(info.Inorm * 40.0f);
            }
            moved = 1;
            from = t4Vector(*position, 1.0f);
        }
        if (!moved) {
            if (distance > 500.0f) {
                pushOffGround(position, &centre, 100.0f);
            } else {
                pushOffGround(position, &centre, 40.0f);
            }
        }
    }
    return moved;
}

void tCamData::setPosition(float x, float y, float z)
{
    OwnValues.X = x;
    OwnValues.Y = y;
    OwnValues.Z = z;
}

void tCamData::func_001703B8()
{
}

// The unit's .data, at the end of the file (doc/data_sections.md).
} // namespace ssx::online::tricky::ride
