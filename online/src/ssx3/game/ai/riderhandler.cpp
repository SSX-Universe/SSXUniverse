// Copied from SSX 3 (the decomp's src/ai/riderhandler.cpp).
#include "common.h"
#include "replay/replaycache.h"
#include "ai/riderhandler.h"
#include "outside.h"
#include "intersect/worldinttypes.h"
#include "world/worldcache.h"
#include "ai/airpredictor.h"
#include "ai/ridermetrix.h"
#include "ai/focusbox.h"
#include "world/world.h"
#include "render/rendertoggles.h"
#include "visualfx/renderstateman.h"
#include "worldpainter/worldpainterman.h"

namespace ssx::online::ssx3::game {

static const char* const MotionStateNames[] = { "Ground", "Air", "Wipeout", "Static", "Railslide", "Handplant" };

cRiderHandler::cRiderHandler()
{
    RiderHandler = this;
    MotionState = MS_Num;
    ControlState = CS_Num;
}

// Leaving the old state is told the new one, entering the new state is told the old one.
void cRiderHandler::_setMotionState(eMotionState state)
{
    loseMotionState(state);
    eMotionState previous = MotionState;
    MotionState = state;
    gainMotionState(previous);
}

void cRiderHandler::loseMotionState(eMotionState state)
{
    switch (MotionState) {
    case MS_Ground:
        cGroundMotion::loseFocus(state);
        break;
    case MS_Air:
        cAirMotion::loseFocus(state);
        break;
    case MS_Wipeout:
        cWipeoutMotion::loseFocus(state);
        break;
    case MS_Static:
        cStaticMotion::loseFocus(state);
        break;
    case MS_Railslide:
        cRailslideMotion::loseFocus(state);
        break;
    case MS_Handplant:
        cHandplantMotion::loseFocus(state);
        break;
    }
}

void cRiderHandler::gainMotionState(eMotionState state)
{
    switch (MotionState) {
    case MS_Ground:
        cGroundMotion::gainFocus(state);
        break;
    case MS_Air:
        cAirMotion::gainFocus(state);
        break;
    case MS_Wipeout:
        cWipeoutMotion::gainFocus(state);
        break;
    case MS_Static:
        cStaticMotion::gainFocus(state);
        break;
    case MS_Railslide:
        cRailslideMotion::gainFocus(state);
        break;
    case MS_Handplant:
        cHandplantMotion::gainFocus(state);
        break;
    }
}

void cRiderHandler::stepMotion()
{
    switch (MotionState) {
    case MS_Ground:
        cGroundMotion::step();
        break;
    case MS_Air:
        cAirMotion::step();
        break;
    case MS_Wipeout:
        cWipeoutMotion::step();
        break;
    case MS_Static:
        cStaticMotion::step();
        break;
    case MS_Railslide:
        cRailslideMotion::step();
        break;
    case MS_Handplant:
        cHandplantMotion::step();
        break;
    }
}

void cRiderHandler::resolveMotion()
{
    switch (MotionState) {
    case MS_Ground:
        cGroundMotion::resolve();
        break;
    case MS_Air:
        cAirMotion::resolve();
        break;
    case MS_Wipeout:
        cWipeoutMotion::resolve();
        break;
    case MS_Static:
        cStaticMotion::resolve();
        break;
    case MS_Railslide:
        cRailslideMotion::resolve();
        break;
    case MS_Handplant:
        cHandplantMotion::resolve();
        break;
    }
}

void cRiderHandler::_setControlState(eControlState state)
{
    loseControlState(state);
    eControlState previous = ControlState;
    ControlState = state;
    gainControlState(previous);
}

void cRiderHandler::loseControlState(eControlState state)
{
    switch (ControlState) {
    case CS_Cruise:
        cCruiseControl::loseFocus(state);
        break;
    case CS_BoardPress:
        cBoardPressControl::loseFocus(state);
        break;
    case CS_Prewind:
        cPrewindControl::loseFocus(state);
        break;
    case CS_Bump:
        cBumpControl::loseFocus(state);
        break;
    case CS_NaturalAir:
        cNaturalAirControl::loseFocus(state);
        break;
    case CS_Spin:
        cSpinControl::loseFocus(state);
        break;
    case CS_Gate:
        cGateControl::loseFocus(state);
        break;
    case CS_Railslide:
        cRailslideControl::loseFocus(state);
        break;
    case CS_Wipeout:
        cWipeoutControl::loseFocus(state);
        break;
    case CS_Reset:
        cResetControl::loseFocus(state);
        break;
    case CS_FinishLine:
        cFinishLineControl::loseFocus(state);
        break;
    case CS_Handplant:
        cHandplantControl::loseFocus(state);
        break;
    case CS_UberGrind:
        cUberGrindControl::loseFocus(state);
        break;
    case CS_Void:
        cVoidControl::loseFocus(state);
        break;
    }
}

void cRiderHandler::gainControlState(eControlState state)
{
    switch (ControlState) {
    case CS_Cruise:
        cCruiseControl::gainFocus(state);
        break;
    case CS_BoardPress:
        cBoardPressControl::gainFocus(state);
        break;
    case CS_Prewind:
        cPrewindControl::gainFocus(state);
        break;
    case CS_Bump:
        cBumpControl::gainFocus(state);
        break;
    case CS_NaturalAir:
        cNaturalAirControl::gainFocus(state);
        break;
    case CS_Spin:
        cSpinControl::gainFocus(state);
        break;
    case CS_Gate:
        cGateControl::gainFocus(state);
        break;
    case CS_Railslide:
        cRailslideControl::gainFocus(state);
        break;
    case CS_Wipeout:
        cWipeoutControl::gainFocus(state);
        break;
    case CS_Reset:
        cResetControl::gainFocus(state);
        break;
    case CS_FinishLine:
        cFinishLineControl::gainFocus(state);
        break;
    case CS_Handplant:
        cHandplantControl::gainFocus(state);
        break;
    case CS_UberGrind:
        cUberGrindControl::gainFocus(state);
        break;
    case CS_Void:
        cVoidControl::gainFocus(state);
        break;
    }
}

// tControlCmd only declares the cruise and void variants so far; the others are viewed through casts.
void cRiderHandler::updateControl(const tControlCmd& cmd)
{
    switch (ControlState) {
    case CS_Cruise:
        cCruiseControl::update(cmd.CruiseCmd);
        break;
    case CS_BoardPress:
        cBoardPressControl::update(reinterpret_cast<const tBoardPressCmd&>(cmd));
        break;
    case CS_Prewind:
        cPrewindControl::update(reinterpret_cast<const tPrewindCmd&>(cmd));
        break;
    case CS_Bump:
        cBumpControl::update(reinterpret_cast<const tBumpCmd&>(cmd));
        break;
    case CS_NaturalAir:
        cNaturalAirControl::update(reinterpret_cast<const tNaturalAirCmd&>(cmd));
        break;
    case CS_Spin:
        cSpinControl::update(reinterpret_cast<const tSpinCmd&>(cmd));
        break;
    case CS_Gate:
        cGateControl::update(reinterpret_cast<const tGateCmd&>(cmd));
        break;
    case CS_Railslide:
        cRailslideControl::update(reinterpret_cast<const tRailslideCmd&>(cmd));
        break;
    case CS_Wipeout:
        cWipeoutControl::update(reinterpret_cast<const tWipeoutCmd&>(cmd));
        break;
    case CS_Reset:
        cResetControl::update(reinterpret_cast<const tResetCmd&>(cmd));
        break;
    case CS_FinishLine:
        cFinishLineControl::update(reinterpret_cast<const tFinishLineCmd&>(cmd));
        break;
    case CS_Handplant:
        cHandplantControl::update(reinterpret_cast<const tHandplantCmd&>(cmd));
        break;
    case CS_UberGrind:
        cUberGrindControl::update(reinterpret_cast<const tUberGrindCmd&>(cmd));
        break;
    case CS_Void:
        cVoidControl::update(cmd.VoidCmd);
        break;
    }
}

// The bound lets MS_Num through, one past the end of the table, as _getControlStateName does.
const char* cRiderHandler::_getMotionStateName() const
{
    return MotionState >= 0 && MotionState <= MS_Num ? MotionStateNames[MotionState] : " -- Invalid -- ";
}

// The bound lets CS_Num through, one past the end of the table, as retail does.
const char* cRiderHandler::_getControlStateName() const
{
    return ControlState >= 0 && ControlState <= CS_Num ? ControlStateNames[ControlState] : " -- Invalid -- ";
}

void cRiderHandler::resetRiderFX()
{
    cBoardWakeFX::reset();
    cBoardSparkFX::reset();
    cBoardTrailFX::reset();
    cSpeedBoostFX::reset();
    cTrickBoostFX::reset();
    cAirStreamerFX::reset();
    cAngerFX::reset();
    cPlayerIndicatorFX::reset();
    cDynamicSprayFX::reset();
    cPunchFX::reset();
    cCheatFX::reset();
    // PORT: only what this rider sees. Retail resets every query, so that any rider put back on the course made the
    // players' tint and fog jump instead of fade; with many riders that is all the time.
    int viewIndex = getViewIndex();
    cRenderStateMan::resetQueries(static_cast<eRenderStateQueryId>(getAIIndex()));
    if (viewIndex >= 0) {
        cRenderStateMan::resetQueries(static_cast<eRenderStateQueryId>(eRSCamera0 + viewIndex));
        SSXApp->LensWiped[viewIndex] = true; // ONLINE: the HUD's drops (visualfx/splashfx.h)
    }
}

void cRiderHandler::updateRiderFX(bool unknown)
{
    if (cRenderToggles::m_DisableAIVisualFX && isComputer()) {
        return;
    }
    cPlayerLights::Clear();
    cBoardWakeFX::update();
    cBoardSparkFX::update();
    cBoardTrailFX::update();
    cSpeedBoostFX::update();
    cTrickBoostFX::update();
    cAirStreamerFX::update();
    cAngerFX::update();
    cPlayerIndicatorFX::update();
    cDynamicSprayFX::update();
    cPunchFX::update();
    // ONLINE: not cCheatFX::update, which moves the rider: Stage::Step has it, since this is only for who looks
}

void cRiderHandler::renderRiderFX()
{
    if (cRenderToggles::m_DisableAIVisualFX && isComputer()) {
        return;
    }
    cBoardWakeFX::render();
    cBoardSparkFX::render();
    cBoardTrailFX::render();
    cSpeedBoostFX::render();
    cTrickBoostFX::render();
    cAirStreamerFX::render();
    cAngerFX::render();
    cPlayerIndicatorFX::render();
    cDynamicSprayFX::render();
    cPunchFX::render();
    cCheatFX::render();
}

void cRiderHandler::addLandingSpray(const t4Vector& pos, const t4Vector& normal, int surface, float speed)
{
    cDynamicSprayFX::addLanding(pos, normal, surface, speed, 0);
}

// What _getControlStateName and _getMotionStateName return for a state with no name.
extern const char InvalidStateName[] = " -- Invalid -- ";

} // namespace ssx::online::ssx3::game
