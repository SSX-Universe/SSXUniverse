// Copied from SSX 3 (the decomp's src/ai/motion/airmotion.cpp).
#include "common.h"
#include "ai/motion/airmotion.h"
#include "ai/rider.h"
#include "ai/airpredictor.h"
#include "ai/rideranim.h"
#include "ai/riderhandler.h"
#include "animation/animmodel.h"
#include "intersect/intersectinfo.h"
#include "intersect/overlaplist.h"
#include "intersect/riderspheretree.h"
#include "confman/cmai.h"
#include "confman/cmphysics.h"
#include "intersect/worldrider.h"
#include "intersect/worldinttypes.h"
#include "outside.h"
#include "object/instancenode.h"
#include "util/surfprop.h"
#include "eamath.h"
#include "world/worldcache.h"
#include "animation/animsequencer.h"
#include "bx/bxutil.h"
#include "wscript/wscriptman.h"

namespace ssx::online::ssx3::game {

// The matrix's third row (t4mat::getZAxis in the PSP build).
static inline t4Vector zAxis(const t4Matrix& m) { return static_cast<const t4Vector&>(m.Rows.ZAxis); }

// An air spin adjustment of more than five degrees is under way.
static inline bool isAirAdjusting(float adjust) { return EA::Math::fAbs(adjust) > deg2rad(5.0f); }

void cAirMotion::gainFocus(eMotionState prev)
{
    IsLandVelAlign = prev == MS_Handplant;
    AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, port_speed_limit(3333.3335f)); // PORT: the Cheats page's
}

void cAirMotion::loseFocus(eMotionState next)
{
}

// 98.58%, see docs/problematic_functions.md.
// Follows the predicted flight, and before a landing turns the rider to meet the landing surface in time.
void cAirMotion::step()
{
    updateWind();
    AirPredictor->updateFlightPath(TimeWarp * TICK_DT, Orientation.P, Velocity);
    GroundNormal = zAxis(RiderRoot);
    GroundVelocity = t4Vector::Zero;
    if (AirPredictor->isSimDone()) {
        const tSurfData* surface = SSXApp->getGame()->getSurfPropCache()->getSurfData(
            static_cast<eSurfaceType>(AirPredictor->GuessLandSurface));
        short flags = AirPredictor->SurfaceFlags;
        bool alignSurface = flags != -1 && tIntersectInfo::isPatchOrientableSurface(flags);
        if (AirPredictor->GuessLandSurface != eST_Rock_WipeOut && !surface->IsResetSurface && alignSurface) {
            float timeLeft = AirPredictor->getAirTimeLeft();
            float timeWarp = TimeWarp;
            float blend;
            if (timeLeft >= TICK_DT) {
                blend = timeWarp / timeLeft;
            } else {
                blend = timeWarp * (1.0f / TICK_DT);
            }
            float maxAngle = TimeWarp * deg2rad(80.0f);
            if (getControlState() == CS_Spin && isAirAdjusting(RiderHandler->AirAdjSpin)) {
                alignRiderAxis(AirPredictor->getLandNormal(), t4Vector::Zero, blend, maxAngle);
            } else if (AirPredictor->getLandNormal().z < 0.3f || IsLandVelAlign) {
                t4Vector direction = AirPredictor->getLandVelocity();
                t4Vector front = static_cast<const t4Vector&>(Transform.Rows.YAxis);
                if (direction * front < 0.0f) {
                    direction *= -1.0f;
                }
                alignRiderAxis(AirPredictor->getLandNormal(), direction, blend, maxAngle);
            } else {
                alignRiderAxis(AirPredictor->getLandNormal(), t4Vector::Zero, blend, maxAngle);
            }
        }
    }
    updateOrientationImplicit();
}

