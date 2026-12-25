// Copied from SSX Tricky's decomp (input/inputmap.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "input/input.h"

namespace ssx::online::tricky::ride {
// The grabs get no buttons here; cPlayer::setInput gives them theirs from a button map file.
void cInput::setDefaults(cPadDevice* pad)
{
    Pad = pad;
    pad->LastButtons |= pad->Buttons; // nothing held counts as just pressed

    setButtons(kIS_CanadianBacon, PAD_NONE, 0);
    setButtons(kIS_ChickenSalad, PAD_NONE, 0);
    setButtons(kIS_Crail, PAD_NONE, 0);
    setButtons(kIS_Cross, PAD_NONE, 0);
    setButtons(kIS_Experimental, PAD_NONE, 0);
    setButtons(kIS_FlyingSquirrel, PAD_NONE, 0);
    setButtons(kIS_Indy, PAD_NONE, 0);
    setButtons(kIS_Iguana, PAD_NONE, 0);
    setButtons(kIS_Japan, PAD_NONE, 0);
    setButtons(kIS_Lein, PAD_NONE, 0);
    setButtons(kIS_Melancholy, PAD_NONE, 0);
    setButtons(kIS_Method, PAD_NONE, 0);
    setButtons(kIS_Mute, PAD_NONE, 0);
    setButtons(kIS_Nosegrab, PAD_NONE, 0);
    setButtons(kIS_Nuclear, PAD_NONE, 0);
    setButtons(kIS_RoastBeef, PAD_NONE, 0);
    setButtons(kIS_Rocket, PAD_NONE, 0);
    setButtons(kIS_Seatbelt, PAD_NONE, 0);
    setButtons(kIS_Skunk, PAD_NONE, 0);
    setButtons(kIS_Slob, PAD_NONE, 0);
    setButtons(kIS_Spaghetti, PAD_NONE, 0);
    setButtons(kIS_Stiffy, PAD_NONE, 0);
    setButtons(kIS_Stalefish, PAD_NONE, 0);
    setButtons(kIS_Stalemaskey, PAD_NONE, 0);
    setButtons(kIS_SwissCheese, PAD_NONE, 0);
    setButtons(kIS_Tailgrab, PAD_NONE, 0);
    setButtons(kIS_Antic, PAD_X, 0);
    setButtons(kIS_AnticAbort, PAD_NONE, 0);
    setButtons(kIS_Boost, PAD_CIRCLE, 0);
    setButtons(kIS_CameraToggle, PAD_TRIANGLE, 0);
    setButtons(kIS_CameraReverse, PAD_X, 0);
    setButtons(kIS_Tweak, PAD_SQUARE, 0);
    setButtons(kIS_LateSpinMode, PAD_NONE, 0);
    setButtons(kIS_RailSpinMode, PAD_NONE, 0);
    setButtons(kIS_PrewindTurnMode, PAD_NONE, 0);
    setButtons(kIS_RandomGrab, PAD_NONE, 0);
    setButtons(kIS_Reset, PAD_SELECT, 0);
    setButtons(kIS_ShoveLeft, PAD_NONE, 0);
    setButtons(kIS_ShoveRight, PAD_NONE, 0);
    setButtons(kIS_LessonWait, PAD_CIRCLE, 0);
    setAxis(kISAxis_Brake, ANALOG_PAD_NEG_Y | ANALOG_JOY_L_NEG_Y, true);
    setAxis(kISAxis_Crouch, ANALOG_PAD_POS_Y | ANALOG_JOY_L_POS_Y, false);
    setAxis(kISAxis_Spin, ANALOG_PAD_X | ANALOG_JOY_L_X, true);
    setAxis(kISAxis_Flip, ANALOG_PAD_Y | ANALOG_JOY_L_Y, true);
    setAxis(kISAxis_Turn, ANALOG_PAD_X | ANALOG_JOY_L_X, false);
    setAxis(kISAxis_ShoveSide, ANALOG_JOY_R_X, false);
    setAxis(kISAxis_ShoveFwd, ANALOG_JOY_R_Y, false);
    setAxis(kISAxis_RailSpin, ANALOG_NULL, false);
    setAxis(kISAxis_LateSpin, ANALOG_NULL, false);
    setAxis(kISAxis_LateFlip, ANALOG_NULL, false);
    setAxis(kISAxis_AirTurn, ANALOG_PAD_X | ANALOG_JOY_L_X, false);
    setAxis(kISAxis_AirTilt, ANALOG_PAD_Y | ANALOG_JOY_L_Y, false);
    setAxis(kISAxis_PrewindTurn, ANALOG_NULL, false);
    setAxis(kISAxis_PrewindSpin, ANALOG_PAD_X | ANALOG_JOY_L_X, true);
    setAxis(kISAxis_PrewindFlip, ANALOG_PAD_Y | ANALOG_JOY_L_Y, true);
    setAxis(kISAxis_GateRock, ANALOG_PAD_Y | ANALOG_JOY_L_Y, false);
}

bool cInput::isExact(int index)
{
    return checkExact(index);
}

int cInput::isAny(int index)
{
    return checkAny(index);
}

bool cInput::isExactPressed(int index)
{
    return checkExactPressed(index);
}

int cInput::isAnyPressed(int index)
{
    return checkAnyPressed(index);
}

float cInput::getAxis(int index)
{
    return readAxis(index);
}

void cInput::setButtons(int index, unsigned int buttons, int others)
{
    Buttons[index] = buttons;
    Masks[index] = others | buttons;
}

void cInput::setAxis(int index, int inputs, int inverted)
{
    Axes[index].Inverted = inverted;
    Axes[index].Inputs = inputs;
}

void cInput::setShownButtons(int index, int buttons)
{
    ShownButtons[index] = buttons;
}

} // namespace ssx::online::tricky::ride
