// Copied from SSX 3 (the decomp's src/ai/ridercontrol.cpp).
#include "common.h"
#include "ai/rideranim.h"
#include "animation/animsequencer.h"
#include "outside.h"
#include "camera/camera.h"
#include "camera/cameracontroller.h"
#include "util/surfprop.h"
#include "ai/rider.h"
#include "eamath.h"
#include "ai/ridermetrix.h"
#include "ai/riderhandler.h"
#include "ai/airpredictor.h"
#include "animation/animmodel.h"
#include "bx/bxutil.h"
#include "intersect/intersectinfo.h"
#include "wscript/wscriptman.h"
#include "confman/cmphysics.h"

namespace ssx::online::ssx3::game {

// Slides the lean towards the new value; below full speed the lean is scaled down.
void cRider::setupLean(float lean)
{
    float speedScale = ~Velocity / 694.5388f;
    if (speedScale < 1.0f) {
        lean *= speedScale;
    }
    float speed = bracket(0.1f, cfm_sav::Physics_Lean_kLeanAvgRate * EA::Math::fAbs(lean - Lean.Value), cfm_sav::Physics_Lean_kLeanMaxRate);
    float rate = speed;
    if (SurfaceType == eST_Snow_Powder || SurfaceType == eST_Snow_DeepPowder || SurfaceType == eST_Impassable) {
        rate *= cfm_sav::Physics_Lean_kLeanRatePowderDamp;
    }
    Lean.RateSlide(lean, rate * TICK_DT);
}

// The slide speed grows with the distance to the new balance.
void cRider::setupRailBalance(float balance)
{
    float speed = bracket(0.1f, 7.0f * EA::Math::fAbs(balance - RailBalance.Value), 8.0f);
    RailBalance.RateSlide(balance, speed * TICK_DT);
}

// Crouching and braking exclude each other: one slider must be back at 0 before the other moves.
void cRider::setupCrouchBrake(float crouch, float brake)
{
    if (crouch > 0.0f && Brake.Value != 0.0f) {
        Brake.RateSlide(0.0f, tickStep(0.041662414f));
        return;
    }
    if (brake > 0.0f && Crouch.Value != 0.0f) {
        Crouch.RateSlide(0.0f, tickStep(0.10000183f));
        return;
    }
    if (crouch > 0.0f && Brake.Value != 0.0f) {
        crouch = 0.0f;
    }
    float distance = EA::Math::fAbs(crouch - Crouch.Value);
    float rate = distance >= 0.1f ? distance * 0.10000183f : 0.010000183f;
    Crouch.RateSlide(crouch, tickStep(rate));

    if (brake > 0.0f && (Crouch.Value > 0.0f || Velocity * SlipDir < 0.0f)) {
        brake = 0.0f;
    }
    if ((EA::Math::fAbs(Brake.Value) <= 0.1f && Lean.Value < 0.0f) || (Brake.Value < -0.1f && Lean.Value < 0.1f)) {
        brake = -brake;
    }
    Brake.RateSlide(brake, bracket(0.1f, EA::Math::fAbs(brake - Brake.Value), 1.0f) * tickStep(0.041662414f));
}

// Starts a boost warp sized by how full the boost bar is (with the turbo sound), or turns it off. While a boost
// mode is on and no speed boost runs, a low uber state drains the bar a little.
void cRider::setupBoostWarp(bool unknown1, bool unknown2)
{
    if (unknown2) {
        RiderHandler->setCheatInput(0);
    }
    if (unknown1 && BoostPowerBar > 0.0f) {
        if (BoostWarp == 0.0f) {
            float full = 1.0f;
            float low = 0.25f;
            if (BoostPowerBar > 0.6666667f) {
                BoostWarp = full;
            } else if (BoostPowerBar > 0.33333334f) {
                BoostWarp = (full + low) * 0.5f;
            } else {
                BoostWarp = low;
            }
            cAudioInterface::bxAudio()->TurboOn(this, unknown2);
        }
        if (SpeedBoostSec == 0.0f && mBoostMode != kBOOST_Unlimited && UberState < eUS_SuperUberMax) {
            BoostPowerBar -= tickStep(0.0015067994f);
        }
    } else {
        if (unknown1 && unknown2) {
            cAudioInterface::bxAudio()->TurboDeny(this);
        }
        if (BoostWarp > 0.0f) {
            cAudioInterface::bxAudio()->TurboOff(this);
        }
        BoostWarp = 0.0f;
    }
}

// Jump tuning (PSP names; the PSP keeps them as globals, the PS2 folds them into literals).
static const float kMinPopStrength = cfm_sav::Physics_Jump_kMinPopStrength;      // kph
static const float kMaxPopStrength = cfm_sav::Physics_Jump_kMaxPopStrength;      // kph
static const float kMaxPopStrengthSpeed = cfm_sav::Physics_Jump_kMaxPopStrengthSpeed;  // kph
static const float kNaturalAirPopStrength = cfm_sav::Physics_Jump_kNaturalAirPopStrength; // kph
static const float kMissedHalfPipePeakPenalty = cfm_sav::Physics_Jump_kMissedHalfPipePeakPenalty;
static const float kMaxHopPenaltyTime = cfm_sav::Physics_Jump_kMaxHopPenaltyTime;   // seconds
static const float kMinHopPenaltyTime = cfm_sav::Physics_Jump_kMinHopPenaltyTime; // seconds
static const float kHopPenalty = cfm_sav::Physics_Jump_kHopPenalty;
static const float kUpdateTime = 1.0f / 60.0f; // seconds per AI tick

void cRider::applyJumpPop(float scale)
{
    float speed = ~Velocity;
    t4Vector startVelocity = Velocity;
    bool isPipe = false;
    float pop;
    if (scale < 0.0f) {
        pop = kph2cps(kNaturalAirPopStrength);
        getRiderHandler()->notifyNaturalAir();
    } else {
        pop = scale * scale;
        if (speed < kph2cps(kMaxPopStrengthSpeed)) {
            pop *= kph2cps(kMinPopStrength) + speed * ((kMaxPopStrength - kMinPopStrength) * (1.0f / kMaxPopStrengthSpeed));
        } else {
            pop *= kph2cps(kMaxPopStrength);
        }
        pop = bracket(kph2cps(kMinPopStrength), pop, kph2cps(kMaxPopStrength));
    }

    float cosMin = EA::Math::fCos(deg2rad(50.0f));
    float cosMax = EA::Math::fCos(deg2rad(70.0f));
    if (getMotionState() == 4) {
        Velocity += getUp() * pop;
    } else {
        float steep = (GroundNormal.z - cosMin) * (1.0f / (cosMax - cosMin));
        t4Vector normal = !(GroundNormal + SlipDir * 0.2f);
        if (SlipDir.z < 0.0f || steep < 0.0f || Velocity.z < 0.0f) {
            Velocity += normal * pop;
        } else {
            t4Vector across = !t4Vector(GroundNormal.x, GroundNormal.y, 0.0f, 0.0f);
            t4Vector slip = !(SlipDir - (SlipDir * across) * across);
            t4Vector dir = !(Velocity - (Velocity * across) * across);
            float sinMin = EA::Math::fSin(deg2rad(0.0f));
            float sinMax = EA::Math::fSin(deg2rad(20.0f));
            float blend = steep * (slip.z - sinMin) * (1.0f / (sinMax - sinMin));
            blend = bracket(0.0f, blend, 0.95f);
            isPipe = true;
            normal = !((1.0f - blend) * normal + blend * slip);
            Velocity = (1.0f - blend) * Velocity + (blend * speed) * dir + (normal * pop) * 0.5f;
        }
    }

    SSXApp->getGame()->getReplay()->eventJump(AIIndex, RiderMetrix->getTotals());
    cWScriptMan::TheWScriptMan->eventJump();
    flagEventBoostPowerUp(RiderMetrix->evTakeoff(IsRidingFakie != IsGoofyStance, isPipe), 1);

    if (GroundNormal.z > cosMax + 0.02f) {
        t4Vector flatChange = Velocity - startVelocity;
        t4Vector flatStart = startVelocity;
        flatStart.z = 0.0f;
        flatChange.z = 0.0f;
        if (flatStart * flatChange < 0.0f) {
            // PORT: the usual limit's share also while the Cheats page takes the limit away.
            const float limit = port_speed_uncapped() ? 3333.3335f : TerminalVelocity;
            Velocity -= rampStep(limit * 0.5f, limit * 0.7f, speed) * flatChange;
        }
    }

    float pipeZ = LastGroundNormal.z;
    t4Vector pipeNormal = LastGroundNormal;
    pipeNormal.z = 0.0f;
    if (EA::Math::fAbs(pipeNormal.x) > 0.0f || EA::Math::fAbs(pipeNormal.y) > 0.0f) {
        pipeNormal.normalizeInPlace();
    } else {
        pipeNormal = t4Vector::XAxis;
    }
    HalfPipeNormal = pipeNormal;
    if (pipeZ < 0.05f && pipeZ > -0.05f) {
        t4Vector along = Velocity.projectedOnto(pipeNormal);
        Velocity -= along;
        Orientation.P += 4.0f * pipeNormal;
        if (!tIntersectInfo::isPatchHalfpipePeak(SurfaceFlags)) {
            Velocity *= kMissedHalfPipePeakPenalty;
        }
    }

    float newSpeed = ~Velocity;
    if (newSpeed > TerminalVelocity) {
        Velocity *= TerminalVelocity / newSpeed;
    }

    if (scale >= 0.0f && !isOnHalfPipeCourse()) {
        float elapsed = (AITick() - getRiderHandler()->getAITickOnGainFocus()) * kUpdateTime;
        float factor;
        if (elapsed <= kMinHopPenaltyTime) {
            factor = kHopPenalty;
        } else {
            float t = (elapsed - kMinHopPenaltyTime) * (1.0f / (kMaxHopPenaltyTime - kMinHopPenaltyTime));
            t = ps2_min(t, 1.0f);
            factor = t + (1.0f - t) * kHopPenalty;
        }
        Velocity *= factor;
    }

    t4Vector side = t4Vector::ZAxis % Velocity;
    float sideLength = ~side;
    if (sideLength > 0.0f) {
        side *= 1.0f / sideLength;
        float crossLength = ~(side % GroundNormal);
        VerticalJump = (Velocity * GroundNormal) * crossLength;
    } else {
        VerticalJump = 0.0f;
    }
    DidPop = scale > 0.0f;
}

bool cRider::isChangeFakieGround()
{
    float limit = kph2cps(4.0f);
    if (Brake.Value != 0.0f) {
        return false;
    }
    if (Velocity * SlipDir > -limit) {
        return false;
    }
    tquat rotated = tQuaternion(0.0f, t3Vector(getUp())) * Orientation.Q;
    Orientation.Q = rotated;
    updateOrientationImplicit();
    doChangeFakie();
    return true;
}

// Switches to fakie in the air when the predicted landing would be backwards: slow forward speed, a landing
// that isn't too steep and the flattened front facing against the flattened landing velocity. The rider is
// turned about the hips and the flight is predicted again.
bool cRider::isChangeFakieAir()
{
    float maxSpeed = 10.0f * (100000.0f / 3600.0f); // kph2cps(10) in the PSP build
    if (!AirPredictor->isSimDone()) {
        return false;
    }
    cSurfPropCache* cache = SSXApp->getGame()->getSurfPropCache();
    eSurfaceType landSurface = static_cast<eSurfaceType>(AirPredictor->GuessLandSurface);
    const tSurfData* surfData = cache->getSurfData(landSurface);
    t4Vector normal;
    t4Vector velocity;
    t4Vector up = RiderRoot.getZAxis();
    if (landSurface == eST_Rock_WipeOut || surfData->IsResetSurface) {
        normal = up;
        velocity = Velocity;
    } else {
        normal = AirPredictor->getLandNormal();
        velocity = AirPredictor->getLandVelocity();
    }
    if (up * normal < 0.0f) {
        return false;
    }
    t4Vector front = RiderRoot.getYAxis();
    if (maxSpeed < front * Velocity) {
        return false;
    }
    float slope = front * normal;
    if (0.9f < slope) {
        return false;
    }
    t4Vector flatFront = !(front - slope * normal);
    velocity = !(velocity - (velocity * normal) * normal);
    if (-0.0f < flatFront * velocity) {
        return false;
    }
    t4Vector hip = AnimModel->getBoneOffset(HipSkelIndex) - t4Vector::Origin;
    hip.z = 0.0f;
    Orientation.P += static_cast<const tquat&>(Orientation.Q).xform(2.0f * hip);
    updateOrientationImplicit();
    doChangeFakie();
    AirPredictor->startLaunchIntoAir(Orientation.P, Velocity, 120.0f * (100000.0f / 3600.0f));
    return true;
}

// Turns the rider round: flips the fakie flag, the animation heading and the ground directions, and mirrors the
// lean, brake, tilt and pivot sliders.
void cRider::doChangeFakie()
{
    IsRidingFakie = !IsRidingFakie;
    RiderAnim->changeHeadingOffset(EA::Math::kPi);
    if (IsRidingFakie) {
        RiderAnim->setHeadingOffset(EA::Math::kPi);
    } else {
        RiderAnim->setHeadingOffset(0.0f);
    }
    RiderAnim->setIsFlipped(IsRidingFakie);
    SlipDir = SlipDir * -1.0f;
    DigDir = DigDir * -1.0f;
    Lean.Value = -Lean.Value;
    Lean.Terminus = -Lean.Terminus;
    Brake.Value = -Brake.Value;
    Brake.Terminus = -Brake.Terminus;
    TiltBwd.Value = -TiltBwd.Value;
    TiltBwd.Terminus = -TiltBwd.Terminus;
    AnimLean.Value = -AnimLean.Value;
    AnimLean.Terminus = -AnimLean.Terminus;
    BoardPressPivot.Value = -BoardPressPivot.Value;
    BoardPressPivot.Terminus = -BoardPressPivot.Terminus;
}

// Turns the rider to face the way a rail stance needs: switches fakie when the stance wants the other direction
// (the stance for mode 2 needs a regular stance, the others a fakie one), then quarter-turns the rider for the
// front-side and back-side grinds.
void cRider::doRailslideModeOrientation()
{
    if (RailslideMode == kRSM_Fakie) {
        if (!IsRidingFakie) {
            tquat rotated = tQuaternion(0.0f, t3Vector(getUp())) * Orientation.Q;
            Orientation.Q = rotated;
            updateOrientationImplicit();
            doChangeFakie();
        }
    } else if (RailslideMode == kRSM_Riding) {
        if (IsRidingFakie) {
            tquat rotated = tQuaternion(0.0f, t3Vector(getUp())) * Orientation.Q;
            Orientation.Q = rotated;
            updateOrientationImplicit();
            doChangeFakie();
        }
    } else {
        if (IsRidingFakie) {
            tquat rotated = tQuaternion(0.0f, t3Vector(getUp())) * Orientation.Q;
            Orientation.Q = rotated;
            updateOrientationImplicit();
            doChangeFakie();
        }
        if (RailslideMode == kRSM_BS) {
            float turn = EA::Math::kPi * 0.5f;
            rotateOrientation(getUp(), turn);
            RiderAnim->changeHeadingOffset(turn);
            RiderAnim->setHeadingOffset(turn);
        } else {
            float turn = EA::Math::kPi * -0.5f;
            rotateOrientation(getUp(), turn);
            RiderAnim->changeHeadingOffset(turn);
            RiderAnim->setHeadingOffset(turn);
        }
    }
    verifyRailslideModeDEBUG();
}

// Leaves a front-side or back-side rail stance: the rider is turned back a quarter turn about its up axis (on the
// ground), or its orientation offset is cleared (in the air), then it returns to its cruise animation.
void cRider::undoRailslideModeOrientation()
{
    if (RailslideMode == kRSM_None) {
        return;
    }
    if (getMotionState() == MS_Air) {
        if (static_cast<unsigned int>(RailslideMode - kRSM_FS) < 2) {
            RiderAnim->setHeadingOffset(0.0f);
        }
        if (RailslideMode == kRSM_FS) {
            RiderAnim->play(kAID_RSFSIntoAir, false, -1.0f);
        } else if (RailslideMode == kRSM_BS) {
            RiderAnim->play(kAID_RSBSIntoAir, false, -1.0f);
        } else {
            RiderAnim->play(kAID_IntoAir, false, -1.0f);
        }
    } else if (getMotionState() == MS_Ground) {
        if (RailslideMode == kRSM_FS) {
            float turn = EA::Math::kPi * 0.5f;
            rotateOrientation(getUp(), turn);
            RiderAnim->changeHeadingOffset(turn);
            RiderAnim->setHeadingOffset(0.0f);
        } else if (RailslideMode == kRSM_BS) {
            float turn = EA::Math::kPi * -0.5f;
            rotateOrientation(getUp(), turn);
            RiderAnim->changeHeadingOffset(turn);
            RiderAnim->setHeadingOffset(0.0f);
        }
        RiderAnim->play(kAID_CruiseFwd, false, -1.0f);
    }
    RailslideMode = kRSM_None;
    verifyRailslideModeDEBUG();
}

// Snaps a stick direction to the nearest multiple of step (radians), keeping its length; components within eps
// of zero count as zero.
void cRider::snapAxisIncrement(float& y, float& x, float step, float eps)
{
    if (EA::Math::fAbs(x) <= eps) {
        x = 0.0f;
    }
    if (EA::Math::fAbs(y) <= eps) {
        y = 0.0f;
    }
    float px = x;
    float py = y;
    float length = EA::Math::fSqrt(px * px + py * py);
    if (length == 0.0f) {
        return;
    }
    float angle = EA::Math::fATan2(py, px);
    float steps = angle / step;
    float rounded;
    if (angle < 0.0f) {
        rounded = steps + -0.5f;
    } else {
        rounded = steps + 0.5f;
    }
    float s, c;
    EA::Math::fSinCos(static_cast<int>(rounded) * step, s, c);
    x = bracket(-1.0f, c * length, 1.0f);
    y = bracket(-1.0f, s * length, 1.0f);
    if (EA::Math::fAbs(x) < 0.001f) {
        x = 0.0f;
    }
    if (EA::Math::fAbs(y) < 0.001f) {
        y = 0.0f;
    }
}

// How far the rider crouches at the start gate, from the character's scale.
float cRider::getStartGateKneeOffset()
{
    cBECharacterInterface* character = static_cast<cBECharacterInterface*>(cBE::getBE()->getInterface(kInt_Character));
    return character->getScale(AIIndex) * -90.0f + 75.0f;
}

float cRider::getStartGateHorizOffset()
{
    cBECharacterInterface* character = static_cast<cBECharacterInterface*>(cBE::getBE()->getInterface(kInt_Character));
    return character->getScale(AIIndex) * 90.0f - 90.0f;
}

// Plays the pending reaction (cheer, uber taunt...) within three seconds of its event, unless the rider is busy.
void cRider::checkForReaction()
{
    if (ReactionEventType == kREACT_None) {
        return;
    }
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Bobble) {
        return;
    }
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) != kANCAT_None) {
        return;
    }
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Body) == kANCAT_Land) {
        return;
    }
    int elapsed = AITick() - ReactionEventTick;
    if (elapsed < 180) {
        if (elapsed < 0) {
            return;
        }
        switch (ReactionEventType) {
        case kREACT_Pos:
            RiderAnim->GraftingMask = ReactionGraftingMask;
            RiderAnim->play(kAID_ReactPositive, false, -1.0f);
            RiderAnim->clearGraftingMask();
            cAudioInterface::bxAudio()->PlayReactionSpeech(this, 0);
            break;
        case kREACT_UberPos:
            RiderAnim->GraftingMask = ReactionGraftingMask;
            RiderAnim->play(kAID_ReactPositive, false, -1.0f);
            RiderAnim->clearGraftingMask();
            cAudioInterface::bxAudio()->PlayReactionSpeech(this, 1);
            break;
        case kREACT_EarnComboPos:
            RiderAnim->GraftingMask = ReactionGraftingMask;
            RiderAnim->play(kAID_ReactPositive, false, -1.0f);
            RiderAnim->clearGraftingMask();
            break;
        case kREACT_Neg:
            RiderAnim->GraftingMask = ReactionGraftingMask;
            RiderAnim->play(kAID_ReactNegative, false, -1.0f);
            RiderAnim->clearGraftingMask();
            break;
        case kREACT_UberOn:
        case kREACT_UberOff:
            if (fabsf(AnimLean.Value) < 0.75f && getControlState() == 0) {
                RiderAnim->play(kAID_CruiseBuckleBindings, false, -1.0f);
            }
            break;
        }
    }
    ReactionEventType = kREACT_None;
    ReactionEventTick = -1;
}