// Lands the rider when the board has gone into the ground: picks the landing or wipeout, then checks the
// collisions of the new position.
void cAirMotion::resolve()
{
    tIntersectInfo info;
    float closing = 0.0f;
    float depth = intersectBoard(info);
    if (depth >= 0.5f) {
        closing = (Velocity - info.Ivel) * info.Inorm;
    }
    if (depth >= 0.5f && closing < 0.0f) {
        {
            float speed = ~Velocity;
            if (getControlState() == CS_Spin) {
                setControlState(CS_Void);
            }
            AirPredictor->land(Orientation.P, Velocity);
            const tSurfData* surface = SSXApp->getGame()->getSurfPropCache()->getSurfData(
                static_cast<eSurfaceType>(info.Stype));
            if (surface->IsResetSurface ||
                (info.Patch && tIntersectInfo::isPatchResetSurface(info.Patch->m_sSurfaceFlags))) {
                if (checkForReset(false, eAR_ResetSurface)) { // PORT: false with the Cheats page's No reset
                    return;
                }
            }
            float sunk = (info.Ipos - Orientation.P) * info.Inorm - surface->PowderDepth3G;
            if (sunk > 0.0f) {
                moveFromCollision(info.Inorm * sunk);
            }
            GroundNormal = info.Inorm;
            GroundVelocity = info.Ivel;
            LastLandSpeed = -closing;
            LastGroundNormal = GroundNormal;
            if (info.Patch) {
                PatchRID = info.Patch->m_RID;
                PatchUV.x = info.u;
                PatchUV.y = info.v;
            } else {
                PatchRID = tInvalidResourceID();
            }
            t4Vector bounce = GroundNormal * -closing;
            bounce *= surface->LandingHardness;
            Velocity += bounce;
            float into = -(Velocity * GroundNormal);
            if (into > surface->MaxLandingPenetrationVel) {
                Velocity += GroundNormal * (into - surface->MaxLandingPenetrationVel);
            }
            if (info.Inst) {
                cInstanceNode* node = info.Inst->m_pActiveNode;
                if (node) {
                    node->applyForce(info, bounce * -1.0f * static_cast<float>(SSXApp->TimerHz));
                }
            }
            SlipDir = !(getFront() - GroundNormal * (getFront() * GroundNormal));
            DigDir = GroundNormal % SlipDir;
            SurfaceType = static_cast<eSurfaceType>(info.Stype);
            SurfacePos = info.Ipos;
            SnowOffset = (Orientation.P - info.Ipos) * GroundNormal;

            tAIAnimID anim = kAID_Invalid;
            if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Uber) {
                if (!RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(2)) {
                    anim = kAID_WH_NB_LandOnFace2FwdFaceDown;
                }
            } else if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_UberGrind) {
                if (!RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(3)) {
                    anim = kAID_WH_NB_LandOnFace2FwdFaceDown;
                }
            } else {
                int flat = 0;
                if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Tweak) {
                    flat = RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(2) == 0;
                } else if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Grab) {
                    if (!RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(2)) {
                        flat = RiderAnim->getCurrentAnimSequence(kSEQR_Body)->isEventSet(0) != 0;
                    }
                }
                if (getUp() * GroundNormal < 0.0f) {
                    flat = 1;
                }
                if (flat) {
                    float side = getSide() * GroundNormal;
                    float front = getFront() * GroundNormal;
                    float up = getUp() * GroundNormal;
                    if (EA::Math::fAbs(front) > EA::Math::fAbs(side) && EA::Math::fAbs(front) > EA::Math::fAbs(up)) {
                        if (front < 0.0f) {
                            anim = kAID_WH_LandOnFace2FwdFaceDown;
                        } else {
                            anim = kAID_WH_LandOnBack2FwdFaceUp;
                        }
                    } else if (EA::Math::fAbs(up) > EA::Math::fAbs(side) && EA::Math::fAbs(up) > EA::Math::fAbs(front)) {
                        anim = kAID_WH_LandOnHead2RollFwd;
                        if (!(up < 0.0f)) {
                            unsigned int r;
                            if (~Velocity > kph2cps(cfm_sav::Physics_Air_kHardLandingKPH)) {
                                r = _AIrand() & 3;
                            } else {
                                r = _AIrand() & 1;
                            }
                            anim = kAID_WH_LandOnFeet2BwdFaceUp;
                            if (r != 0) {
                                anim = r == 1 ? kAID_WH_LandOnFeet2FwdFaceDown : kAID_WH_LandOnFeet2CartFwd;
                            }
                        }
                    } else if (side < 0.0f) {
                        anim = kAID_WH_LandOnRight2RollRight;
                    } else {
                        anim = kAID_WH_LandOnLeft2RollLeft;
                    }
                } else if (PressMode == kPM_None) {
                    float slip = getUp() * SlipDir;
                    float attrib = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))->getLandingAttrib(AIIndex, mForcedAttribLevel);
                    float scale = attrib * (cfm_sav::AI_Attribute_Landing_kLND_StabilityHi - 1.0f) + 1.0f;
                    if (scale * cfm_sav::Physics_Air_kMinLandStability < slip) {
                        anim = kAID_WH_LandTiltFwd2FwdFaceDown;
                    } else if (slip < scale * -cfm_sav::Physics_Air_kMinLandStability) {
                        anim = kAID_WH_LandTiltBwd2BwdFaceDown;
                    }
                }
            }
            if (anim != kAID_Invalid) {
                tCollideInfo collide;
                collide.Pos = info.Ipos;
                collide.Direct = !Velocity;
                collide.Reflect = info.Inorm;
                collide.Vel = EA::Math::fAbs(closing);
                flagEventWipeout(anim, false, SurfaceType, collide);
            } else {
                flagEventLand(GroundNormal.z < 0.6999999881f, kRSM_None, PressMode, info, speed);
                setMotionState(MS_Ground);
                if (getControlState() != CS_UberGrind) {
                    if (getControlState() == CS_Prewind) {
                        undoRailslideModeOrientation();
                        if (closing < -1388.888916f) {
                            chooseLandAnim(closing);
                        }
                    } else if (PressMode != kPM_None) {
                        if (getControlState() != CS_BoardPress) {
                            if (PressMode == kPM_Nose) {
                                RiderAnim->play(kAID_NoseLand, false, -1.0f);
                            } else {
                                RiderAnim->play(kAID_TailLand, false, -1.0f);
                            }
                            setControlState(CS_BoardPress);
                        }
                    } else {
                        undoRailslideModeOrientation();
                        setControlState(CS_Cruise);
                        if (isChangeFakieGround()) {
                            chooseFakieLandAnim(closing);
                        } else {
                            chooseLandAnim(closing);
                        }
                    }
                }
                // Always 1: the clamp's bounds are equal.
                Velocity *= bracket(1.0f, EA::Math::fAbs(getFront() * !Velocity), 1.0f);
                cWScriptMan::TheWScriptMan->eventLand();
            }
        }
    }
    updateBoundBox(0);
    t4Vector normal;
    SphereTree->sphMask = kInAirSphereMask;
    bool hit = checkTerrainCollisions(normal);
    SphereTree->sphMask = 0xFFFFFFFF;
    if (hit) {
        checkObjectCollisions(&normal);
    } else {
        checkObjectCollisions(0);
    }
    checkOpponentCollisions();
}

