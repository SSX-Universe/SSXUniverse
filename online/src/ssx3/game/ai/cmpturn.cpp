// Copied from SSX 3 (the decomp's src/ai/cmpturn.cpp).
#include "common.h"
#include "ai/riderhandler.h"
#include "replay/replaycache.h"
#include "ai/rider.h"
#include "ai/computer.h"
#include "outside.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// How steeply a direction runs along the rider's slope: removes the direction's component along the side axis,
// normalises the rest and returns the negated dot product with the up axis, scaled by the accuracy setting when it
// isn't 1.0 (devvy: cComputer::calcTilt).
float cComputer::calcTilt(const t4Vector* direction)
{
    cRider* rider = this;
    t4Vector side = rider->Transform.getXAxis();
    t4Vector up = rider->Transform.getZAxis();
    t4Vector planar = *direction - side * (*direction * side);
    float slope = -(!planar * up);
    float accuracy = mAccuracy;
    if (accuracy == 1.0f) {
        return slope;
    }
    return slope * 0.12667641043663025f * accuracy;
}

// The stick value that turns towards the target: the target's angle from the velocity, in the plane across the
// rider's up axis (world up when the rider is upside down), scaled, with a small dead zone and capped at 0.98.
float cComputer::calcTurn(const t4Vector& target)
{
    t4Vector up = getUp();
    if (up.z <= 0.0f) {
        up = t4Vector::ZAxis;
    }
    t4Vector velocity = getVelocity();
    t4Vector right = velocity % up;
    t4Vector dir = target - getPosition();
    dir.z = 0.0f;
    dir = !dir;
    dir = !(dir - up * (dir * up));
    float forward = dir * velocity;
    float side = dir * right;
    float angle = EA::Math::fATan2(side, forward);
    float turn = EA::Math::fAbs(angle) * 6.2897024f;
    if (turn < 0.02f) {
        turn = 0.0f;
    } else {
        if (turn > 0.98f) {
            turn = 0.98f;
        }
        if (angle < 0.0f) {
            turn = -turn;
        }
    }
    return turn;
}

t4Vector cComputer::calculateTargetPos()
{
    t4Vector dir = PathPos - Orientation.P;
    dir = dir * 0.1f;
    return AimTargetPos + dir;
}

// Follows the path: steers at the target, keeps to a speed zone's speed, presses the board where the path asks
// for it and boosts when it can. A jump event ahead switches to the jump setup; a target switches to the
// chase or attack behaviour.
void cComputer::followPathCruise(tCruiseCmd& cmd)
{
    const float kSpeedZoneTol = 138.8889f; // 5 km/h in cm/s; kph2cps(5.0f) loads it after mDesiredSpeed
    cmd.setCruiseTurn(calcTurn(calculateTargetPos()));

    bool isInZone;
    bool isSpeedZone = checkForSpeedZone(mDesiredSpeed, isInZone);
    if (isSpeedZone) {
        float speed = ~Velocity;
        if (speed > mDesiredSpeed + kSpeedZoneTol) {
            if (isInZone) {
                cmd.setCruiseBrake(1.0f);
            }
        } else if (speed < mDesiredSpeed - kSpeedZoneTol) {
            if (isInZone) {
                setupRecklessCrouch(cmd);
            } else {
                setupCrouch(cmd);
            }
        }
    } else {
        bool isReversed;
        if (checkForBoardPress(isReversed)) {
            float value = isReversed ? -1.0f : 1.0f;
            if (mBoardPressTimer == 0) {
                cmd.setBoardPress(-value);
                mBoardPressTimer = 60;
            } else if (mBoardPressTimer > 0) {
                if (tickFrame60() && --mBoardPressTimer <= 0) {
                    mBoardPressTimer = -1;
                }
                cmd.setBoardPress(-value);
            } else {
                cmd.setBoardPress(value);
            }
        } else {
            mBoardPressTimer = 0;
            if (BoostPowerBar >= 0.9f && UberStateSec > 0.0f && mRiderDifficulty > 50.0f) {
                cmd.BoostHeld = true;
            }
            setupCrouch(cmd);
        }
    }

    bool isPrewind;
    bool toPipe;
    bool toRail;
    bool isSpin;
    bool isFlip;
    bool isAttack = false;
    if (checkForJumpEvent(mDesiredSpeed, isPrewind, toPipe, toRail, isSpin, isFlip)) {
        mTargetID = -1;
        setCruiseLogic(0);
    } else if (checkForTargets(isAttack)) {
        if (isAttack) {
            setCruiseLogic(3);
        } else if (!SSXApp->Game->AI->getRider(mTargetID)->isHuman()) {
            setCruiseLogic(2);
        }
    }
}

// Heads for the jump: with no jump event ahead it goes back to following the path. When the jump is close and
// straight ahead it prewinds and jumps; otherwise it crouches or brakes to reach the desired speed.
void cComputer::jumpSetupCruise(tCruiseCmd& cmd)
{
    bool inRange;
    bool toPipe;
    bool toRail;
    bool spin;
    bool flip;
    if (!checkForJumpEvent(mDesiredSpeed, inRange, toPipe, toRail, spin, flip)) {
        setCruiseLogic(1);
        followPathCruise(cmd);
        return;
    }

    float turn = calcTurn(calculateTargetPos());
    cmd.setCruiseTurn(turn);
    float speed = ~Velocity;
    if (inRange && PathDistXY < 10000.0f && EA::Math::fAbs(turn) < 1.0f) {
        setupPrewindState(spin, flip, toRail, toPipe);
        cmd.JumpPressed = 1;
        cmd.JumpHeld = 1;
    } else if (speed < mDesiredSpeed - 138.8889f) {
        setupRecklessCrouch(cmd);
    } else if (mDesiredSpeed + 138.8889f < speed) {
        cmd.setCruiseBrake(1.0f);
    }
}

