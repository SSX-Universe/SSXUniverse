// Copied from SSX (2000)'s decomp (input/padcache.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INPUT_PADCACHE_H
#define RIDE1_INPUT_PADCACHE_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.

// The bits of a pad's buttons. The names are those of the game's own table, kPadButtonNames (input/input.cpp), which the
// button map files use; SHIFT and SHIFT2 are L1/R1 and L2/R2. UP to LEFT, a direction by either the d-pad or the left stick,
// and SHOULDERS are descriptive names.
enum ePadButton {
    PAD_DPAD_UP = 0x1,
    PAD_DPAD_DOWN = 0x2,
    PAD_DPAD_RIGHT = 0x4,
    PAD_DPAD_LEFT = 0x8,
    PAD_SQUARE = 0x10,
    PAD_TRIANGLE = 0x20,
    PAD_CIRCLE = 0x40,
    PAD_START = 0x80,
    PAD_SELECT = 0x100,
    PAD_LSHIFT = 0x200,
    PAD_RSHIFT = 0x400,
    PAD_X = 0x800,
    PAD_LSHIFT2 = 0x1000,
    PAD_RSHIFT2 = 0x2000,
    PAD_LJOY = 0x4000,
    PAD_RJOY = 0x8000,
    PAD_LJOY_UP = 0x20000,
    PAD_LJOY_DOWN = 0x40000,
    PAD_LJOY_RIGHT = 0x80000,
    PAD_LJOY_LEFT = 0x100000,
    PAD_RJOY_UP = 0x200000,
    PAD_RJOY_DOWN = 0x400000,
    PAD_RJOY_RIGHT = 0x800000,
    PAD_RJOY_LEFT = 0x1000000,
    PAD_UP = PAD_DPAD_UP | PAD_LJOY_UP,
    PAD_DOWN = PAD_DPAD_DOWN | PAD_LJOY_DOWN,
    PAD_RIGHT = PAD_DPAD_RIGHT | PAD_LJOY_RIGHT,
    PAD_LEFT = PAD_DPAD_LEFT | PAD_LJOY_LEFT,
    PAD_SHOULDERS = PAD_LSHIFT | PAD_RSHIFT | PAD_LSHIFT2 | PAD_RSHIFT2,
};

// PAD_NONE is no button at all: a control that has none (descriptive names, both).
enum { PAD_NONE = -1 };

// A pad: its buttons and sticks. ONLINE: only those, set from outside (cPS2Device::ConvertToBxFormat).
class cPadDevice {
public:
    // Descriptive name: takes a reading: the buttons, but for the sticks', and the sticks, -1 to 1 with left and up negative.
    void read(int buttons, float leftX, float leftY, float rightX, float rightY)
    {
        LastButtons = Buttons;
        Buttons = buttons;
        LeftStickX = leftX;
        LeftStickY = leftY;
        RightStickX = rightX;
        RightStickY = rightY;
        DirectionX = (Buttons & PAD_DPAD_LEFT) ? -1.0f : (Buttons & PAD_DPAD_RIGHT) ? 1.0f : 0.0f;
        DirectionY = (Buttons & PAD_DPAD_UP) ? -1.0f : (Buttons & PAD_DPAD_DOWN) ? 1.0f : 0.0f;
        if (LeftStickX < -0.5f) {
            Buttons |= PAD_LJOY_LEFT;
        }
        if (LeftStickX > 0.5f) {
            Buttons |= PAD_LJOY_RIGHT;
        }
        if (LeftStickY < -0.5f) {
            Buttons |= PAD_LJOY_UP;
        }
        if (LeftStickY > 0.5f) {
            Buttons |= PAD_LJOY_DOWN;
        }
        if (RightStickX < -0.5f) {
            Buttons |= PAD_RJOY_LEFT;
        }
        if (RightStickX > 0.5f) {
            Buttons |= PAD_RJOY_RIGHT;
        }
        if (RightStickY < -0.5f) {
            Buttons |= PAD_RJOY_UP;
        }
        if (RightStickY > 0.5f) {
            Buttons |= PAD_RJOY_DOWN;
        }
    }

    int LastButtons = 0; // the buttons held at the reading before
    int Buttons = 0; // the buttons held, ePadButton
    float DirectionX = 0.0f;
    float DirectionY = 0.0f;
    float LeftStickX = 0.0f;
    float LeftStickY = 0.0f;
    float RightStickX = 0.0f;
    float RightStickY = 0.0f;
};

} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INPUT_PADCACHE_H */
