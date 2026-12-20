// Copied from SSX 3 (the decomp's src/input/input.cpp).
#include "common.h"
#include "input/inputmap.h"
#include "input/input.h"

namespace ssx::online::ssx3::game {

float cInput::getValue(eInputStates state)
{
    return Map->getValue(Pad, state);
}

float cInput::getValue(int state, eButtonModifiers modifier, float c1, float c2, float c3, float c4, float c5,
                            float c6, float c7, float c8)
{
    return Map->getValue(Pad, state, modifier, c1, c2, c3, c4, c5, c6, c7, c8);
}

bool cInput::getState(eInputStates state)
{
    return Map->getState(Pad, state);
}

// The map's getState for this pad (unnamed).
bool cInput::getState(int state, eButtonModifiers modifier, float c1, float c2, float c3, float c4, float c5,
                           float c6, float c7, float c8)
{
    return Map->getState(Pad, state, modifier, c1, c2, c3, c4, c5, c6, c7, c8);
}

} // namespace ssx::online::ssx3::game
