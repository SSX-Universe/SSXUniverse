// Copied from SSX 3 (the decomp's src/ai/motion/wipeoutmotion.cpp).
#include "common.h"
#include "outside.h"
#include "eamath.h"
#include "ai/motion/wipeoutmotion.h"
#include "ai/airpredictor.h"
#include "intersect/riderspheretree.h"
#include "animation/animmodel.h"
#include "object/instancenode.h"
#include "world/worldcache.h"
#include "intersect/worldinttypes.h"
#include "intersect/worldrider.h"
#include "intersect/overlaplist.h"
#include "intersect/intersectinfo.h"
#include "ai/riderhandler.h"
#include "bx/bxutil.h"
#include "intersect/bxnash.h"
#include "util/surfprop.h"
#include "ai/rideranim.h"

namespace ssx::online::ssx3::game {

cWipeoutMotion::cWipeoutMotion() : BoardSphereTree(0)
{
}

cWipeoutMotion::~cWipeoutMotion()
{
    delete BoardSphereTree;
}

// Starts a wipeout: on the ground the speed into the ground is removed, otherwise the rider is launched into the air.
void cWipeoutMotion::gainFocus(eMotionState prev)
{
    if (!BoardSphereTree) {
        BoardSphereTree = new cRiderSphereTree;
    }
    BoardIntersectBox.MinPoint = Orientation.P;
    BoardIntersectBox.MaxPoint = Orientation.P;
    if (prev == MS_Ground) {
        Velocity -= GroundNormal * (Velocity * GroundNormal);
        WipeoutMotionState = kWMS_Ground;
    } else {
        WipeoutMotionState = kWMS_Air;
        AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, 3333.3335f);
    }
    ForceNaturalAir = false;
    SpinAngVel = 0.0f;
    FlipAngVel = 0.0f;
}

void cWipeoutMotion::throwItem(const t4Vector& velocity, const t4Vector& angVelocity, const tPose& orientation)
{
    BoardOrientation = orientation;
    UseBoardOrientation = true;
    BoardAngVelocity = angVelocity;
    BoardVelocity = velocity;
    if (WipeoutMotionState == kWMS_Ground) {
        BoardVelocity -= GroundNormal * (GroundNormal * velocity);
    }
}

void cWipeoutMotion::throwRider(const t4Vector& velocity, const t4Vector& angVelocity)
{
    RiderAngVelocity = angVelocity;
    Velocity = velocity;
    if (WipeoutMotionState == kWMS_Ground) {
        Velocity -= GroundNormal * (GroundNormal * velocity);
    } else {
        AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, 3333.3335f); // kph2cps(120) in the PSP build
    }
    ForceNaturalAir = false;
}

void cWipeoutMotion::step()
{
    stepItemMotion();
    if (WipeoutMotionState == kWMS_Ground) {
        stepGroundMotion();
    } else {
        stepAirMotion();
    }
}

void cWipeoutMotion::resolve()
{
    resolveItemMotion();
    if (WipeoutMotionState == kWMS_Ground) {
        resolveGroundMotion();
    } else {
        resolveAirMotion();
    }
}

void cWipeoutMotion::loseFocus(eMotionState next)
{
}

// (Descriptive name. The PSP moved this code into cYardsaleItem::stepMotion(float) in ai/yardsale.cpp.)
// Moves the loose board: its velocity with gravity and a little drag (capped at kph2cps(120)), and its rotation by
// its spin, which slowly dies away.
void cWipeoutMotion::stepItemMotion()
{
    if (!UseBoardOrientation) {
        return;
    }
    float timeStep = TimeWarp * TICK_DT;
    BoardOrientation.P += BoardVelocity * timeStep;
    BoardVelocity += t4Vector(BoardVelocity.x * -0.2f, BoardVelocity.y * -0.2f, -1800.0f, 0.0f) * timeStep;
    float speed = ~BoardVelocity;
    if (speed > 3333.3335f) { // kph2cps(120)
        BoardVelocity *= 3333.3335f / speed;
    }
    BoardAngVelocity *= 1.0f - timeStep * 0.5f;
    t4Vector step = reinterpret_cast<const tquat&>(BoardOrientation.Q).deriv(BoardAngVelocity) * timeStep;
    t4Vector& q = BoardOrientation.Q; // tquat::operator+= in the PSP build
    q.x += step.x;
    q.y += step.y;
    q.z += step.z;
    q.w += step.w;
    reinterpret_cast<tquat&>(BoardOrientation.Q).normalize();
}

