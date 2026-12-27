// Copied from SSX (2000)'s decomp (ai/control/wipeoutcontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "ai/riderplayer.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
void cWipeOutControl::gainFocus(int previous)
{
    endHighlight();
}

// The player's stick rolls the body a little.
void cWipeOutControl::update(const tControlCmd& cmd)
{
    float second = cmd.WipeoutCmd.getAirTurn();
    float first = cmd.WipeoutCmd.getAirTilt();
    cWipeOutMotion& motion = *Handler;
    motion.cWipeoutMotionState::InputFlip = first;
    motion.cWipeoutMotionState::InputRoll = second;
    if (cmd.WipeoutCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.WipeoutCmd.Reset;
        resetToPath(101.46069f);
    }
}

void cWipeOutControl::loseFocus(int next)
{
}

// Rides on when he is up.
void cWipeOutRecoverControl::update(const tControlCmd& cmd)
{
    int anim = RiderAnim->CurrentAnimID;
    if (anim == kAID_RL_BASECYCLEFAST || anim == kAID_J_2GO) {
        setControlState(CS_Cruise);
        setMotionState(MS_Ground);
    } else if (anim == kAID_R_FAKIECRUISE) {
        setControlState(CS_FakieCruise);
        setMotionState(MS_Ground);
    }
    if (cmd.WipeoutCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.WipeoutCmd.Reset;
        resetToPath(101.46069f);
    }
}

// Rides on straight.
void cWipeOutRecoverControl::loseFocus(int next)
{
    Lean.clear();
    Crouch.clear();
    Brake.clear();
    LeanOffset.clear();
}
} // namespace ssx::online::ssx1::ride