// Once a second, outside special animations: usually taunts a nearby opponent that is well off to one side
// (at most once every 600 ticks per opponent), otherwise turns the head towards any nearby opponent.
void cRider::checkForProximityAction()
{
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) != kANCAT_None) {
        ProximityActionDelay = 0.0f;
        return;
    }
    ProximityActionDelay += TICK_DT;
    if (ProximityActionDelay < 1.0f) {
        return;
    }
    float heading = EA::Math::fATan2(getFront().y, getFront().x); // the inlined cRider::getHeading
    if (static_cast<int>(_AIrand() % 100) < 90) {
        for (int i = 0; i < PORT_MAX_RIDERS; i++) {
            if (Opponents[i].IsValid && Opponents[i].ShouldTaunt && Opponents[i].LastTauntTick + 600 <= AITick()) {
                float diff = minradian(Opponents[i].Theta - heading);
                if (Opponents[i].XYDist < 1000.0f) {
                    float angle = EA::Math::fAbs(diff);
                    if (deg2rad(60.0f) < angle) {
                        Opponents[i].LastTauntTick = AITick();
                        RiderAnim->GraftingMask = GraftFromLowerSpine;
                        if (deg2rad(135.0f) < angle) {
                            RiderAnim->play(kAID_TauntBwd, false, -1.0f);
                        } else if ((diff < 0.0f) == IsRidingFakie) {
                            RiderAnim->play(kAID_TauntHS, false, -1.0f);
                        } else {
                            RiderAnim->play(kAID_TauntTS, false, -1.0f);
                        }
                        RiderAnim->clearGraftingMask();
                        return;
                    }
                }
            }
        }
    }
    if (static_cast<int>(_AIrand() % 100) < 100) {
        for (int i = 0; i < PORT_MAX_RIDERS; i++) {
            if (Opponents[i].IsValid) {
                float diff = minradian(Opponents[i].Theta - heading);
                if (Opponents[i].XYDist < 1000.0f && deg2rad(120.0f) < EA::Math::fAbs(diff)) {
                    RiderAnim->GraftingMask = GraftFromClavicles;
                    if ((diff < 0.0f) == IsRidingFakie) {
                        RiderAnim->play(kAID_HeadCheckHS, false, -1.0f);
                    } else {
                        RiderAnim->play(kAID_HeadCheckTS, false, -1.0f);
                    }
                    RiderAnim->clearGraftingMask();
                    return;
                }
            }
        }
    }
}

