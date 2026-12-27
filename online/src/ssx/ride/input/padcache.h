// Copied from SSX (2000)'s decomp (input/padcache.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INPUT_PADCACHE_H
#define RIDE1_INPUT_PADCACHE_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// Started from the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829). This game's matching functions check
// the members that they use; the others may still be Tricky's.

// Descriptive names (SSX Tricky's); only the values this game's code was seen to share.
enum tPadSetup {
    kPadSetup_Closed = 0,
    kPadSetup_FindMode = 1,
    kPadSetup_SetMode = 2,
    kPadSetup_WaitMode = 3,
    kPadSetup_CheckPressure = 4,
    kPadSetup_SetPressure = 5,
    kPadSetup_WaitPressure = 6,
    kPadSetup_CheckMotors = 7,
    kPadSetup_SetMotors = 8,
    kPadSetup_WaitMotors = 9,
    kPadSetup_Ready = 10,
};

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

// A pad as the menu system reads it. The vtable pointer sits at 0x34 (GCC 2.x layout). Virtuals are in the order
// of the retail vtable; the last three are pure here and filled in by cPS2Device.
class cPadDevice {
public:
    cPadDevice();
    virtual ~cPadDevice();
    virtual int hasPressure(int button); // whether a button reports pressure
    virtual float getPressure(int button); // how hard a button is pressed (0 to 1)
    virtual void setSmallMotor(int on, int frames); // runs the small motor
    virtual void setLargeMotor(int frames, float strength); // runs the large motor
    virtual void setMotorsOn(int on); // turns the motors on or off
    // SSX Tricky's class has two more slots here, which save and load the state.
    virtual int GetInputBufferSize() = 0;
    virtual void Read(void* buffer) = 0;
    virtual void ConvertToBxFormat(void* buffer) = 0;

    void updateKey();
    void clearPressed();
    void clearPressedButtons(int mask);
    void clearKey();
    int getKey();
    float getRightStickY();
    float getRightStickX();
    float getLeftStickY();
    float getLeftStickX();
    float getDirectionY();
    float getDirectionX();
    int getReleased();
    int getPressed();
    int getHeld();
    int isConnected();
    int func_00182948(); // reads Unknown00; nothing calls it

    /* 0x00 */ int Unknown00; // nothing sets it
    /* 0x04 */ int Connected; // descriptive name
    /* 0x08 */ int LastButtons; // descriptive name
    /* 0x0C */ int Buttons; // the buttons held: ePadButton
    /* 0x10 */ float DirectionX; // the d-pad: -1, 0 or 1 (left and up are -1)
    /* 0x14 */ float DirectionY;
    /* 0x18 */ float LeftStickX; // the sticks: -1 to 1, up is negative
    /* 0x1C */ float LeftStickY;
    /* 0x20 */ float RightStickX;
    /* 0x24 */ float RightStickY;
    /* 0x28 */ int Key; // the key
    /* 0x2C */ int HeldKey;
    /* 0x30 */ int RepeatCount;
    /* 0x34 */ // vtable pointer
};

// Descriptive name: one frame of a PS2 pad's input as the pad cache stores it. Size 0x2C (GetInputBufferSize).
struct tPS2PadInput {
    /* 0x00 */ unsigned char Pressures[0x10]; // one byte per button, in the order of cPadDevice's button bits
    /* 0x10 */ tBool Connected;
    /* 0x14 */ tBool HasSticks;
    /* 0x18 */ unsigned short Buttons; // the pad's own button bits, set when pressed
    /* 0x1C */ int LeftX;
    /* 0x20 */ int LeftY;
    /* 0x24 */ int RightX;
    /* 0x28 */ int RightY;
};

// The PS2 pad (size 0x1C0).
class cPS2Device : public cPadDevice {
public:
    cPS2Device(int port, int slot, int wantAnalog, int lockMode);
    virtual ~cPS2Device();
    virtual int hasPressure(int button);
    virtual float getPressure(int button);
    virtual void setSmallMotor(int on, int frames);
    virtual void setLargeMotor(int frames, float strength);
    virtual void setMotorsOn(int on);
    virtual int GetInputBufferSize();
    virtual void Read(void* buffer);
    virtual void ConvertToBxFormat(void* buffer);

    void PadReadImpl(void* buffer);

    /* 0x38 */ int Port;
    /* 0x3C */ int Slot;
    /* 0x40 */ int Reconnecting; // descriptive name
    /* 0x44 */ int MotorsOn; // 1 after construction; the motor setters do nothing while it is 0
    /* 0x48 */ tBool HasPressure; // the buttons report pressure
    /* 0x4C */ tBool IsAnalog; // the pad is in its analogue mode (id 7), with sticks; a DualShock 2 or an older one
    /* 0x50 */ int MotorsReady; // the motors are set up
    /* 0x54 */ int WantAnalog;
    /* 0x58 */ int LockMode;
    /* 0x5C */ int State; // descriptive name: the setup state machine's state (0 = port closed)
    /* 0x60 */ int ReadsSinceRequest; // reads since the last request was done
    /* 0x64 */ unsigned char Pressures[0x10]; // descriptive name: one byte per button
    /* 0x74 */ unsigned char SmallMotor; // descriptive name
    /* 0x75 */ unsigned char LargeMotor; // descriptive name
    /* 0x76 */ char Unknown76[6]; // nothing uses it
    /* 0x7C */ volatile int MotorsChanged; // descriptive name: the motor bytes need sending to the pad (volatile: PadReadImpl)
    /* 0x80 */ int SmallMotorFrames; // descriptive name: frames the small motor runs for (-1 forever)
    /* 0x84 */ int LargeMotorFrames; // descriptive name
    /* 0x88 */ char Unknown88[0xC0 - 0x88]; // nothing uses it
    /* 0xC0 */ char PadDMABuf[0x100]; // SSX 3 name: libpad's buffer for the port
};

// Buffers pad input between frames. Only the members used by decompiled code are declared.
class cPadCache {
public:
    void init(); // SSX 3 name
    void purge();
    void ReadPads();
    void ReadPads(int read);
    int GetInputs();
    cPadDevice* GetPad(int pad);
    int findKey(int* pad);
    int getKey(int pad);
    void clearAllVibrations();

    /* 0x00 */ char* Buffer;
    /* 0x04 */ int InputSize; // bytes of one frame, summed over the pads
    /* 0x08 */ unsigned int NumFrames;
    /* 0x0C */ int CacheReadPos; // SSX 3 names; frame numbers in Buffer
    // volatile as in SSX 3: ReadPads advances it in the timer thread (the vblank interrupt signals
    // cPS2ExecutionMan::_timerThreadFunc, which runs cAppMan::OnVBlankEnd, ReadPads' only caller) while the main
    // thread compares it with CacheReadPos.
    /* 0x10 */ volatile int CacheWritePos;
    /* 0x14 */ int NumPads;
    /* 0x18 */ cPadDevice* Pads[4];
};

extern cPadCache gPadCache;
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INPUT_PADCACHE_H */
