// Copied from SSX 3 (the decomp's src/ai/motion/groundmotion.cpp).
#include "common.h"
#include "intersect/intersectorder.h"
#include "confman/cfm_sav_curves.h"
#include "confman/cfm_def.h"
#include "outside.h"
#include "ai/motion/groundmotion.h"
#include "eamath.h"
#include "vector.h"
#include "animation/animmodel.h"
#include "util/surfprop.h"
#include "intersect/riderspheretree.h"
#include "intersect/worldrider.h"
#include "intersect/overlaplist.h"
#include "object/instancenode.h"
#include "confman/cmphysics.h"

namespace ssx::online::ssx3::game {

// The ground tuning curves, by speed in km/h (PSP names; the PS2 keeps them in .sdata in this order).
extern const t2Vector* kPowderTiltBwd;
extern const t2Vector* kMaxTurnKickAngle;
extern const t2Vector* kKickAngleSpeed;
extern const t2Vector* kDigMult;
extern const t2Vector* kSteerTuneMinAttribEffect;
extern const t2Vector* kSteerTuneMaxAttribEffect;
extern const t2Vector* kLowSpeedRotation;

const t2Vector* kPowderTiltBwd = cfm_sav::Physics_Cruise_kPowderTiltBwd;
const t2Vector* kMaxTurnKickAngleDef = cfm_def::Physics_Turn_kMaxTurnKickAngle_data;
const t2Vector* kMaxTurnKickAngle = cfm_sav::Physics_Turn_kMaxTurnKickAngle;
const t2Vector* kKickAngleSpeedDef = cfm_def::Physics_Turn_kKickAngleSpeed_data;
const t2Vector* kKickAngleSpeed = cfm_sav::Physics_Turn_kKickAngleSpeed;
const t2Vector* kDigMultDef = cfm_def::Physics_Turn_kDigMult_data;
const t2Vector* kDigMult = cfm_sav::Physics_Turn_kDigMult;
const t2Vector* kSteerTuneMinAttribEffectDef = cfm_def::Physics_Turn_kSteerTuneMinAttribEffect_data;
const t2Vector* kSteerTuneMinAttribEffect = cfm_sav::Physics_Turn_kSteerTuneMinAttribEffect;
const t2Vector* kSteerTuneMaxAttribEffectDef = cfm_def::Physics_Turn_kSteerTuneMaxAttribEffect_data;
const t2Vector* kSteerTuneMaxAttribEffect = cfm_sav::Physics_Turn_kSteerTuneMaxAttribEffect;
const t2Vector* kLowSpeedRotationDef = cfm_def::Physics_Turn_kLowSpeedRotation_data;
const t2Vector* kLowSpeedRotation = cfm_sav::Physics_Turn_kLowSpeedRotation;
unsigned int kOnGroundSphereMask = 3;

// The virtual cRider base, the vtable stores and their this-adjustment copies are compiler-made.
cGroundMotion::cGroundMotion()
{
    AITickOnLoseFocus = 0;
    AITickOnGainFocus = 0;
    ChatterMag = 0.0f;
}

// A quick re-landing (at most 40 ticks after leaving the ground) costs speed, easing to no loss at 70 ticks.
void cGroundMotion::gainFocus(eMotionState prev)
{
    ChatterTime = 0.0f;
    float lengthScale = AnimModel->ScaleVect.x;
    const tSurfData* surfData = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
    PowderDepth1G = lengthScale * surfData->PowderDepth1G;
    PowderDepth3G = lengthScale * surfData->PowderDepth3G;
    DampGroundNormal = GroundNormal;
    ForceNaturalAir = false;
    int tick = AITick();
    AITickOnGainFocus = tick;
    int ticksOffGround = tick - AITickOnLoseFocus;
    float speedFraction;
    if (ticksOffGround > 40) {
        speedFraction = (ticksOffGround - 40) * (0.3f / 30.0f) + 0.7f;
    } else {
        speedFraction = 0.7f;
    }
    Velocity *= ps2_min(speedFraction, 1.0f);
}

float cGroundMotion::getSnowForce(const tSurfData* surfData, float depth, float depthSpeed, float arg3)
{
    float force;
    if (depth > 0.0f) {
        force = surfData->Gravity * (depth * -0.033333f);
        if (depthSpeed > 0.0f) {
            force -= surfData->PowderDamping * depthSpeed;
        }
    } else if (depth > -PowderDepth1G) {
        force = -surfData->Gravity * depth / PowderDepth1G;
        force -= surfData->PowderDamping * depthSpeed;
    } else {
        depth = ps2_max(-PowderDepth3G, depth);
        force = surfData->Gravity * (1.0f - (depth + PowderDepth1G) * 2.0f / (PowderDepth3G - PowderDepth1G));
        force -= surfData->PowderDamping * depthSpeed;
    }
    AudioPressure = ps2_max((-depth / PowderDepth3G), 0.0f);
    return force;
}

// The forward push from boosting and from the surface's auto boost, weaker off the race courses and when the
// rider faces away from the path.
float cGroundMotion::getBoostForce(const tSurfData* surfData)
{
    float courseScale = 1.0f;
    bool offCourse = !isOnRaceCourse();
    if (offCourse) {
        courseScale = cfm_sav::Physics_BoostWarp_kSlowBoostScalar;
    }
    if (Brake.Value != 0.0f || PostFinishSec >= 0.0f) {
        return 0.0f;
    }
    float force = 0.0f;
    float pathFactor = 0.0f;
    if (tIntersectInfo::isPatchBoostSurface(SurfaceFlags)) {
        pathFactor = 1.0f;
    } else {
        float maxAngle = deg2rad(90.0f);
        // PSP getHeading(), inlined.
        float angle = EA::Math::fAbs(minradian(EA::Math::fATan2(getFront().y, getFront().x) - PathHeading));
        if (angle < maxAngle) {
            pathFactor = 1.0f - angle * (1.0f / maxAngle);
        }
    }
    float scale = 1.0f;
    if (pathFactor <= 0.0f && offCourse) {
        scale = 0.0f;
    }
    float boost = BoostWarp * cfm_sav::Physics_BoostWarp_kAndrewMurphyBoostFactor;
    if (SpeedBoostSec > 0.0f) {
        boost = EA::Math::fMax(pathFactor * 5.5f, boost);
    }
    if (boost > 0.0f) {
        float edge = 0.07999998f - EA::Math::fAbs(Lean.Value);
        if (edge > 0.0f) {
            force += boost * edge * (SlipDir.z >= 0.0f ? SlipDir.z * cfm_sav::Physics_BoostWarp_kBoostWarpWallSpeed + 2350.0f : 2350.0f);
        }
    }
    float speedDiff = surfData->AutoBoostSpeed * courseScale * 27.777779f - ~Velocity; // kph2cps in the PSP build
    float accel = speedDiff < 1111.1111f ? speedDiff : 1111.1111f;
    if (accel > 0.0f) {
        // The result isn't used.
        static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
            ->getAccelerationAttrib(AIIndex, mForcedAttribLevel);
        float getGoing = RiderAnim->getCurrentAnimID(kSEQR_Body) == kAID_GetGoing ? 0.2f : 0.0f;
        if (isOnHalfPipeCourse()) {
            accel *= EA::Math::fAbs(GroundNormal.z);
        }
        force += EA::Math::fMax(pathFactor, getGoing * cfm_sav::Physics_BoostWarp_kGetGoingBoostScalar) * accel;
    }
    return scale * (surfData->AutoBoostFactor * force * courseScale + Crouch.Value * cfm_sav::Physics_BoostWarp_kTucBoost);
}

// The friction against sideways slipping at slipSpeed, plus the braking drag. The last argument is unused.
float cGroundMotion::getSlipForce(const tSurfData* surfData, float slipSpeed, float arg2)
{
    float one = 1.0f;
    float brake = EA::Math::fAbs(Brake.Value);
    // The result isn't used.
    static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
        ->getSpeedAttrib(AIIndex, mForcedAttribLevel);
    float accelScale = one / (static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                                      ->getAccelerationAttrib(AIIndex, mForcedAttribLevel) *
                                  0.31941402f +
                              one);
    float brakeScale = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                               ->getBrakingAttrib(AIIndex, mForcedAttribLevel) *
                           0.46218693f +
                       one;
    // cps2kph in the PSP build.
    float friction = cfmGraphEval(surfData->SlipFriction, EA::Math::fAbs(slipSpeed) * 0.036f);
    // kph2cps(60) in the PSP build.
    float fast = bracket(0.0f, EA::Math::fAbs(slipSpeed) / 1666.6667f, 1.0f);
    friction *= one * (accelScale * (1.0f - fast) + one * fast);
    float flat = rampStep(0.1f, 0.2f, GroundNormal.z);
    float brakeFriction = flat * (brake * cfm_sav::Physics_Cruise_kBrakePower) * brake * brakeScale;
    float brakeDrag = flat * (brake * cfm_sav::Physics_Cruise_kSlidingFriction);
    float powder = 1.0f;
    if (SurfaceType == 2 || SurfaceType == 3 || SurfaceType == 13) {
        powder = 0.5f - SnowOffset / PowderDepth3G;
    }
    float rising = 1.0f;
    if (Velocity.z - GroundVelocity.z > 0.0f) {
        rising = cfm_sav::Physics_Cruise_kUphillFriction;
    }
    float fakie = 1.0f;
    if (IsRidingFakie != IsGoofyStance && BoostWarp == 0.0f) { // PSP getFakie()
        fakie = cfm_sav::Physics_Cruise_kFakieFrictionScalar;
    }
    float climb = 1.0f;
    if (slipSpeed > 0.0f && Velocity.z - GroundVelocity.z > 0.0f && SurfaceType == 13) {
        climb = cfm_sav::Physics_Cruise_kImpassableFriction;
    }
    return (-slipSpeed * powder * (friction + brakeFriction) * rising * fakie - brakeDrag) * climb;
}

// The sideways push of a dug-in edge. Zero unless the edge and the lean have opposite signs.
float cGroundMotion::getDigForce(const tSurfData* surfData, float edge, float speed, float lean)
{
    if (edge < 0.0f && lean > 0.0f) {
        edge *= lean;
    } else if (edge > 0.0f && lean < 0.0f) {
        edge *= -lean;
    } else {
        return 0.0f;
    }
    float speedKph = EA::Math::fAbs(speed) * 0.036f;
    edge *= cfmGraphEval(kDigMult, speedKph);
    edge *= -surfData->Dig;
    // The result isn't used.
    static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
        ->getEdgingAttrib(AIIndex, mForcedAttribLevel);
    // Boost weakens the push. Retail loads the 1.0f before the test.
    float one = 1.0f;
    if (BoostWarp > 0.0f) {
        edge *= one / (BoostWarp * cfm_sav::Physics_BoostWarp_kBoostWarpDig + one);
    }
    return edge;
}

// Finds the ground under the board's dug-in edge and sets up the ground normal, slip and dig directions and the
// surface. False (with flat ground) when there is none; depth is how far the probe point is from the surface
// along it.
bool cGroundMotion::setupGroundVectors(tIntersectInfo& info, float& depth)
{
    LastGroundNormal = GroundNormal;
    t4Vector pos = Orientation.P + AnimModel->ScaleVect.x * (Lean.Value * 45.0f) * DigDir;
    t4Vector start = pos + -100.0f * GroundNormal;
    t4Vector end = pos + 200.0f * GroundNormal;
    cWorldLine line(start, end, 0.5f, kIntPrecision_High);
    tIntersectInfo hits[64];
    int count = OverlapList->terrainIntersect(line, hits, 64, LineHint);
    if (count == 0) {
        GroundNormal = t4Vector::ZAxis;
        GroundVelocity = t4Vector::Zero;
        SlipDir = !(getFront() - (getFront() * GroundNormal) * GroundNormal);
        DigDir = GroundNormal % SlipDir;
        SurfaceType = eST_Default;
        depth = 0.0f;
        return false;
    }
    // Prefer hits whose normal is within about 73 degrees of the old one, then the one nearest the middle of
    // the probe.
    int best = 0;
    float bestDist = EA::Math::fAbs(hits[0].Iparam - 0.5f);
    bool bestFacing = hits[0].Inorm * GroundNormal >= 0.3f;
    for (int i = 1; i < count; i++) {
        float facing = hits[i].Inorm * GroundNormal;
        float dist = EA::Math::fAbs(hits[i].Iparam - 0.5f);
        if (!bestFacing) {
            if (facing >= 0.3f) {
                bestDist = dist;
                best = i;
                bestFacing = true;
                continue;
            }
        } else if (facing < 0.3f) {
            continue;
        }
        if (dist < bestDist) {
            bestDist = dist;
            best = i;
        } else if (dist == bestDist) {
            if (orderIntersectInfo(hits[i], hits[best])) {
                best = i;
            }
        }
    }
    info = hits[best];
    if (info.Patch) {
        PatchRID = info.Patch->m_RID;
        PatchUV.x = info.u;
        PatchUV.y = info.v;
        SurfaceFlags = info.Patch->m_sSurfaceFlags; // PSP tIntersectInfo::getPatchFlags
    } else {
        PatchRID.m_ID = 0xFFFFFFFF;
    }
    if (info.Inst) {
        cInstanceNode* node = info.Inst->m_pActiveNode;
        if (node) {
            node->updateIntersectInfo(info);
        }
    }
    SurfaceType = static_cast<eSurfaceType>(info.Stype);
    if (SurfaceType == eST_Undefined) {
        SurfaceType = eST_Default;
    }
    GroundNormal = info.Inorm;
    SurfacePos = info.Ipos;
    GroundVelocity = info.Ivel;
    SlipDir = !(getFront() - (getFront() * GroundNormal) * GroundNormal);
    DigDir = GroundNormal % SlipDir;
    t4Vector offset = pos - info.Ipos;
    SnowOffset = offset * GroundNormal;
    depth = ~(offset - SnowOffset * GroundNormal);
    return true;
}

// One tick on the ground: the snow, boost, slip and dig forces and gravity, the turn and spin, the ground contact,
// then the board's tilt, alignment and chatter.
void cGroundMotion::step()
{
    updateWind();
    float speed = ~Velocity;
    if (TerminalVelocity < speed) {
        Velocity *= TerminalVelocity / speed;
    }
    float dt = TimeWarp * TICK_DT;
    const tSurfData* surfData = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
    float lengthScale = AnimModel->ScaleVect.x; // PSP cAnimModel::getLengthScale
    PowderDepth1G = rateslide(PowderDepth1G, lengthScale * surfData->PowderDepth1G, dt * 100.0f);
    PowderDepth3G = rateslide(PowderDepth3G, lengthScale * surfData->PowderDepth3G, dt * 100.0f);

    // The forces along the ground normal, the slip direction and the dig direction.
    t4Vector relVel = Velocity - GroundVelocity;
    float normalSpeed = relVel * GroundNormal;
    float slipSpeed = relVel * SlipDir;
    float digSpeed = relVel * DigDir;
    float lean = -Lean.Value;
    float snowForce = getSnowForce(surfData, SnowOffset, normalSpeed, dt);
    float boostForce = port_boost_force(this, getBoostForce(surfData)); // PORT: the Cheats page's acceleration
    float slipForce = getSlipForce(surfData, slipSpeed, snowForce / surfData->Gravity);
    float digForce = getDigForce(surfData, digSpeed, slipSpeed, lean);
    if (GroundNormal.z < 0.0f && snowForce < 0.0f) {
        snowForce = 0.0f;
    }
    DigForce = slipForce;
    // cps2kph in the PSP build.
    float steerMin = cfmGraphEval(kSteerTuneMinAttribEffect, speed * 0.036f);
    float steerMax = cfmGraphEval(kSteerTuneMaxAttribEffect, speed * 0.036f);
    float edging = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat))
                       ->getEdgingAttrib(AIIndex, mForcedAttribLevel);
    float steerRange = steerMax - steerMin;
    float sine;
    float cosine;
    EA::Math::fSinCos(deg2rad(surfData->MaxLeanAngle * (steerMin + (edging * steerRange + steerRange))) * lean, sine,
                      cosine);
    float leanForce = (ps2_min(snowForce, surfData->Gravity * 2.0f)) / cosine; // g++ <? / >? in place of fMin/fMax in this function: closer to retail
    t4Vector leanDir = GroundNormal * cosine + DigDir * sine;
    snowForce -= leanForce;
    t4Vector gravity(0.0f, 0.0f, -surfData->Gravity, 0.0f);
    t4Vector accel = GroundNormal * snowForce + leanDir * leanForce + SlipDir * (slipForce + boostForce) +
                     DigDir * digForce + gravity;
    if (!mAllowNaturalAir) {
        accel += GroundNormal * -1000.0f;
    }

    // Keep the board out of the packed snow under the powder.
    float depth = ps2_max((PowderDepth3G + SnowOffset), -10.000001f); // fMax leaves other registers
    if (depth < 0.0f) {
        Orientation.P -= GroundNormal * depth;
        SnowOffset -= depth;
        if (normalSpeed < 0.0f) {
            relVel -= GroundNormal * normalSpeed;
            Velocity = relVel + GroundVelocity;
        }
        float into = accel * GroundNormal;
        if (into < 0.0f) {
            accel -= GroundNormal * into;
        }
    }
    if (!mAllowNaturalAir && SnowOffset >= 0.0f) {
        Orientation.P -= GroundNormal * SnowOffset;
        SnowOffset = 0.0f;
    }

    // Braking to a stop on flat ground.
    float relSpeedSq = relVel * relVel;
    float height = Orientation.P * DampGroundNormal;
    if (EA::Math::fAbs(Brake.Value) > 0.5f && relSpeedSq < 250026.64f && getGroundNormal().z > 0.8661f) {
        float keep = tickKeep(0.9f);
        if (relSpeedSq < 2.0f) {
            keep = 0.0f;
        }
        relVel *= keep;
        Velocity = GroundVelocity + relVel;
        accel = t4Vector::Zero;
    }
    t4Vector push = gravity - accel;
    Orientation.P += Velocity * dt;
    Velocity += accel * dt;
    relVel = Velocity - GroundVelocity;

    // The knees soak up the change in height.
    float heightAfter = Orientation.P * DampGroundNormal;
    float kneeLow = (1.0f - Crouch.Value) * -20.0f;
    float kneeHigh = Crouch.Value * 10.0f;
    float knee = KneeOffset.Value + (height - heightAfter) * 10.0f;
    knee *= 1.0f - dt * 20.0f;
    knee = bracket(kneeLow, knee, kneeHigh);
    // No PSP names for these PS2 animation categories and the animation.
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Land ||
        RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_BoardPress ||
        RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Bobble ||
        RiderAnim->getCurrentAnimID(kSEQR_Body) == kAID_GetGoing) {
        knee = 0.0f;
    }
    KneeOffset.RateSlide(knee * lengthScale, dt * 100.0f);

    // Turning: the lean kicks the board round, more slowly the further it faces downhill.
    float relSpeed;
    float turn = 0.0f;
    relSpeed = ~relVel;
    if ((getControlState() != CS_Prewind || (getControlState() == CS_Prewind && GroundNormal.z > 0.65f)) &&
        relSpeed > 1e-05f) {
        t4Vector up = (relVel % SlipDir) / relSpeed;
        float angle = -EA::Math::fASin(bracket(-1.0f, up * GroundNormal, 1.0f));
        float flare = surfData->TurnKickFlare;
        // cps2kph in the PSP build.
        float kickAngle = deg2rad(cfmGraphEval(kMaxTurnKickAngle, relSpeed * 0.036f));
        float kick = (flare * ((1.0f - lean * lean) * 0.4f) + 1.1f) * lean * kickAngle;
        kick /= Crouch.Value * cfm_sav::Physics_Turn_kCrouchTurnRadius + 1.0f;
        kick *= cfmGraphEval(kKickAngleSpeed, relSpeed * 0.036f);
        angle += kick;
        if (relVel * SlipDir < 0.0f) {
            angle = -angle;
        }
        float rate = (ps2_min(surfData->TurnHeadAdjustRate * (relSpeed * 1e-06f) * relSpeed * dt, 1.0f));
        // kph2cps(20) in the PSP build.
        float fullHeadSpeed = 20.0f * 27.777779f;
        t4Vector downhill;
        t4Vector side = GroundNormal % t4Vector::ZAxis;
        float sideLen = ~side;
        if (sideLen > 0.001f) {
            side /= sideLen;
            downhill = GroundNormal % side;
        } else {
            downhill = getFront();
        }
        float across = EA::Math::fAbs(relVel * downhill) / relSpeed;
        float headMult = (ps2_min(surfData->BackTurnHeadMult +
                                            (ps2_max((ps2_min(relSpeed / fullHeadSpeed, 1.0f)) *
                                                               (0.5f - across) * (surfData->SlopeFactorHeadMult * 2.0f), 0.0f)), 1.0f));
        if (angle <= 0.0f ? headMult <= -lean * 0.9f : headMult <= lean * 0.9f) {
            if (angle <= 0.0f) {
                rate = rate * 0.9f * -lean;
            } else {
                rate = rate * 0.9f * lean;
            }
        } else {
            rate *= headMult;
        }
        if (SpinAngVel != 0.0f) {
            rate = 0.0f;
        }
        float maxTurn = deg2rad(360.0f);
        turn = bracket(dt * -maxTurn, angle * rate, dt * maxTurn);
    }

    // A spinning board turns back to face along its slide.
    if (SpinAngVel != 0.0f) {
        float maxSpin = deg2rad(470.0f);
        float snapAngle = deg2rad(15.0f);
        t4Vector flat = relVel - GroundNormal * (relVel * GroundNormal);
        float angle;
        if (IsRidingFakie) {
            angle = EA::Math::fATan2(-(flat * DigDir), -(flat * SlipDir));
        } else {
            angle = EA::Math::fATan2(flat * DigDir, flat * SlipDir);
        }
        float delta;
        if (angle * SpinAngVel > 0.0f) {
            delta = minradian(EA::Math::kPi - angle);
        } else {
            delta = -angle;
        }
        if (EA::Math::fAbs(SpinAngVel) > EA::Math::kPi) {
            delta += delta < 0.0f ? -EA::Math::kPi : EA::Math::kPi;
            float decay = maxSpin * dt;
            float spin = SpinAngVel;
            float slowed;
            if (spin > decay) {
                slowed = spin - decay;
            } else {
                slowed = 0.0f;
                if (spin < -decay) {
                    slowed = spin + decay;
                }
            }
            SpinAngVel = slowed;
        }
        if (EA::Math::fAbs(delta) < snapAngle) {
            SpinAngVel = 0.0f;
        } else {
            float spinTurn = -dt * bracket(-maxSpin, delta * (maxSpin / deg2rad(45.0f)), maxSpin);
            if (spinTurn < 0.0f && turn < 0.0f) {
                turn = (ps2_min(turn, spinTurn));
            } else if (spinTurn > 0.0f && turn > 0.0f) {
                turn = (ps2_max(turn, spinTurn));
            } else {
                turn += spinTurn;
            }
        }
    }

    // Slow riders facing forward turn with the lean.
    float frontDot = 0.0f < relSpeed ? relVel * getFront() / relSpeed : 0.0f;
    frontDot = ps2_max(frontDot - 0.1f, 0.0f);
    // cps2kph in the PSP build.
    float lowSpeedTurn = cfmGraphEval(kLowSpeedRotation, relSpeed * 0.036f);
    turn -= frontDot * Lean.Value * tickStep(lowSpeedTurn);
    if (turn != 0.0f) {
        rotateOrientation(GroundNormal, turn);
    }

    tIntersectInfo info;
    float contactDist;
    bool onGround = setupGroundVectors(info, contactDist);
    bool forceAir = false;
    if (!onGround) {
        forceAir = !mAllowNaturalAir;
    } else if (info.Inst) {
        cInstanceNode* node = info.Inst->m_pActiveNode;
        if (node) {
            node->applyForce(info, push);
        }
    }
    // Hard surfaces take some of the speed into the ground away, keeping the speed.
    if (SurfaceType != 2 && SurfaceType != 3 && SurfaceType != 13) {
        float into = relVel * GroundNormal;
        float oldSpeed = ~relVel;
        t4Vector bounce = GroundNormal * (into * -tickPart(0.4f));
        if (bounce.z < tickStep(-40.0f)) {
            bounce.z = tickStep(-40.0f);
        }
        relVel += bounce;
        float newSpeed = ~relVel;
        if (newSpeed != 0.0f) {
            relVel *= oldSpeed / newSpeed;
        }
        Velocity = GroundVelocity + relVel;
    }
    float airHeight = surfData->AirHeight;
    if (!onGround || SnowOffset > airHeight) {
        if (mAllowNaturalAir || forceAir) {
            ForceNaturalAir = true;
        }
    } else {
        // Close to the surface the board rotates to lie along it.
        if (contactDist < 5.0f) {
            t4Vector target = !(GroundNormal + t4Vector(0.0f, 0.0f, GroundNormal.z * 0.5f, 0.0f));
            t4Vector axis = target % getUp();
            float sine = ~axis;
            if (sine > 0.001f) {
                axis /= sine;
                float tilt = -EA::Math::fASin((ps2_min(sine, 1.0f))) * TICK_DT * surfData->TurnAdjustRate;
                rotateOrientation(axis, tilt);
            }
        }
        tAIAnimCategoryID category = RiderAnim->getCurrentAnimCategory(kSEQR_Body);
        tAIAnimID anim = RiderAnim->getCurrentAnimID(kSEQR_Body);
        bool powderTilt = getControlState() != CS_BoardPress && (SurfaceType == 2 || SurfaceType == 3);
        bool align = !powderTilt && category != kANCAT_Land &&
                     category != kANCAT_Bobble && anim != kAID_GetGoing &&
                     anim != kAID_SitToCruiseFwd;
        if (powderTilt) {
            // cps2kph in the PSP build.
            float tilt = cfmGraphEval(kPowderTiltBwd, ~relVel * 0.036f);
            TiltBwd.RateSlide(tilt, EA::Math::fAbs(TiltBwd.Value - tilt) * (dt * 3.0f));
        } else {
            TiltBwd.RateSlide(0.0f, dt * 3.0f);
        }
        if (align) {
            BoardAlign.RateSlide(1.0f, dt * 3.0f);
        } else {
            BoardAlign.RateSlide(0.0f, dt * 3.0f);
        }
        // The board chatters with speed, lean and braking.
        float shake = EA::Math::fAbs(lean) + EA::Math::fAbs(Brake.Value) + 0.1f;
        float chatter = ~relVel * 0.00036f;
        if (chatter > 1.0f) {
            chatter = 1.0f;
        }
        float amount = chatter * shake;
        ChatterTime += amount * tickStep(2.65f);
        if (ChatterTime >= deg2rad(360.0f)) {
            ChatterTime -= deg2rad(360.0f);
        }
        ChatterMag = amount * (EA::Math::fCos(ChatterTime) * 7.5f);
    }
    updateOrientationImplicit();
}

