// Copied from SSX 3 (the decomp's src/ai/control/resetcontrol.cpp).
#include "common.h"
#include "outside.h"
#include "ai/control/resetcontrol.h"
#include "ai/rideranim.h"
#include "animation/animsequencer.h"
#include "ai/ridermetrix.h"
#include "path/basepath.h"
#include "path/pathsys.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// Fades the rider's view to white and back around the reset.
void cResetControl::gainFocus(eControlState prev)
{
    float* fadePercent = &FadePercent;
    *fadePercent = 0.0f;
    RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(0.0f);
    if (shouldTransition()) {
        int viewIndex = ViewIndex;
        cTransitionMan* transitions = SSXApp->getGame()->getTransitionMan(viewIndex);
        if (transitions->IsTransitionActive()) {
            transitions->EndTransition();
        }
        // ONLINE: the online engine draws the fade, by FadePercent.
    }
}

// Runs the fade: halfway through, the rider is put back on the reset path; at the end it rides on.
void cResetControl::update(const tResetCmd& cmd)
{
    float lastPercent = FadePercent;
    FadePercent = rateslide(lastPercent, 1.0f, TimeWarp * (1.5f * TICK_DT));
    if (lastPercent <= 0.5f && FadePercent > 0.5f) {
        const bool over = StartsOver; // ONLINE: in a freeride, back to where they set off
        StartsOver = false;
        if (over) {
            if (SSXApp->OnStartOver) {
                SSXApp->OnStartOver(*this, StartsAt); // the mountain there comes in first
            }
            Orientation.P = StartsAt;
            initPath(false);
            PathPos = StartsAt;
        } else {
            switchToResetPath();
            if (!IsAutoReset && isHuman()) {
                putFurtherOn(); // ONLINE: if they ask again and again
            }
        }
        const t4Vector heading = over ? StartsAlong : AIPath->getPathHeading(PathParam);
        float speed = 200.0f;
        if (cBE::getBE()->getInterface(kInt_Newrace) && cBENewRaceInterface::newRace.cGameEvent == 2) {
            speed = 1000.0f;
        }
        putAt(PathPos, heading, speed, kAID_AirCycle); // no PSP name for the anim
        cleanupAfterPutAt(true);
        if (IsAutoReset) {
            flagEventBoostPowerUp(RiderMetrix->evReset(false), 1);
        } else {
            flagEventBoostPowerUp(RiderMetrix->evReset(true), 1);
        }
    }
    if (FadePercent == 1.0f) {
        if (shouldTransition()) {
            SSXApp->getGame()->getTransitionMan(ViewIndex)->EndTransition();
        }
        RiderMetrix->evTakeoff(false, false);
        RiderAnim->getCurrentAnimSequence(kSEQR_Body)->setTimeScale(1.0f);
        setControlState(CS_NaturalAir);
        setMotionState(MS_Air);
    }
}

bool cResetControl::shouldTransition()
{
    bool transition = false;
    if (isLocal() && ViewIndex >= 0) {
        transition = true;
    }
    return transition;
}

} // namespace ssx::online::ssx3::game
