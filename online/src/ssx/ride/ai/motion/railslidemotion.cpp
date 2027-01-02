// Copied from SSX (2000)'s decomp (ai/motion/railslidemotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "math/eamath.h"
#include "math/quat.h"
#include "ai/riderplayer.h"
#include "ai/riderscore.h"
#include "intersect/intersect.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
static inline float least(float a, float b)
{
    return a < b ? a : b;
}

// How far he may lean before he falls: more when he slides across the rail.
void cRailSlideMotion::gainFocus(int previous)
{
    bool isShort = RailslideMode != kRSM_FS && RailslideMode != kRSM_BS;
    if (isShort) {
        cRailSlideMotionState::RailLeanAngle = 40.0f;
    } else {
        cRailSlideMotionState::RailLeanAngle = 103.0f;
    }
    RailTime = 0.0f;
}

// 99.2% (4 bytes short): only float registers differ (the reach and grip values, one product, the sine's argument).
// Descriptive name: makes it no rotation. An inline of the original, inferred: retail makes the zeros and the address again
// after the call, as after an inline function.
static inline tquat& identityRotation(tquat& q)
{
    q.set(1.0f, 0.0f, 0.0f, 0.0f);
    return q;
}

// Moves the rider one frame along the rail: keeps him on it, pushes him along and balances him, or lets him off.
void cRailSlideMotion::resolve()
{
    tIntersectInfo info;
    float time = TimeWarp * TICK_DT;
    t4Vector direction = Velocity / Speed;
    bool onRail = false;
    if (findRailCrossing(&gCourseData, Position, direction, &info)) {
        SurfaceType = info.Stype;
        if (direction * info.Inorm < 0.0f) {
            info.Inorm *= -1.0f;
        }
        SurfacePos = info.Ipos;
        float grip = Speed < 555.55554f ? 0.5f : Speed * (0.5f / 555.55554f);
        bool isShort = RailslideMode != kRSM_FS && RailslideMode != kRSM_BS;
        float reach = 103.0f;
        float grip2 = grip * grip;
        if (isShort) {
            reach = 40.0f;
        }
        if (reach < info.Reach) { // ONLINE: SSX 3's rails are as thick as that
            reach = info.Reach;
        }
        t4Vector toRail = info.Ipos - Position;
        float side = toRail * Side;
        if (EA::Math::fAbs(side) < reach) {
            onRail = true;
            RailTime += time;
            float along = bracket(tickStep(-8.333333f), toRail * Up, tickStep(8.333333f));
            Position += Up * along;
            float blend = time * 30.0f;
            if (port_tick_scale != 1.0f) { // PORT: half the way per 60 Hz update, so as not to lag more on a curve
                blend = tickPart(TimeWarp * 0.5f < 1.0f ? TimeWarp * 0.5f : 1.0f);
            }
            float speedAlong = Velocity * info.Inorm;
            t4Vector railVelocity = info.Inorm * speedAlong;
            Velocity = railVelocity * blend + Velocity * (1.0f - blend);

            static t4Vector gravity(0.0f, 0.0f, -980.0f, 0.0f);
            t4Vector accel = info.Inorm * (gravity * info.Inorm) - railVelocity * 0.0f;
            if (0.0f < BoostWarp) {
                accel += info.Inorm * (BoostWarp * (0.0f < speedAlong ? 2500.0f : -2500.0f));
            }
            Velocity += accel * time;
            Position += Velocity * time;

            float balance = bracket(0.5f, grip, 2.0f) * 186.786316f;
            float push = (Up.Vector.Z < 0.0f ? Lean.X : -Lean.X) * balance;
            bool steep = 0.92f < EA::Math::fAbs(info.Inorm.Vector.Z);
            float rate;
            if (RailTime < 0.6f || steep) {
                rate = -5.0f;
            } else {
                rate = 1.81535232f;
            }
            if (isShort && EA::Math::fAbs(side) < 3.0f) {
                rate = -0.2f < rate ? -0.2f : rate;
            }
            float scale = bracket(1.0f, 1.0f / grip2, 4.0f);
            float amount = side;
            scale = rate * scale;
            if (0.0f <= rate && !isShort) {
                if (side < 0.0f) {
                    amount = side < -20.0f ? side : -20.0f;
                } else {
                    amount = 20.0f < side ? side : 20.0f;
                }
            }
            push -= amount * scale;
            Position += Side * (push * time);

            // ONLINE: SSX 3's rails are trunks and pipes of up to a metre across, with long bends: riders go round those with the rail
            // instead of sliding off outwards, and only what they lean, and the drift, moves them across it.
            if (info.Reach > 0.0f) {
                t4Vector there = info.Ipos - toRail + Up * along + Velocity * time;
                tIntersectInfo next;
                if (findRailCrossing(&gCourseData, there, direction, &next)) {
                    if (next.Inorm * info.Inorm < 0.0f) {
                        next.Inorm *= -1.0f;
                    }
                    t4Vector ahead = next.Ipos - info.Ipos - Velocity * time;
                    if (next.Inorm * info.Inorm > 0.9f && ~ahead < info.Reach &&
                        EA::Math::fAbs((next.Ipos - there) * next.Inorm) < 10.0f) { // not round a corner, over to another rail or past its end
                        Position += Side * (Side * (next.Ipos - there) - side);
                        Velocity = next.Inorm * ~Velocity;
                    }
                }
            }

            float sine;
            float cosine;
            fSinCos(side * 0.261799395f / cRailSlideMotionState::RailLeanAngle, &sine, &cosine);
            t4Vector normal;
            if (!steep) {
                normal = !(t4Vector(0.0f, 0.0f, 1.0f, 0.0f) - info.Inorm * info.Inorm.Vector.Z);
                if (normal * Up < 0.0f) {
                    normal *= -1.0f;
                }
            } else {
                t4Vector tangent = !(Up % info.Inorm);
                t4Vector upward = info.Inorm % tangent;
                normal = upward * cosine - tangent * sine;
            }
            GroundNormal = normal;
            t4Vector across = normal % info.Inorm;
            t4Vector facing = normal * cosine + across * sine;
            tquat rotation;
            identityRotation(rotation);
            rotation.prerotateto(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), facing);
            t4Vector ahead(0.0f, 1.0f, 0.0f, 0.0f);
            rotation.prerotateto(rotation.xform(ahead), info.Inorm);
            Rotation = slerp(Rotation, rotation, tickPart(1.0f / 12.0f));
            updateOrientationImplicit();
        } else {
            Velocity -= Side * (side * 1.81535232f);
        }
        Speed = ~Velocity;
    }
    if (!onRail) {
        bool fakie = IsRidingFakie != Entry->Goofy;
        flagEventBoostPowerUp(getScoring()->evTakeoff(fakie, RailslideMode, 0, 0));
        endRailslide();
        AirCycle.set(1.0f - Crouch.X);
        RiderAnim->playRailDismount();
        setMotionState(MS_Air);
        setControlState(CS_Air);
    } else {
        SphereTree.setSphMask(3);
        checkObjectCollisions();
        checkTerrainCollision();
        SphereTree.setSphMask(0xFFFFFFFF);
    }
}

} // namespace ssx::online::ssx1::ride