void cGroundMotion::resolve()
{
    if (ForceNaturalAir) {
        applyJumpPop(-1.0f);
    } else {
        const tSurfData* surfData = SSXApp->getGame()->getSurfPropCache()->getSurfData(SurfaceType);
        if (SurfaceType == eST_Rock_WipeOut) {
            tCollideInfo collide;
            collide.Pos = Orientation.P;
            collide.Direct = !Velocity;
            collide.Reflect = GroundNormal;
            collide.Vel = 0.0f;
            flagEventWipeout(kAID_WH_LB_FromFront2FwdFaceDown, false, SurfaceType, collide);
        } else if (surfData->IsResetSurface || tIntersectInfo::isPatchResetSurface(SurfaceFlags)) {
            checkForReset(false, eAR_ResetSurface);
        }
    }
    updateBoundBox(0);
    SphereTree->sphMask = kOnGroundSphereMask; // PSP cRiderSphereTree::SetSphereMask
    checkWallCollisions();
    SphereTree->ClearSphereMask();
    checkObjectCollisions(0);
    checkOpponentCollisions();
    if (ForceNaturalAir && getMotionState() == MS_Ground) {
        setMotionState(MS_Air);
        gSSXAudio->Lift(this);
    }
    // PORT: the new normal's weight per 60 Hz update is a third (0.5 / 1.5).
    const float part = tickPart(1.0f / 3.0f);
    DampGroundNormal = !(DampGroundNormal + GroundNormal * (port_tick_hz == 60 ? 0.5f : part / (1.0f - part)));
    float speed = ~Velocity;
    if (TerminalVelocity < speed) {
        Velocity *= TerminalVelocity / speed;
    }
    // PSP rampStep(0, kph2cps(120), speed); the inline's shape doesn't match here.
    float audioSpeed = 0.0f;
    float maxSpeed = 3333.3335f;
    if (speed >= 0.0f) {
        audioSpeed = 1.0f;
        if (speed <= maxSpeed) {
            audioSpeed = speed / maxSpeed;
        }
    }
    AudioSpeed = audioSpeed;
    AudioEdging = EA::Math::fAbs(Lean.Value);
    AudioBraking = EA::Math::fAbs(Brake.Value);
}