// Starts a reset (forced, or for an automatic reason); false when there is nothing to do.
bool cRider::checkForReset(bool force, eAutoReset reason)
{
    if (!force && reason != eAR_None && port_reset_refused(this)) {
        return false; // PORT: the Cheats page's No reset
    }
    if (force || reason != eAR_None) {
        if (reason == eAR_None && isHuman() && !StartsOver) { // ONLINE: cRider::putFurtherOn
            const float kSoonSec = 5.0f;
            AskedAgain = SinceAskedSec < kSoonSec;
            SinceAskedSec = 0.0f;
        }
        SpeedBoostSec = 0.0f;
        TrickBoostSec = 0.0f;
        if (reason == eAR_ResetSurface || reason == eAR_Scripted) {
            RiderMetrix->evAutoResetSurface();
        }
        RiderHandler->setIsAutoReset(reason != eAR_None);
        setControlState(CS_Reset);
        setMotionState(MS_Static);
        cAudioInterface::bxAudio()->PlayerResetEvent(this);
        SSXApp->getGame()->getReplay()->eventReset(AIIndex);
        return true;
    }
    return false;
}

// Starts a nose (positive) or tail board press. Not while riding a rail frontside or backside, or in the air
// when moving against the slip direction.
bool cRider::checkForBoardPress(float amount)
{
    if (amount == 0.0f) {
        return false;
    }
    if (RailslideMode == kRSM_FS || RailslideMode == kRSM_BS) {
        return false;
    }
    if (getMotionState() == 0 && Velocity * SlipDir < 0.0f) {
        return false;
    }
    if (amount > 0.0f) {
        RiderAnim->play(kAID_NoseInto, false, -1.0f); // nose press
        PressMode = kPM_Nose;
    } else {
        RiderAnim->play(kAID_TailInto, false, -1.0f); // tail press
        PressMode = kPM_Tail;
    }
    setControlState(CS_BoardPress);
    return true;
}

