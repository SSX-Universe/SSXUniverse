// Copied from SSX Tricky's decomp (ai/control/wipeoutcontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "util/surfprop.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void cWipeOutControl::gainFocus(int previous)
{
    endHighlight();
}

void cWipeOutControl::update(const tControlCmd& cmd)
{
    if (cmd.WipeoutCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.WipeoutCmd.Reset;
        resetToPath(kResetHeight);
    }
}

void cWipeOutControl::loseFocus(int next)
{
}

void cWipeOutRecoverControl::update(const tControlCmd& cmd)
{
    int id = RiderAnim.getCurrentAnimID(kSEQR_Body);
    if (id == kAID_RL_BASECYCLEFAST || id == kAID_J_2GO) {
        setControlState(CS_Cruise);
        setMotionState(MS_Ground);
    } else if (id == kAID_R_FAKIECRUISE) {
        setControlState(CS_FakieCruise);
        setMotionState(MS_Ground);
    }
    if (cmd.WipeoutCmd.Reset || SurfaceType == eST_Reset) {
        IsResetFree = !cmd.WipeoutCmd.Reset;
        resetToPath(kResetHeight);
    }
}

void cWipeOutRecoverControl::loseFocus(int next)
{
    scheduleBadReaction(1);
}

} // namespace ssx::online::tricky::ride
