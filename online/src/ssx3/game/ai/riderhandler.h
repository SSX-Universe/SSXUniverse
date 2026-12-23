// Copied from SSX 3 (the decomp's src/ai/riderhandler.h).
#ifndef AI_RIDERHANDLER_H
#define AI_RIDERHANDLER_H

#include "common.h"
#include "ai/riderstates.h"
#include "ai/rider.h"
#include "ai/motion/groundmotion.h"
#include "ai/motion/airmotion.h"
#include "ai/motion/wipeoutmotion.h"
#include "ai/motion/staticmotion.h"
#include "ai/motion/railslidemotion.h"
#include "ai/motion/handplantmotion.h"
#include "ai/control/cruisecontrol.h"
#include "ai/control/boardpresscontrol.h"
#include "ai/control/prewindcontrol.h"
#include "ai/control/bumpcontrol.h"
#include "ai/control/naturalaircontrol.h"
#include "ai/control/spincontrol.h"
#include "ai/control/gatecontrol.h"
#include "ai/control/railslidecontrol.h"
#include "ai/control/wipeoutcontrol.h"
#include "ai/control/resetcontrol.h"
#include "ai/control/finishlinecontrol.h"
#include "ai/control/handplantcontrol.h"
#include "ai/control/ubergrindcontrol.h"
#include "ai/control/voidcontrol.h"
#include "outside.h"
#include "visualfx/boardsparkfx.h"
#include "visualfx/boardwakefx.h"
#include "visualfx/dynamicsprayfx.h"
#include "visualfx/boardtrailfx.h"
#include "visualfx/speedboostfx.h"
#include "visualfx/trickboostfx.h"
#include "visualfx/airstreamer.h"
#include "visualfx/angerfx.h"
#include "visualfx/punchfx.h"
#include "visualfx/cheatfx.h"
#include "render/playerlights.h"

namespace ssx::online::ssx3::game {

class cRider;
union tControlCmd;
class cReplayFramePtr;

// Drives a rider's physics state machine. The PS2 offsets differ from the PSP build (MotionState is at 0x7F4
// there). Only the members used by decompiled code are declared.
class cRiderHandler : public cGroundMotion,
                      public cAirMotion,
                      public cWipeoutMotion,
                      public cStaticMotion,
                      public cRailslideMotion,
                      public cHandplantMotion,
                      public cCruiseControl,
                      public cBoardPressControl,
                      public cPrewindControl,
                      public cBumpControl,
                      public cNaturalAirControl,
                      public cSpinControl,
                      public cGateControl,
                      public cRailslideControl,
                      public cWipeoutControl,
                      public cResetControl,
                      public cFinishLineControl,
                      public cHandplantControl,
                      public cUberGrindControl,
                      public cVoidControl,
                      public cBoardWakeFX,
                      public cBoardSparkFX,
                      public cBoardTrailFX,
                      public cSpeedBoostFX,
                      public cTrickBoostFX,
                      public cAirStreamerFX,
                      public cAngerFX,
                      public cPlayerIndicatorFX,
                      public cDynamicSprayFX,
                      public cPunchFX,
                      public cCheatFX,
                      public cPlayerLights {
public:
    cRiderHandler();
    ~cRiderHandler() {}
    // PSP names.
    void resetRiderFX();
    void updateRiderFX(bool unknown);
    eMotionState _getMotionState() const { return MotionState; }
    eControlState _getControlState() const { return ControlState; }
    const char* _getMotionStateName() const;
    const char* _getControlStateName() const;
    void renderRiderFX();
    // Passes a landing (position, normal, surface, speed) on to the dynamic spray effect. See docs/unnamed_symbols.md.
    void addLandingSpray(const t4Vector& pos, const t4Vector& normal, int surface, float speed);
    void _setMotionState(eMotionState state);
    void _setControlState(eControlState state);
    void loseMotionState(eMotionState state);
    void gainMotionState(eMotionState state);
    void loseControlState(eControlState state);
    void gainControlState(eControlState state);
    void resolveMotion();
    void stepMotion();
    // Overridden by cPlayer and cComputer (PSP name).
    virtual void getControlCmd(tControlCmd& cmd) = 0;
    // Slots 2 and 3 of the retail vtable (cComputer's at 0x004585F0).
    void updateControl(const tControlCmd& cmd);

    // 0x000-0x1C0: the six motion bases, 0x1C0-0x3B0: the fourteen control bases (offsets from the
    // gain/loseMotionState and gain/loseControlState switches), 0x3B0-0xD30: the eleven effect bases (the order
    // of the ctor calls; cBoardWakeFX 0x3B0, cBoardSparkFX 0x470, cBoardTrailFX 0x520, cSpeedBoostFX 0x610,
    // cTrickBoostFX 0x9C0, cAirStreamerFX 0xAD0, cAngerFX 0xAF0, cPlayerIndicatorFX 0xB00, cDynamicSprayFX
    // 0xB40, cPunchFX 0xC70, cCheatFX 0xD20), then cPlayerLights at 0xD30. Each base except cPlayerLights
    // reaches the shared cRider through its own pointer; cGroundMotion's is at 0x18.
    /* 0xDE0 */ eMotionState MotionState;
    /* 0xDE4 */ eControlState ControlState;
    // vtable pointer at 0xDE8
};

} // namespace ssx::online::ssx3::game

#endif /* AI_RIDERHANDLER_H */