// Switches to the prewind control. Forced calls also tell the cheat effects.
bool cRider::checkForPrewind(bool pressed, bool force)
{
    if (force) {
        RiderHandler->setCheatInput(1);
    }
    if ((JumpHeldSec == 0.0f && pressed) || force) {
        if (getControlState() == CS_BoardPress) {
            RiderHandler->cBoardPressControl::forceExit();
        }
        setControlState(CS_Prewind);
        return true;
    }
    JumpHeldSec = 1.0f;
    return false;
}

// Switches to the finish line state once the rider has finished.
bool cRider::checkForFinishLine()
{
    if (PostFinishSec >= 0.0f) {
        setControlState(CS_FinishLine);
        return true;
    }
    return false;
}

// Runs the block (both attack buttons) and the punches (one button): holds the block or wind-up pose while the
// buttons stay down, lets it play out when they are released, and starts a new one. True while either plays.
bool cRider::checkForPunch(bool isLeft, bool isRight)
{
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Block) {
        if (isLeft && isRight) {
            if (RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventJustSet(2)) {
                RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(0.0f);
                RiderAnim->GraftingMask = GraftFromLowerSpine;
                RiderAnim->play(kAID_BlockCycle, false, -1.0f);
                float weight = RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->CurrentWeight;
                float targetWeight = RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->TargetWeight;
                float time = RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->WeightTimer;
                RiderAnim->getCurrentAnimSequence(kSEQR_GraftCycle)->setWeight(weight);
                if (time != 0.0f) {
                    RiderAnim->getCurrentAnimSequence(kSEQR_GraftCycle)->fadeWeight(targetWeight, time);
                }
                RiderAnim->clearGraftingMask();
            }
        } else {
            RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(1.0f);
            RiderAnim->blendOutAll(kSEQR_GraftCycle, 0.1f);
        }
    }
    if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch) {
        tAIAnimID curID = RiderAnim->getCurrentAnimID(kSEQR_Graft);
        bool isCurLeft = curID == (IsRidingFakie ? kAID_PunchTS : kAID_PunchHS);
        if ((isLeft && !isRight && isCurLeft) || (!isLeft && isRight && !isCurLeft)) {
            if (RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventJustSet(2)) {
                RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(0.0f);
                RiderAnim->GraftingMask = GraftFromLowerSpine;
                if (curID == kAID_PunchTS) {
                    RiderAnim->play(kAID_PunchTSCycle, false, -1.0f);
                } else {
                    RiderAnim->play(kAID_PunchHSCycle, false, -1.0f);
                }
                RiderAnim->clearGraftingMask();
            }
            if (RiderAnim->getCurrentAnimCategory(kSEQR_GraftCycle) == kANCAT_Punch) {
                PunchStrength = rateslide(PunchStrength, 1.0f, TimeWarp * (TICK_DT * (1.0f / 1.5f)));
                RiderAnim->getCurrentAnimSequence(kSEQR_GraftCycle)->setWeight(PunchStrength);
            }
            if (isCurLeft) {
                PunchVect = -Transform.getXAxis();
            } else {
                PunchVect = Transform.getXAxis();
            }
        } else {
            RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->setTimeScale(1.0f);
            RiderAnim->blendOutAll(kSEQR_GraftCycle, 0.1f);
        }
    }
    if (isLeft && isRight) {
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch &&
            RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(0) &&
            !RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(1)) {
            return true;
        }
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Block &&
            !RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(1)) {
            return true;
        }
        RiderAnim->GraftingMask = GraftFromLowerSpine;
        RiderAnim->play(kAID_Block, true, -1.0f);
        RiderAnim->clearGraftingMask();
        PunchStrength = 0.0f;
    } else if (isLeft || isRight) {
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Block &&
            RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(0) &&
            !RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(1)) {
            return true;
        }
        if (RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch &&
            !RiderAnim->getCurrentAnimSequence(kSEQR_Graft)->isEventSet(1)) {
            return true;
        }
        tAIAnimID desID;
        if (isLeft) {
            desID = IsRidingFakie ? kAID_PunchTS : kAID_PunchHS;
            PunchVect = -Transform.getXAxis();
        } else {
            desID = IsRidingFakie ? kAID_PunchHS : kAID_PunchTS;
            PunchVect = Transform.getXAxis();
        }
        RiderAnim->GraftingMask = GraftFromLowerSpine;
        RiderAnim->play(desID, true, -1.0f);
        RiderAnim->clearGraftingMask();
        PunchStrength = 0.0f;
    }
    return RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Block ||
           RiderAnim->getCurrentAnimCategory(kSEQR_Graft) == kANCAT_Punch;
}

void cRider::verifyRailslideModeDEBUG()
{
}

} // namespace ssx::online::ssx3::game