// (Descriptive name. The PSP moved this code into cYardsaleItem::resolveMotion(cAnimModel*) in ai/yardsale.cpp.)
// Collides the loose board with the terrain: pushes it out, then either bounces it (spinning it at random when it
// has nearly stopped turning) or stops it where it lies.
void cWipeoutMotion::resolveItemMotion()
{
    if (!UseBoardOrientation) {
        return;
    }
    updateBoardSphereTree();
    tIntersectInfo info;
    cWorldRider test(BoardSphereTree, true);
    tBoundBox box(test.boxMin, test.boxMax);
    BoardIntersectBox = box;
    float depth = SSXApp->getGame()->getNash()->terrainIntersect(test, info, 0);
    if (depth < 0.0f) {
        return;
    }
    t4Vector push = 1.1f * info.Inorm * depth;
    BoardOrientation.P += push;
    BoardSphereTree->ApplyOffset(push);
    box = BoardIntersectBox; // not used again
    BoardIntersectBox.MinPoint += push;
    BoardIntersectBox.MaxPoint += push;
    float into = -info.Inorm * BoardVelocity;
    if (into >= 555.55554f || info.Inorm.z < 0.8f) { // kph2cps(20) in the PSP build
        // At least kph2cps(1); the PSP build evaluates the half twice, as here.
        float extra = into * 0.5f < 27.777779f ? 27.777779f : into * 0.5f;
        t4Vector bounce = info.Inorm * (into + extra);
        BoardVelocity += bounce;
        if (info.Inst) {
            cInstanceNode* node = info.Inst->m_pActiveNode;
            if (node) {
                node->applyForce(info, bounce * (static_cast<float>(SSXApp->getTimerHz()) * -0.05f));
            }
        }
        BoardAngVelocity *= 0.85f;
        if (~BoardAngVelocity < deg2rad(720.0f)) {
            float pitch = AIfrand(-EA::Math::kPi / 2.0f, EA::Math::kPi / 2.0f);
            float heading = AIfrand(-EA::Math::kPi, EA::Math::kPi);
            float sinPitch, cosPitch, sinHeading, cosHeading;
            EA::Math::fSinCos(pitch, sinPitch, cosPitch);
            EA::Math::fSinCos(heading, sinHeading, cosHeading);
            float rate = AIfrand(45.0f, 180.0f);
            t4Vector spin = t4Vector(cosPitch * sinHeading, cosPitch * cosHeading, sinPitch, 0.0f) * deg2rad(rate);
            BoardAngVelocity += spin;
        }
    } else {
        if (info.Inst) {
            cInstanceNode* node = info.Inst->m_pActiveNode;
            if (node) {
                node->applyForce(info, BoardVelocity * (static_cast<float>(SSXApp->getTimerHz()) * 0.05f));
            }
        }
        BoardVelocity = t4Vector::Zero;
        BoardAngVelocity = t4Vector::Zero;
    }
}

// Puts four spheres along the loose board, with a bounding sphere at its centre.
void cWipeoutMotion::updateBoardSphereTree()
{
    t4Vector points[4];
    float radii[4] = {20.0f, 20.0f, 20.0f, 20.0f};
    const tPose& pose = AnimModel->SkelPoses[BoardChildSkelIndex];
    float scale = AnimModel->ScaleVect.x;
    t4Vector axis = reinterpret_cast<const tquat&>(pose.Q).getXAxis() * scale;
    points[0] = pose.P + axis * 70.0f;
    points[1] = pose.P + axis * 30.0f;
    points[2] = pose.P - axis * 30.0f;
    points[3] = pose.P - axis * 70.0f;
    BoardSphereTree->Update(4, points, radii, pose.P, AnimModel->ScaleVect.x * 90.0f);
}

// Follows the predicted flight, turns the rider to line up with the landing, and damps the spin.
void cWipeoutMotion::stepAirMotion()
{
    float timeStep = TimeWarp * TICK_DT;
    AirPredictor->updateFlightPath(timeStep, Orientation.P, Velocity);
    if (AirPredictor->isSimDone()) {
        float timeLeft = AirPredictor->getAirTimeLeft();
        // Never divides by less than one tick (retail multiplies by 1 / (1 / 60) there).
        float blend = TimeWarp;
        if (timeLeft >= TICK_DT) {
            blend /= timeLeft;
        } else {
            blend *= 1.0f / TICK_DT;
        }
        alignRiderAxis(AirPredictor->getLandNormal(), AirPredictor->getLandVelocity(), blend,
                       TimeWarp * deg2rad(380.0f));
    }
    RiderAngVelocity *= 1.0f - timeStep * 1.5f;
    updateOrientationImplicit();
}

