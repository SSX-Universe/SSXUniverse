// Copied from SSX 3 (the decomp's src/input/inputpad.h).
#ifndef INPUT_INPUTPAD_H
#define INPUT_INPUTPAD_H

#include "common.h"

namespace ssx::online::ssx3::game {

// One button or axis of a pad. Size 0x1C on PS2 (bool is 4 bytes; 0x10 on PSP).
struct tButton {
    /* 0x00 */ float Value;
    /* 0x04 */ bool IsPressed;
    /* 0x08 */ bool IsReleased;
    /* 0x0C */ bool IsHeld;
    /* 0x10 */ bool IsRepeated;
    /* 0x14 */ int RepeatCount;
    /* 0x18 */ int DebounceCount;
};

// The state of a controller's buttons. Only the members used by decompiled code are declared so far.
class cInputPad {
public:
    cInputPad() { NumButtons = 0; }
    void update(int numButtons, const float* values);
    int getNumButtons() const { return NumButtons; }

    float getButtonValue(int button) const
    {
        if (button < NumButtons) {
            return Buttons[button].Value;
        }
        return 0.0f;
    }
    bool isButtonHeld(int button) const
    {
        if (button < NumButtons) {
            return Buttons[button].IsHeld;
        }
        return false;
    }
    bool isButtonPressed(int button) const
    {
        if (button < NumButtons) {
            return Buttons[button].IsPressed;
        }
        return false;
    }
    bool isButtonReleased(int button) const
    {
        if (button < NumButtons) {
            return Buttons[button].IsReleased;
        }
        return false;
    }
    bool isButtonRepeated(int button) const
    {
        if (button < NumButtons) {
            return Buttons[button].IsRepeated;
        }
        return false;
    }

    /* 0x000 */ int NumButtons;
    /* 0x004 */ tButton Buttons[24];
};

} // namespace ssx::online::ssx3::game

#endif /* INPUT_INPUTPAD_H */