// Cruise logic 3 (PSP name): chases the target rider. More than 90 degrees off, it follows the path and brakes when
// the target is over 200 away and slower; otherwise it steers at a point 300 ahead of the target along its velocity,
// crouching recklessly within 15 degrees, crouching within 50, and beyond that crouching when slower and braking when
// faster. Then it switches to jumpSetupCruise at a jump event (dropping the target), to followPathCruise when no
// target is left, or to avoidTargetCruise for a target it shouldn't attack that isn't human.
void cComputer::attackTargetCruise(tCruiseCmd& cmd)
{
    cAI* ai = SSXApp->getGame()->getAI();
    cRider* target = ai->getRider(mTargetID);
    float angle = minradian(Opponents[mTargetID].Theta - PathHeading);
    float behindAngle = deg2rad(90.0f);
    float wideAngle = deg2rad(50.0f);
    float narrowAngle = deg2rad(15.0f);
    float speed = ~Velocity;
    float targetSpeed = ~target->getVelocity();
    float turn;
    if (EA::Math::fAbs(angle) > behindAngle) {
        turn = calcTurn(calculateTargetPos());
        if (Opponents[mTargetID].XYDist > 200.0f && targetSpeed < speed) {
            cmd.setCruiseBrake(1.0f);
        }
    } else {
        t4Vector dir = !target->getVelocity();
        t4Vector aim = target->getPosition() + 300.0f * dir;
        if (EA::Math::fAbs(angle) < wideAngle) {
            if (EA::Math::fAbs(angle) < narrowAngle) {
                setupRecklessCrouch(cmd);
            } else {
                setupCrouch(cmd);
            }
        } else if (speed < targetSpeed) {
            setupCrouch(cmd);
        } else if (targetSpeed < speed) {
            cmd.setCruiseBrake(1.0f);
        }
        turn = calcTurn(aim);
    }
    cmd.setCruiseTurn(turn);

    bool isPrewind;
    bool toPipe;
    bool toRail;
    bool isSpin;
    bool isFlip;
    bool isAttack = true;
    if (checkForJumpEvent(mDesiredSpeed, isPrewind, toPipe, toRail, isSpin, isFlip)) {
        mTargetID = -1;
        setCruiseLogic(0);
    } else if (!checkForTargets(isAttack)) {
        setCruiseLogic(1);
    } else if (!isAttack && !ai->getRider(mTargetID)->isHuman()) {
        setCruiseLogic(2);
    }
}

// Cruise logic 2 (PSP name): keeps out of the target rider's way while following the path. More than 90 degrees off,
// it follows the path and crouches (recklessly when slower). Otherwise, when the target is outside atan2(150,
// distance) of the heading or this rider isn't faster, it follows the path and crouches; when it is in the way and
// slower, a computer target gets the same (after re-picking the route if they share a path) and a human one leaves
// the steering at 0. Then it switches to jumpSetupCruise at a jump event (dropping the target), to followPathCruise
// when no target is left, or to attackTargetCruise for a target it should attack.
void cComputer::avoidTargetCruise(tCruiseCmd& cmd)
{
    cRider* target = SSXApp->getGame()->getAI()->getRider(mTargetID);
    float angle = minradian(Opponents[mTargetID].Theta - PathHeading);
    float behindAngle = deg2rad(90.0f);
    float speed = ~Velocity;
    float targetSpeed = ~target->getVelocity();
    float turn = 0.0f;
    if (EA::Math::fAbs(angle) > behindAngle) {
        turn = calcTurn(calculateTargetPos());
        if (speed < targetSpeed) {
            setupRecklessCrouch(cmd);
        } else {
            setupCrouch(cmd);
        }
    } else {
        float missAngle = EA::Math::fATan2(150.0f, Opponents[mTargetID].XYDist);
        if (missAngle < EA::Math::fAbs(angle) || speed <= targetSpeed) {
            turn = calcTurn(calculateTargetPos());
            setupCrouch(cmd);
        } else if (target->isComputer()) {
            if (target->getAIPath() == getAIPath()) {
                checkAIPathSwitch(false);
            }
            turn = calcTurn(calculateTargetPos());
            setupCrouch(cmd);
        }
    }
    cmd.setCruiseTurn(turn);

    bool isPrewind;
    bool toPipe;
    bool toRail;
    bool isSpin;
    bool isFlip;
    bool isAttack = false;
    if (checkForJumpEvent(mDesiredSpeed, isPrewind, toPipe, toRail, isSpin, isFlip)) {
        mTargetID = -1;
        setCruiseLogic(0);
    } else if (!checkForTargets(isAttack)) {
        setCruiseLogic(1);
    } else if (isAttack) {
        setCruiseLogic(3);
    }
}

} // namespace ssx::online::ssx3::game