// Keeps the flying rider out of the terrain. Meeting the ground slowly enough lands the wipeout on it; otherwise the
// speed into the terrain is removed and a new flight is predicted.
void cWipeoutMotion::resolveAirMotion()
{
    tIntersectInfo info;
    cWorldRider test(SphereTree, !isHuman());
    float depth = OverlapList->terrainIntersect(test, info, WallHint);
    if (depth >= 0.0f) {
        tIntersectInfo ground;
        float height = intersectGround(ground, info.Inorm);
        float speed = 0.0f;
        float dist = 0.0f;
        if (height >= 0.4f) {
            speed = Velocity * ground.Inorm;
            dist = (Orientation.P - ground.Ipos) * ground.Inorm;
        }
        if (height >= 0.4f && speed <= 0.0f && dist <= 10.0f) {
            AirPredictor->land(Orientation.P, Velocity);
            RiderHandler->addLandingSpray(ground.Ipos, ground.Inorm, ground.Stype, speed);
            RiderHandler->impact(Velocity);
            GroundVelocity = ground.Ivel;
            GroundNormal = ground.Inorm;
            SurfaceType = static_cast<eSurfaceType>(ground.Stype);
            SurfacePos = ground.Ipos;
            SnowOffset = (Orientation.P - ground.Ipos) * GroundNormal;
            t4Vector push = GroundNormal * -speed;
            Velocity += push;
            if (ground.Inst) {
                cInstanceNode* node = ground.Inst->m_pActiveNode;
                if (node) {
                    node->applyForce(ground, -push * static_cast<float>(SSXApp->getTimerHz()));
                }
            }
            float below = (Orientation.P - ground.Ipos) * ground.Inorm;
            if (below < 0.0f) {
                moveFromCollision(ground.Inorm * -below);
            }
            WipeoutMotionState = kWMS_Ground;
        } else {
            t4Vector out = 1.1f * info.Inorm * depth;
            moveFromCollision(out);
            if (height < 0.0f || ground.Inorm * info.Inorm < 0.9f) {
                float into = info.Inorm * Velocity;
                if (into < 0.0f) {
                    Velocity -= info.Inorm * into;
                }
            }
            AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, 3333.3335f); // kph2cps(120) in the PSP build
        }
    }
    updateBoundBox(0);
    checkObjectCollisions(0);
    checkOpponentCollisions();
}

// Slides the fallen rider along the ground: spins the body towards the speed, slows the sideways slide by the
// surface's slip friction (much more when nearly stopped in a slide), applies gravity, then follows the ground or,
// on losing it, goes airborne. A reset surface resets the rider.
void cWipeoutMotion::stepGroundMotion()
{
    float timeStep = TimeWarp * TICK_DT;
    float angSpeed = ~RiderAngVelocity;
    float spin = angSpeed + (~Velocity * 0.0125f - angSpeed) * 5.0f * timeStep;
    if (angSpeed > 0.001f) {
        RiderAngVelocity *= spin / angSpeed;
    }

    const tSurfData* surf = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
    t4Vector relVel = Velocity - GroundVelocity;
    t4Vector normalPart = GroundNormal * (relVel * GroundNormal);
    t4Vector slide = relVel - normalPart;
    float slideSpeed = ~slide;
    float friction = cfmGraphEval(surf->SlipFriction, slideSpeed * 0.036f) * 3.0f + 1.5f; // cps2kph
    if (slideSpeed < 1111.1111f) { // kph2cps(40)
        if (UseBoardOrientation || RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlide ||
            RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_WSlideNoBoard) {
            float t = 1.0f - slideSpeed * (1.0f / 1111.1111f); // 1 / kph2cps(40)
            t = t * t;
            t = t * t;
            friction = t * 40.0f + (1.0f - t) * friction;
        }
    }
    friction *= bracket(0.0f, GroundNormal.z + 0.3f, 1.0f);
    if (friction > 1.0f / timeStep) {
        friction = 1.0f / timeStep;
    }

    t4Vector gravity = t4Vector::ZAxis * -1800.0f;
    t4Vector drag = slide * -friction;
    t4Vector force = gravity + drag;
    Orientation.P += Velocity * timeStep;
    Velocity += force * timeStep;
    float speed = ~Velocity;
    if (speed > 3333.3335f) { // kph2cps(120)
        Velocity *= 3333.3335f / speed;
    }
    t4Vector heading = !(getFront() + Velocity * (1.0f / 277.77777f)); // 1 / kph2cps(10)
    alignRiderAxis(GroundNormal, heading, TimeWarp * 2.0f, TimeWarp * deg2rad(380.0f));

    tIntersectInfo info;
    if (intersectGround(info, GroundNormal) >= 0.0f) {
        GroundVelocity = info.Ivel;
        GroundNormal = info.Inorm;
        SurfaceType = static_cast<eSurfaceType>(info.Stype);
        SurfacePos = info.Ipos;
        SnowOffset = (Orientation.P - info.Ipos) * GroundNormal;
        float depth = AnimModel->ScaleVect.x * surf->PowderDepth3G;
        float dist = (Orientation.P - info.Ipos) * info.Inorm;
        if (dist < -depth) {
            // Too deep: take out the speed into the ground and lift the rider to the powder depth.
            float groundSpeed = ~info.Ivel;
            float into = Velocity * info.Inorm;
            if (into < 0.0f) {
                Velocity -= info.Inorm * into;
            }
            Orientation.P -= info.Inorm * (dist + depth);
            RiderHandler->addLandingSpray(info.Ipos, info.Inorm, info.Stype, groundSpeed);
        } else if (dist < 0.0f) {
            // In the powder: push back out in proportion to the depth.
            float speed = ~Velocity;
            Velocity += GroundNormal * (timeStep * (dist * -2700.0f / depth - Velocity * GroundNormal));
            RiderHandler->addLandingSpray(info.Ipos, info.Inorm, info.Stype, speed);
        } else if (dist > 10.0f) {
            float into = Velocity * GroundNormal;
            if (into < 0.0f) {
                Velocity -= GroundNormal * into;
            }
            AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, 3333.3335f); // kph2cps(120)
            ForceNaturalAir = true;
        }
        if (info.Inst) {
            cInstanceNode* node = info.Inst->m_pActiveNode;
            if (node) {
                node->applyForce(info, (relVel - Velocity + GroundVelocity) / timeStep);
            }
        }
        if (SSXApp->getGame()->getSurfPropCache()->getSurfData(static_cast<eSurfaceType>(info.Stype))->IsResetSurface ||
            (info.Patch && tIntersectInfo::isPatchResetSurface(info.Patch->m_sSurfaceFlags))) {
            checkForReset(false, eAR_ResetSurface);
        }
    } else {
        AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, 3333.3335f); // kph2cps(120)
        ForceNaturalAir = true;
    }
    updateOrientationImplicit();
}