// 84.45%, see docs/problematic_functions.md.
float cAirMotion::intersectBoard(tIntersectInfo& info)
{
    tPose& board = AnimModel->getSkelPose()[BoardRootSkelIndex];
    t4Vector axis = zAxis(RiderRoot);
    cWorldLine line(board.P - axis * 200.0f, board.P + axis * 200.0f, (30.0f + 200.0f) * 0.5f / 200.0f,
                    kIntPrecision_High);
    float depth = OverlapList->terrainIntersect(line, info, LineHint);
    if (depth >= 0.0f && info.Inst) {
        cInstanceNode* node = info.Inst->m_pActiveNode;
        if (node) {
            node->updateIntersectInfo(info);
        }
    }
    return depth;
}

void cAirMotion::chooseFakieLandAnim(float spinSpeed)
{
    if (spinSpeed < -(80.0f * (100000.0f / 3600.0f))) { // 80 km/h
        RiderAnim->play(kAID_LandChangeFakieHard, false, -1.0f);
        SpinAngVel = 0.0f;
    } else {
        RiderAnim->play(kAID_LandChangeFakie, false, -1.0f);
    }
}

void cAirMotion::chooseLandAnim(float spinSpeed)
{
    if (spinSpeed < -(80.0f * (100000.0f / 3600.0f))) { // 80 km/h
        RiderAnim->play(kAID_LandHard, false, -1.0f);
        SpinAngVel = 0.0f;
    } else if (SpinAngVel < -deg2rad(180.0f)) {
        RiderAnim->play(kAID_LandSpin180CCW, false, -1.0f);
    } else if (SpinAngVel > deg2rad(180.0f)) {
        RiderAnim->play(kAID_LandSpin180CW, false, -1.0f);
    } else if (spinSpeed < -(45.0f * (100000.0f / 3600.0f))) { // 45 km/h
        RiderAnim->play(kAID_LandMedium, false, -1.0f);
    } else {
        RiderAnim->play(kAID_LandNormal, false, -1.0f);
    }
}

// Like cGroundMotion::checkWallCollisions for an airborne rider: pushes the rider out of terrain it flies into
// and bounces its velocity off it. Gives the surface normal in normal.
bool cAirMotion::checkTerrainCollisions(t4Vector& normal)
{
    if (getControlState() == CS_Reset) {
        return false;
    }
    tIntersectInfo info;
    cWorldRider test(SphereTree, !isHuman());
    test.rejectNormal = zAxis(RiderRoot);
    test.useRejectNormal = true;
    float depth = OverlapList->terrainIntersect(test, info, WallHint);
    if (depth < 0.0f) {
        return false;
    }
    t4Vector push = 1.1f * info.Inorm * depth;
    moveFromCollision(push);
    float speed = -info.Inorm * Velocity;
    if (speed < 0.0f) {
        return false;
    }
    t4Vector direct = !Velocity;
    float bounce = speed * 0.05f < 27.777779f ? 27.777779f : speed * 0.05f; // kph2cps(1) in the PSP build
    Velocity += info.Inorm * (speed + bounce);
    updateOrientationImplicit();
    tCollideInfo collide;
    collide.Pos = info.Ipos;
    collide.Direct = direct;
    collide.Reflect = info.Inorm;
    collide.Vel = speed;
    reactToCollision(collide, static_cast<eSurfaceType>(info.Stype));
    normal = info.Inorm;
    return true;
}

} // namespace ssx::online::ssx3::game