void cGroundMotion::loseFocus(eMotionState next)
{
    {
        cRider* rider = this;
        rider->BoardAlign.Terminus = 0.0f;
        rider->BoardAlign.Rate = 3.0f * TICK_DT;
    }
    {
        cRider* rider = this;
        rider->TiltBwd.Terminus = 0.0f;
        rider->TiltBwd.Rate = 3.0f * TICK_DT;
    }
    {
        cRider* rider = this;
        rider->KneeOffset.Terminus = 0.0f;
        rider->KneeOffset.Rate = 100.0f * TICK_DT;
    }
    if (AITickOnLoseFocus == -1) {
        AITickOnLoseFocus = AITick() - 500;
    } else {
        AITickOnLoseFocus = AITick();
    }
}

// Pushes the rider out of a wall it runs into and bounces its velocity off the wall.
void cGroundMotion::checkWallCollisions()
{
    if (getControlState() == CS_Reset) {
        return;
    }
    // A computer rider close to its path skips the test.
    if (!isHuman() && PathDistXY < 50.0f && EA::Math::fAbs(PathPos.z - Orientation.P.z) < 50.0f) {
        return;
    }
    tIntersectInfo info;
    cWorldRider test(SphereTree, !isHuman());
    test.useRejectNormal = true;
    test.rejectNormal = GroundNormal;
    float depth = OverlapList->terrainIntersect(test, info, WallHint);
    if (depth < 0.0f) {
        return;
    }
    if (info.Inst) {
        cInstanceNode* node = info.Inst->m_pActiveNode;
        if (node) {
            node->updateIntersectInfo(info);
        }
    }
    float dot = GroundNormal * info.Inorm;
    if (dot < -0.9999f) {
        return;
    }
    if (dot < 0.0f) {
        info.Inorm = !(info.Inorm - GroundNormal * dot);
    }
    t4Vector push = 1.1f * info.Inorm * depth;
    moveFromCollision(push);
    t4Vector relVel = Velocity - info.Ivel;
    float speed = -info.Inorm * relVel;
    if (speed < 0.0f) {
        return;
    }
    t4Vector direct = !relVel;
    float bounce = speed * 0.05f;
    if (bounce < 27.777779f) { // kph2cps(1) in the PSP build
        bounce = 27.777779f;
    }
    Velocity += info.Inorm * (speed + bounce);
    turnFromCollision(info);
    updateOrientationImplicit();
    tCollideInfo collide;
    collide.Pos = info.Ipos;
    collide.Direct = direct;
    collide.Reflect = info.Inorm;
    collide.Vel = speed;
    reactToCollision(collide, static_cast<eSurfaceType>(info.Stype));
    cAudioInterface::bxAudio()->WallCollision(this);
}

} // namespace ssx::online::ssx3::game