// Keeps the sliding rider out of the terrain and bounces the velocity off it; leaving the ground goes airborne.
void cWipeoutMotion::resolveGroundMotion()
{
    tIntersectInfo info;
    cWorldRider test(SphereTree, true);
    test.useRejectNormal = true;
    test.rejectNormal = GroundNormal;
    float depth = OverlapList->terrainIntersect(test, info, WallHint);
    if (depth >= 0.0f) {
        float dot = GroundNormal * info.Inorm;
        if (dot > -0.9999f) {
            if (dot < 0.0f) {
                info.Inorm = !(info.Inorm - GroundNormal * dot);
            }
            if (info.Inst) {
                cInstanceNode* node = info.Inst->m_pActiveNode;
                if (node) {
                    node->updateIntersectInfo(info);
                }
            }
            t4Vector push = 1.1f * info.Inorm * depth;
            moveFromCollision(push);
            t4Vector relVel = Velocity - info.Ivel;
            float speed = -info.Inorm * relVel;
            if (speed >= 0.0f) {
                float bounce = bracket(27.777779f, speed * 0.5f, 555.55554f); // kph2cps(1) and kph2cps(20)
                Velocity += info.Inorm * (speed + bounce);
            }
        }
    }
    updateBoundBox(0);
    checkObjectCollisions(0);
    checkOpponentCollisions();
    if (ForceNaturalAir) {
        ForceNaturalAir = false;
        WipeoutMotionState = kWMS_Air;
    }
    if (~Velocity < 50.0f) {
        Velocity = t4Vector::Zero;
    }
}

// Looks for the ground along the axis, 200 either side of the rider, and takes the patch hit.
float cWipeoutMotion::intersectGround(tIntersectInfo& info, const t4Vector& axis)
{
    cRider* rider = this;
    cWorldLine line(rider->Orientation.P - axis * 200.0f, rider->Orientation.P + axis * 200.0f, (30.0f + 200.0f) * 0.5f / 200.0f,
                    kIntPrecision_High);
    float depth = OverlapList->terrainIntersect(line, info, LineHint);
    if (depth >= 0.0f) {
        if (info.Patch) {
            PatchRID = info.Patch->m_RID;
            PatchUV.x = info.u;
            PatchUV.y = info.v;
            SurfaceFlags = info.Patch->m_sSurfaceFlags;
        } else {
            PatchRID.m_ID = 0xFFFFFFFF;
        }
        if (info.Inst) {
            cInstanceNode* node = info.Inst->m_pActiveNode;
            if (node) {
                node->updateIntersectInfo(info);
            }
        }
    }
    return depth;
}

} // namespace ssx::online::ssx3::game
