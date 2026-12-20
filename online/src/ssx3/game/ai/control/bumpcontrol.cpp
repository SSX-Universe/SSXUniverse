// Copied from SSX 3 (the decomp's src/ai/control/bumpcontrol.cpp).
#include "common.h"
#include "ai/control/bumpcontrol.h"
#include "ai/riderhandler.h"
#include "ai/rideranim.h"

namespace ssx::online::ssx3::game {

// Steers while the bump animation plays, then goes back to the control state that suits the motion state.
void cBumpControl::update(const tBumpCmd& cmd)
{
    if (checkForFinishLine()) {
        return;
    }
    if (checkForReset(cmd.Reset, eAR_None)) {
        return;
    }
    if (checkRailBoardCollisions()) {
        return;
    }

    if (getMotionState() == MS_Air) {
        setupBoostWarp(false, false);
        setupLean(0.0f);
    } else {
        setupBoostWarp(cmd.BoostHeld, cmd.BoostPressed);
        if (getMotionState() == MS_Railslide) {
            setupRailBalance(cmd.getRailBalance());
        } else {
            float turn = cmd.getCruiseTurn();
            if (Velocity * SlipDir < 0.0f) {
                turn = -turn;
            }
            setupLean(turn);
        }
    }

    setupCrouchBrake(0.0f, 0.0f);
    cRider* rider = this;
    rider->AnimLean.Terminus = 0.0f; // cSlider::RateSlide
    rider->AnimLean.Rate = tickStep(1.0f / 30.0f);

    if (RiderAnim->isCurrentAnimEndFlag(kSEQR_Body)) {
        if (getMotionState() == MS_Railslide) {
            RiderHandler->playGainFocusAnim(false);
            setControlState(CS_Railslide);
        } else {
            undoRailslideModeOrientation();
            if (getMotionState() == MS_Air) {
                setControlState(CS_NaturalAir);
            } else {
                setControlState(CS_Cruise);
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
