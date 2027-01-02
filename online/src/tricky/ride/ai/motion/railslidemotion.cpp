// Copied from SSX Tricky's decomp (ai/motion/railslidemotion.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "ai/boarderhandler.h"
#include "math/eamath.h"
#include "math/quat.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
static inline float least(float a, float b)
{
    return a < b ? a : b;
}

void cRailSlideMotion::gainFocus(int previous)
{
    RailLeanAngle = 0.0f;
    RailTime = 0.0f;
    RailBoardTolScale.RateSlide(0.0f, 1.6666666f);
}

void cRailSlideMotion::loseFocus(int next)
{
    cBoarder* rider = this;
    rider->RailBoardTolScale.set(-0.25f);
    rider->RailBoardTolScale.RateSlide(1.0f, 1.6666666f);
}

// Moves the rider one frame along the rail, or away from it when they're too far off.
void cRailSlideMotion::resolve()
{
    bool onRail = false;
    float time = TimeWarp * TICK_DT;
    tIntersectInfo info;
    t4Vector direction = !Velocity;
    const t4Vector& boardPos = BoardMatrix.getOffset();
    const t4Vector& side = BoardMatrix.getXAxis();
    const t4Vector& front = BoardMatrix.getYAxis();
    const t4Vector& up = BoardMatrix.getZAxis();
    if (splineIntersect(&gCourseData, boardPos, direction, &info)) {
        SurfaceType = info.Stype;
        SurfacePos = info.Ipos;
        if (direction * info.Inorm < 0.0f) {
            info.Inorm *= -1.0f;
        }
        float relSpeed;
        float speed = ~Velocity;
        if (speed < kph2cps(20.0f)) {
            relSpeed = 0.5f;
        } else {
            relSpeed = speed * 0.00090000004f;
        }
        t4Vector offset = info.Ipos - boardPos;
        float relSpeedSq = relSpeed * relSpeed;
        t4Vector foot = offset;
        foot += front * -30.0f;
        float sideDistance = side * foot;
        float frontDistance = front * foot;
        float upDistance = up * foot;
        float scale = RailBoardTolScale.X;
        if (RailTime < 0.6f) {
            RailBoardTolScale.X = 1.0f;
            scale = 1.0f;
        }
        float maxSide = scale * 150.0f + (1.0f - scale) * 80.0f;
        float maxFront = scale * 50.0f + (1.0f - scale) * 50.0f;
        float maxUp = scale * 50.0f + (1.0f - scale) * 30.0f;
        if (info.Reach > 0.0f) { // ONLINE: SSX 3's rails are as thick as that
            maxUp = info.Reach;
            if (RailTime < 0.6f) { // they may have come onto it with either end of the board (reachesRail)
                maxFront = maxUp = maxSide;
            }
        }
        if (EA::Math::fAbs(sideDistance) < maxSide && EA::Math::fAbs(frontDistance) < maxFront &&
            EA::Math::fAbs(upDistance) < maxUp) {
            float sideOffset = Side * offset;
            onRail = true;
            RailTime += time;

            // Snap the height toward the rail and turn the velocity onto it.
            float upOffset = bracket(tickStep(-8.333333f), offset * Up, tickStep(8.333333f));
            Position += scaled(Up, upOffset);
            float along = Velocity * info.Inorm;
            t4Vector railVelocity = scaled(info.Inorm, along);
            float blend = time * 30.0f;
            if (port_tick_scale != 1.0f) { // PORT: half the way per 60 Hz update, so as not to lag more on a curve
                blend = tickPart(least(TimeWarp * 0.5f, 1.0f));
            }
            Velocity = scaled(railVelocity, blend) + scaled(Velocity, 1.0f - blend);

            static t4Vector gravity(0.0f, 0.0f, -980.0f, 0.0f);
            t4Vector accel = info.Inorm * (gravity * info.Inorm) - scaled(railVelocity, 0.0f);
            if (BoostWarp > 0.0f) {
                accel += scaled(info.Inorm, BoostWarp * (along > 0.0f ? 2450.8232f : -2450.8232f));
            }
            Velocity += accel * time;
            Position += Velocity * time;

            // Slide sideways by the lean, with a drift that pulls back to the rail early on or on steep rails and
            // otherwise pushes outward.
            float turnRate = bracket(0.5f, relSpeed, 2.0f) * 145.07674f;
            float slide = (Up.Vector.Z < 0.0f ? Lean.X : -Lean.X) * turnRate;
            bool steep = EA::Math::fAbs(info.Inorm.Vector.Z) > 0.92f;
            float drift;
            if (RailTime < 0.6f || steep) {
                drift = -5.0f;
            } else {
                drift = 1.8153523f;
            }
            if (EA::Math::fAbs(sideOffset) < 2.5000005f) {
                drift = -1.0f < drift ? -1.0f : drift;
            }
            float pull = drift * bracket(1.0f, 1.0f / relSpeedSq, 4.0f);
            float driftOffset = sideOffset;
            if (drift >= 0.0f) {
                driftOffset = bracket(-20.0f, sideOffset, 20.0f);
            }
            slide -= driftOffset * pull;
            if (Up.Vector.Z < 0.0f && EA::Math::fAbs(sideOffset) < 20.0f) {
                if (sideOffset > 0.0f) {
                    slide = -290.15347f < slide ? -290.15347f : slide;
                } else {
                    slide = slide < 290.15347f ? 290.15347f : slide;
                }
            }
            Position += scaled(Side, slide * time);

            // ONLINE: SSX 3's rails are trunks and pipes of up to a metre across, with long bends: riders go round those with the rail
            // instead of sliding off outwards, and only what they lean, and the drift, moves them across it.
            if (info.Reach > 0.0f) {
                t4Vector there = boardPos + scaled(Up, upOffset) + Velocity * time;
                tIntersectInfo next;
                if (splineIntersect(&gCourseData, there, direction, &next)) {
                    if (next.Inorm * info.Inorm < 0.0f) {
                        next.Inorm *= -1.0f;
                    }
                    t4Vector ahead = next.Ipos - info.Ipos - Velocity * time;
                    if (next.Inorm * info.Inorm > 0.9f && ~ahead < info.Reach &&
                        EA::Math::fAbs((next.Ipos - there) * next.Inorm) < 10.0f) { // not round a corner, over to another rail or past its end
                        Position += scaled(Side, Side * (next.Ipos - there) - sideOffset);
                        Velocity = scaled(next.Inorm, ~Velocity);
                    }
                }
            }

            // Lean with the distance from the rail.
            float lean;
            if (RailslideMode == kRSM_FS || RailslideMode == kRSM_BS) {
                lean = sideOffset * deg2rad(40.0f) * 0.0125f;
            } else {
                lean = sideOffset * deg2rad(20.0f) * (1.0f / 30.0f);
            }
            if (Up.Vector.Z < 0.0f) {
                lean = -lean;
            }
            RailLeanAngle = rateslide(RailLeanAngle, lean, 5.0f);
            float sine;
            float cosine;
            fSinCos(RailLeanAngle, &sine, &cosine);
            t4Vector upNormal;
            if (!steep) {
                upNormal = !(t4Vector(0.0f, 0.0f, 1.0f, 0.0f) - info.Inorm * info.Inorm.Vector.Z);
                if (upNormal * Up < 0.0f) {
                    upNormal *= -1.0f;
                }
            } else {
                t4Vector sideways = !(Up % info.Inorm);
                t4Vector upward = info.Inorm % sideways;
                upNormal = scaled(upward, cosine) - scaled(sideways, sine);
            }
            GroundNormal = upNormal;
            t4Vector sideNormal = upNormal % info.Inorm;
            t4Vector leanUp = scaled(upNormal, cosine) + scaled(sideNormal, sine);
            tquat rotation;
            identity(rotation);
            rotation.prerotateto(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), leanUp);
            t4Vector ahead(0.0f, 1.0f, 0.0f, 0.0f);
            rotation.prerotateto(rotation.xform(ahead), info.Inorm);
            Rotation = slerp(Rotation, rotation, tickPart(1.0f / 12.0f));
            updateOrientationImplicit();
        } else {
            // Push the rider off the rail, away from it.
            t4Vector push = !offset;
            if (EA::Math::fAbs(push * info.Inorm) > 0.5f) {
                push = info.Inorm;
            }
            if (Velocity * push < 0.0f) {
                t4Vector heading = !Velocity;
                push = !(push - heading * (push * heading));
            }
            Velocity -= scaled(push, kph2cps(10.0f));
        }
    }
    if (!onRail) {
        Lean.clear();
        flagEventBoostPowerUp(RiderMetrix.evTakeoff(IsRidingFakie != Entry->IsGoofy, RailslideMode, 0, 0));
        endRailslide();
        playJumpAnim();
        setMotionState(MS_Air);
        cSpinControlState& spin = *Handler;
        spin.SpinSpeed = 0.0f;
        spin.FlipSpeed = 0.0f;
        spin.IsLateSpin = false;
        setControlState(CS_Spin);
    } else {
        SphereTree.sphMask = 3; // the body and the head
        checkObjectCollisions();
        checkTerrainCollision();
        SphereTree.sphMask = 0xFFFFFFFF;
    }
}

} // namespace ssx::online::tricky::ride
