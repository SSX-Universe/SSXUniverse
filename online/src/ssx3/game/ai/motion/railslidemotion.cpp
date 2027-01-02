// Copied from SSX 3 (the decomp's src/ai/motion/railslidemotion.cpp).
#include "common.h"
#include "outside.h"
#include "eamath.h"
#include "ai/motion/railslidemotion.h"
#include "ai/riderhandler.h"
#include "intersect/riderspheretree.h"
#include "intersect/worldinttypes.h"
#include "intersect/worldrider.h"
#include "intersect/overlaplist.h"
#include "intersect/intersectinfo.h"
#include "object/instancenode.h"
#include "object/spline3d.h"
#include "animation/animmodel.h"
#include "path/pathsys.h"

namespace ssx::online::ssx3::game {

void cRailslideMotion::gainFocus(eMotionState prev)
{
    doLeanPoseAdjust(Orientation);
    updateOrientationImplicit();
    // Retail reloads the cRider pointer once per slider; a local per reset reproduces that.
    {
        cRider* rider = this;
        rider->Lean.Terminus = 0.0f;
        rider->Lean.Value = 0.0f;
        rider->Lean.Rate = 0.0f;
    }
    {
        cRider* rider = this;
        rider->TiltBwd.Terminus = 0.0f;
        rider->TiltBwd.Value = 0.0f;
        rider->TiltBwd.Rate = 0.0f;
    }
    {
        cRider* rider = this;
        rider->HandplantTilt.Terminus = 0.0f;
        rider->HandplantTilt.Value = 0.0f;
        rider->HandplantTilt.Rate = 0.0f;
    }
    RailLeanAngle = 0.0f;
    RailTime = 0.0f;
    RailOffCenter = 0.0f;
    SpinAngVel = 0.0f;
    {
        cRider* rider = this;
        rider->RailBoardTolScale.Terminus = 0.0f;
        rider->RailBoardTolScale.Rate = 3.0f * TICK_DT;
    }
    ForceNaturalAir = false;
    CrookedSlideAngle = 0.0f;
    PrevPos = Orientation.P;
    StuckSec = 0.0f;
}

void cRailslideMotion::setCrookedAngle(const t4Vector& railNorm)
{
    t4Vector upNorm = getRailUpNorm(railNorm);
    t4Vector sideNorm = upNorm % railNorm;
    CrookedSlideAngle = EA::Math::fATan2(getFront() * sideNorm, getFront() * railNorm);
    CrookedSlideAngle = bracket(-deg2rad(45.0f), CrookedSlideAngle, deg2rad(45.0f));
}

// Moves the rider one frame along the rail under the board: holds it on the rail, pulls or pushes it sideways by
// the lean input, leans it into the rail pose and aligns it. With no board contact the rider is pushed away from
// the rail instead.
// 99.65% with an extra stack copy of the contact point. See docs/problematic_functions.md.
void cRailslideMotion::step()
{
    if (getControlState() == CS_UberGrind) {
        CrookedSlideAngle = 0.0f;
    }
    float speed = ~Velocity;
    if (TerminalVelocity < speed) {
        Velocity *= TerminalVelocity / speed;
    }
    float dt = TimeWarp * TICK_DT;
    ForceNaturalAir = true;
    RidingFlexRail = false;
    const t4Vector& boardPos = AnimModel->getSkelPose()[BoardRootSkelIndex].P;
    tIntersectInfo info;
    if (OverlapList->splineIntersect(boardPos, &info, 1, 300.0f)) {
    if (info.Inst && info.Inst->m_pActiveNode && info.Inst->m_pActiveNode->isFlexRail()) {
        RidingFlexRail = true;
    }
    if (info.Spline) {
        SplineID = info.Spline->m_RID;
    } else {
        SplineID = tResourceID::Invalid();
    }
    if (info.Inst && info.Inst->m_pActiveNode) {
        info.Inst->m_pActiveNode->updateIntersectInfo(info);
    }
    SurfaceType = static_cast<eSurfaceType>(info.Stype);
    SurfacePos = t4Vector(info.Ipos);
    GroundVelocity = info.Ivel;
    float relSpeed = 0.5f;
    float speedNow = ~Velocity;
    if (!(speedNow < kph2cps(20.0f))) {
        relSpeed = speedNow * (1.0f / kph2cps(40.0f));
    }
    float relSpeedSq = relSpeed * relSpeed;
    if (RailTime < 0.6f) {
        RailBoardTolScale.Value = 2.0f;
    }

    if (isRailBoardIntersect(info.Ipos, info.Inorm)) {
        ForceNaturalAir = false;
        RailTime += dt;
        t4Vector relVel = Velocity - GroundVelocity;
        float along = relVel * info.Inorm;
        if (along < 0.0f) {
            along = -along;
            info.Inorm *= -1.0f;
        }
        RailNorm = info.Inorm;

        // Snap the height toward the rail and turn the velocity onto it.
        t4Vector offset = info.Ipos - boardPos;
        float maxSnap = dt * 1000.0f;
        float sideOffset = getSide() * offset;
        float upOffset = bracket(-maxSnap, offset * getUp(), maxSnap);
        Orientation.P += getUp() * upOffset;
        t4Vector railVel = info.Inorm * along;
        float blend = dt * 30.0f;
        if (port_tick_scale != 1.0f) { // PORT: half the way per 60 Hz update, so as not to lag more on a curve
            blend = tickPart(ps2_min(TimeWarp * 0.5f, 1.0f));
        }
        float relSpeedWas = ~relVel;
        relVel = railVel * blend + relVel * (1.0f - blend);
        float relSpeedNow = ~relVel;
        if (relSpeedNow > 0.001f) {
            relVel *= relSpeedWas / relSpeedNow;
        }
        Velocity = relVel + GroundVelocity;

        static t4Vector gravity(0.0f, 0.0f, -980.0f, 0.0f);
        t4Vector accel = info.Inorm * (gravity * info.Inorm) - railVel * 0.0f;
        if (BoostWarp > 0.0f) {
            accel += info.Inorm * (BoostWarp * (along > 0.0f ? 2450.0f : -2450.0f));
        }
        if (info.Inst && info.Inst->m_pActiveNode) {
            info.Inst->m_pActiveNode->applyForce(info, gravity - railVel * 0.0f);
        }
        Velocity += accel * dt;
        Orientation.P += Velocity * dt;

        // Slide sideways by the lean input, with a drift that pulls back to the rail early on or on steep rails
        // and otherwise pushes outward.
        float turnRate = bracket(0.5f, relSpeed, 2.0f) * 180.0f;
        float slide = (getUp().z < 0.0f ? -RailBalance.Value : RailBalance.Value) * turnRate;
        bool steep = EA::Math::fAbs(info.Inorm.z) > 0.92f;
        float drift;
        if (RailTime < 0.6f || steep) {
            drift = -5.0f;
        } else {
            drift = 0.3f;
            if (RailslideMode == kRSM_FS || RailslideMode == kRSM_BS) {
                drift = 1.8f;
            }
            bool doubled = info.Spline && (info.Spline->m_iFlags & 4);
            if (doubled) {
                drift += drift;
            } else if (EA::Math::fAbs(sideOffset) < 2.5f) {
                drift = ps2_min(drift, -1.0f);
            }
            drift *= 1.0f / (static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                                     ->getBalanceAttrib(AIIndex, mForcedAttribLevel) *
                                 1.650076150894165f +
                             1.0f);
        }
        float driftOffset = sideOffset;
        if (drift >= 0.0f) {
            driftOffset = bracket(-20.0f, sideOffset, 20.0f);
        }
        slide -= driftOffset * (drift * bracket(1.0f, 1.0f / relSpeedSq, 4.0f));
        bool upsideDown = getUp().z < 0.0f && EA::Math::fAbs(sideOffset) < 20.0f;
        if (upsideDown) {
            if (sideOffset > 0.0f) {
                slide = ps2_min(slide, -360.0f);
            } else {
                slide = ps2_max(slide, 360.0f);
            }
        }
        Orientation.P += getSide() * (slide * dt);

        // ONLINE: the other games' rails bend far more tightly than this one's, and turning half the way there an update let
        // riders slide off outwards without doing anything. There they go round the bend with the rail; only what they lean,
        // and the drift, moves them across it. Not round a corner, nor over to another rail, nor past the rail's end.
        if (info.Spline && (info.Spline->m_iFlags & tSplineRecord::kAnotherGames)) {
            t4Vector there = boardPos + getUp() * upOffset + Velocity * dt;
            tIntersectInfo next;
            if (OverlapList->splineIntersect(there, &next, 1, 300.0f) && next.Spline && SplineID == tResourceID(next.Spline->m_RID)) {
                if (next.Inorm * info.Inorm < 0.0f) {
                    next.Inorm *= -1.0f;
                }
                if (next.Inorm * info.Inorm > 0.9f && std::abs((next.Ipos - there) * next.Inorm) < 10.0f) {
                    Orientation.P += getSide() * (getSide() * (next.Ipos - there) - sideOffset);
                    Velocity = next.Inorm * ~Velocity;
                }
            }
        }

        // Lean into the rail pose.
        float leanTarget;
        float crooked;
        if (RailslideMode == kRSM_FS || RailslideMode == kRSM_BS) {
            float offCenter = bracket(-1.0f, sideOffset * (1.0f / 70.0f), 1.0f);
            RailOffCenter = offCenter;
            leanTarget = offCenter * deg2rad(30.0f);
            crooked = bracket(-deg2rad(40.0f), CrookedSlideAngle, deg2rad(40.0f));
        } else {
            float offCenter = bracket(-1.0f, sideOffset * (1.0f / 30.0f), 1.0f);
            RailOffCenter = offCenter;
            leanTarget = offCenter * deg2rad(20.0f);
            crooked = bracket(-deg2rad(20.0f), CrookedSlideAngle, deg2rad(20.0f));
        }
        if (getUp().z < 0.0f) {
            leanTarget = -leanTarget;
        }
        RailLeanAngle = rateslide(RailLeanAngle, leanTarget, dt * 300.0f);
        float sinLean;
        float cosLean;
        EA::Math::fSinCos(RailLeanAngle, sinLean, cosLean);
        t4Vector upNorm = getRailUpNorm(info.Inorm);
        GroundNormal = upNorm;
        t4Vector sideNorm = upNorm % info.Inorm;
        t4Vector leanUp = upNorm * cosLean + sideNorm * sinLean;
        float sinCrooked;
        float cosCrooked;
        EA::Math::fSinCos(crooked, sinCrooked, cosCrooked);
        t4Vector crookedSide = sideNorm * cosCrooked - info.Inorm * sinCrooked;
        t4Vector axis = !(crookedSide % leanUp);
        float facing = (axis * getFront()) * 0.5f + 0.5f;
        alignRiderAxis(leanUp, axis, (facing * 15.0f + (1.0f - facing)) * TimeWarp, 10000000000.0f);
    } else {
        // Push the rider off the rail, away from it.
        t4Vector away = boardPos - info.Ipos;
        t4Vector push;
        float distance = ~away;
        if (distance < 0.001f) {
            push = info.Inorm;
        } else {
            push = away / distance;
            if (EA::Math::fAbs(push * info.Inorm) > 0.5f) {
                push = info.Inorm;
            }
        }
        float into = Velocity * push;
        if (into < 0.0f) {
            float speedNow = ~Velocity;
            if (speedNow < 0.001f) {
                push = info.Inorm;
            } else {
                t4Vector sideways = push - Velocity * (into / speedNow);
                float sidewaysLen = ~sideways;
                if (sidewaysLen > 0.001f) {
                    push = sideways / sidewaysLen;
                } else {
                    push = Velocity / speedNow;
                }
            }
        }
        Velocity += push * kph2cps(10.0f);
    }
    }
    updateOrientationImplicit();
}

// 97.34%, see docs/problematic_functions.md: the vector subtract loads ZAxis differently.
t4Vector cRailslideMotion::getRailUpNorm(const t4Vector& railNorm)
{
    float sinLean;
    float cosLean;
    EA::Math::fSinCos(RailLeanAngle, sinLean, cosLean);

    t4Vector upNorm;
    bool isSteep = EA::Math::fAbs(railNorm.z) > 0.92f;
    if (!isSteep) {
        upNorm = !(t4Vector::ZAxis - railNorm * railNorm.z);
        if (upNorm * getUp() < 0.0f) {
            upNorm *= -1.0f;
        }
    } else {
        t4Vector sideNorm = !(getUp() % railNorm);
        t4Vector perpNorm = railNorm % sideNorm;
        upNorm = perpNorm * cosLean - sideNorm * sinLean;
    }
    return upNorm;
}

// Collides the rider on the rail with the world, then lifts off if a natural air was forced and holds the speed
// under TerminalVelocity.
void cRailslideMotion::resolve()
{
    updateBoundBox(0);
    if (ForceNaturalAir) {
        RailBalance.RateSlide(0.0f, TICK_DT * 2.0f);
        applyJumpPop(-1.0f);
    }
    // The spheres that collide during each uber grind (the PSP build also has a table for skis).
    const unsigned int uberGrindMasks[4] = {0x141, 0x16, 2, 2};
    if (getControlState() == CS_UberGrind) {
        SphereTree->SetSphereMask(uberGrindMasks[RiderHandler->getCurrentGrind()]);
    } else {
        SphereTree->SetSphereMask(0x16);
    }
    checkObjectCollisions(0);
    SphereTree->SetSphereMask(3);
    checkTerrainCollisions();
    SphereTree->ClearSphereMask();
    checkOpponentCollisions();
    if (ForceNaturalAir && getMotionState() == MS_Railslide) {
        setMotionState(MS_Air);
        gSSXAudio->Lift(this);
    }
    float speed = ~Velocity;
    if (TerminalVelocity < speed) {
        Velocity *= TerminalVelocity / speed;
    }
}

// Pushes the rider on the rail out of terrain it runs into, sliding along the ground rather than off it, and bounces
// its velocity off the terrain. A rider held in place for half a second is sent along its front at 40 km/h.
void cRailslideMotion::checkTerrainCollisions()
{
    if (getControlState() == CS_Reset) {
        return;
    }
    tIntersectInfo info;
    cWorldRider test(SphereTree, !isHuman());
    float depth = OverlapList->terrainIntersect(test, info, WallHint);
    if (depth < 0.0f) {
        return;
    }
    float ground = GroundNormal * info.Inorm;
    if (ground < -0.9999f) {
        return;
    }
    if (ground < 0.0f) {
        info.Inorm = !(info.Inorm - GroundNormal * ground);
    }
    t4Vector push = info.Inorm * 1.1f * depth;
    moveFromCollision(push);
    updateOrientationImplicit();
    t4Vector moved = PrevPos - Orientation.P;
    PrevPos = Orientation.P;
    if (tickStep(2.0f) < ~moved) {
        StuckSec = 0.0f;
    } else {
        StuckSec += TICK_DT;
        if (0.5f < StuckSec) {
            const t4Vector& front = getFront();
            float stuckSpeed = 1111.1111f; // kph2cps(40) in the PSP build
            float into = front * info.Inorm;
            if (into < -0.999f) {
                Velocity = front * stuckSpeed;
            } else {
                t4Vector dir = front - info.Inorm * into;
                Velocity = !dir * stuckSpeed;
            }
        }
    }
    float speed = info.Inorm * -1.0f * Velocity;
    if (speed < 0.0f) {
        return;
    }
    t4Vector direct = !Velocity;
    float bounce = speed * 0.5f < 27.777779f ? 27.777779f : speed * 0.5f; // kph2cps(1) in the PSP build
    Velocity += info.Inorm * (speed + bounce);
    tCollideInfo collide;
    collide.Pos = info.Ipos;
    collide.Direct = direct;
    collide.Reflect = info.Inorm;
    collide.Vel = bounce;
    reactToCollision(collide, static_cast<eSurfaceType>(info.Stype));
}

void cRailslideMotion::loseFocus(eMotionState next)
{
    {
        cRider* rider = this;
        float value = -0.25f;
        rider->RailBoardTolScale.Terminus = value;
        rider->RailBoardTolScale.Value = value;
        rider->RailBoardTolScale.Rate = 0.0f;
    }
    {
        cRider* rider = this;
        rider->RailBoardTolScale.Terminus = 1.0f;
        rider->RailBoardTolScale.Rate = 2.0f * TICK_DT;
    }
    RidingFlexRail = false;
}

} // namespace ssx::online::ssx3::game
