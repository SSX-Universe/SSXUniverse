// Copied from SSX (2000)'s decomp (camera/camdata.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "intersect/intersect.h"
#include "camera/camera.h"
#include "ai/boarderanim.h"
#include "ai/boarder.h"
#include "intersect/worldline.h"
#include "math/eamath.h"
#include "math/matrix.h"
#include "math/matrix3.h"
#include "camera/bxcamera.h"
#include "camera/camdata.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// tCamData methods (the camera shot data; not a menu). Evidence: the names on its functions.

static inline int isNot(const t3Vector& a, const t3Vector& b)
{
    return a.Vector.X != b.Vector.X || a.Vector.Y != b.Vector.Y || a.Vector.Z != b.Vector.Z;
}
int keepCameraClear(t3Vector* position, t3Vector target, float distance);

// Component i of a vector.
static inline float getComponent(const t3Vector& v, int i)
{
    return (&v.Vector.X)[i];
}
static inline t3Vector xyz(const t4Vector& v)
{
    return t3Vector(v.x(), v.y(), v.z());
}

static inline t4Vector getPosition(const t4Matrix& matrix)
{
    const float* f = ps2_ptr_cast<const float*>(&matrix);
    return t4Vector(f[12], f[13], f[14], f[15]);
}
static inline const t3Vector& toThree(const t4Vector& v) { return reinterpret_cast<const t3Vector&>(v); }
// Places the shot's camera: behind the target it follows, or where the file says. snap: at once, not smoothly. Whether
// the course was in the way.
int tCamData::placeShot(tCamShot* shot, tCamTarget* targets, int snap)
{
    shot->HasTargetDirection = kCamFalse;
    t3Vector offset(0.0f, 0.0f, 0.0f);
    if (OwnValues.StaysBehind) {
        int follows = 0;
        float distance = OwnValues.Distance;
        if (OwnValues.FollowsTarget == 1 && targets[OwnValues.Target].Boarder) {
            distance += OwnValues.BoostDistance * targets[OwnValues.Target].Boarder->BoostWarp;
        }
        offset += t3Vector(0.0f, -distance, 0.0f);
        t3Matrix rotation;
        rotation.setIdentity();
        float pitch = OwnValues.Pitch;
        if (OwnValues.TipsWithTarget == 1 && OwnValues.FollowsTarget == 1 && targets[OwnValues.Target].Boarder) {
            shot->HasTargetDirection = kCamTrue;
            shot->TargetDirection = targets[OwnValues.Target].Direction;
            float x = getComponent(targets[OwnValues.Target].Direction, 0);
            float y = getComponent(targets[OwnValues.Target].Direction, 1);
            float z = getComponent(targets[OwnValues.Target].Direction, 2);
            float length = EA::Math::fSqrt(x * x + y * y);
            if (length > 0.1f) {
                float slope = 3.1415927f / 2.0f - EA::Math::fATan2(length, z);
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
        }
        if (OwnValues.TipsWithBone == 1 && OwnValues.FollowsTarget == 1 && targets[OwnValues.Target].Boarder &&
            OwnValues.Bone != -1) {
            t4Vector direction(0.0f, 100.0f, 0.0f, 0.0f);
            direction = targets[OwnValues.Target].Boarder->DefaultBones[OwnValues.Bone] * direction;
            pitch += EA::Math::fATan2(direction.z(),
                                      EA::Math::fSqrt(direction.x() * direction.x() + direction.y() * direction.y()));
            follows = 1;
        }
        if (follows == 1 && !snap && OwnValues.IsSmooth == 1 && OwnValues.SmoothFrames != 0.0f) {
            pitch = shot->PlacePitch + (pitch - shot->PlacePitch) / tickDivisor(OwnValues.SmoothFrames);
        }
        shot->PlacePitch = pitch;
        rotation.rotate(t3Vector(1.0f, 0.0f, 0.0f), -pitch);
        offset = rotation * offset;

        follows = 0;
        rotation.setIdentity();
        float yaw = OwnValues.Yaw;
        if (OwnValues.MirrorsForGoofy == 1 && targets[OwnValues.Target].Boarder->Entry->Goofy) {
            yaw = angleFromCentre(3.1415927f, yaw) + 3.1415927f;
        }
        if (OwnValues.TurnsWithTarget == 1 && OwnValues.FollowsTarget == 1 && targets[OwnValues.Target].Boarder) {
            const tCamTarget& target = targets[OwnValues.Target];
            float turn = -EA::Math::fATan2(target.Direction.Vector.X, target.Direction.Vector.Y);
            yaw += turn;
            if (yaw < 0.0f) {
                yaw += 6.2831855f;
            }
            follows = 1;
        }
        if (OwnValues.TurnsWithBone == 1 && OwnValues.FollowsTarget == 1 && targets[OwnValues.Target].Boarder &&
            OwnValues.Bone != -1) {
            t4Vector direction(0.0f, 100.0f, 0.0f, 0.0f);
            direction = targets[OwnValues.Target].Boarder->DefaultBones[OwnValues.Bone] * direction;
            yaw -= EA::Math::fATan2(direction.x(), direction.y());
            follows = 1;
        }
        if (follows == 1 && !snap && OwnValues.IsSmooth == 1 && OwnValues.SmoothFrames != 0.0f) {
            yaw = shot->PlaceYaw + angleFromCentre(yaw, shot->PlaceYaw) / tickDivisor(OwnValues.SmoothFrames);
        }
        shot->PlaceYaw = yaw;
        rotation.rotate(t3Vector(0.0f, 0.0f, 1.0f), -yaw);
        offset = rotation * offset;
    }
    offset += t3Vector(OwnValues.X, OwnValues.Y, OwnValues.Z);

    t3Vector centre(0.0f, 0.0f, 0.0f);
    if (OwnValues.FollowsTarget) {
        centre = targets[OwnValues.Target].Position;
        offset += centre;
        if (OwnValues.FollowsBone && targets[OwnValues.Target].Boarder) {
            cBoarder* boarder = targets[OwnValues.Target].Boarder;
            if (OwnValues.Bone != -1) {
                offset += toThree(getPosition(boarder->DefaultBones[OwnValues.Bone]));
                offset -= targets[OwnValues.Target].Position;
            } else {
                offset += toThree(getPosition(boarder->BoardMatrix)) - targets[OwnValues.Target].Position;
            }
        }
    }
    if (OwnValues.HasPositionSmoothing) {
        shot->HasPositionSmoothing = kCamTrue;
        shot->PositionSmoothing = OwnValues.PositionSmoothing;
    } else {
        shot->HasPositionSmoothing = kCamFalse;
    }
    if (OwnValues.HasPositionDivisor) {
        shot->HasPositionDivisor = kCamTrue;
        shot->PositionDivisor = OwnValues.PositionDivisor;
    } else {
        shot->HasPositionDivisor = kCamFalse;
    }
    int moved = 0;
    if (OwnValues.StaysBehind) {
        moved = keepCameraClear(&offset, centre, OwnValues.Distance);
    }
    shot->Position = offset;
    return moved;
}

// Puts a camera on the ground or wall that is within size of it, size off the surface: above and below as seen towards
// the target, then to the sides. Whether there is one.
int pushOffGround(t3Vector* position, t3Vector target, float size)
{
    t4Vector from(*position, 1.0f);
    tIntersectInfo info;
    t4Vector to = t4Vector(target, 1.0f) - from;
    t4Vector front = !to;
    t4Vector up(0.0f, 0.0f, 1.0f, 0.0f);
    up = !(up - (up * front) * front);
    up *= size;
    cWorldLine line(from + up, from - up, 0.5f, kIntPrecision_Med);
    if (terrainIntersect(&gCourseData, &line, &info, 0) > 0.0f) {
        *position = info.Ipos + info.Inorm * size;
        return 1;
    }
    up = up % front;
    line = cWorldLine(from + up, from - up, 0.5f, kIntPrecision_Med);
    if (terrainIntersect(&gCourseData, &line, &info, 0) > 0.0f) {
        *position = info.Ipos + info.Inorm * size;
        return 1;
    }
    return 0;
}

// Keeps a camera out of the course on its way from the target, distance away. Whether something was in the way.
int keepCameraClear(t3Vector* position, t3Vector target, float distance)
{
    int moved = 0;
    t4Vector from(*position, 1.0f);
    t3Vector& centre = target;
    tIntersectInfo info;
    if (isNot(centre, t3Vector(0.0f, 0.0f, 0.0f))) {
        cWorldLine line(t4Vector(centre, 1.0f), t4Vector(centre, 1.0f) + t4Vector(0.0f, 0.0f, 150.0f, 0.0f), 0.0f,
                        kIntPrecision_High);
        if (terrainIntersect(&gCourseData, &line, &info, 0) > 0.0f && info.Inorm.z() > 0.0f) {
            centre = info.Ipos + 20.0f * info.Inorm;
        }
        line = cWorldLine(t4Vector(centre, 1.0f), from, 0.0f, kIntPrecision_High);
        if (testSolidHit(&gCourseData, &line, &info)) {
            t4Vector pastHit = from - info.Ipos;
            *position -= asVector3((pastHit * info.Inorm) * info.Inorm);
            from = t4Vector(*position, 1.0f);
            line = cWorldLine(t4Vector(centre, 1.0f), from, 0.0f, kIntPrecision_High);
            if (testSolidHit(&gCourseData, &line, &info)) {
                *position = xyz(info.Ipos);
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
                pushOffGround(position, centre, 60.0f);
            } else {
                pushOffGround(position, centre, 40.0f);
            }
        }
    }
    return moved;
}

// Puts the camera at a place of its own.
void tCamData::setPosition(float x, float y, float z)
{
    OwnValues.X = x;
    OwnValues.Y = y;
    OwnValues.Z = z;
}

} // namespace ssx::online::ssx1::ride
