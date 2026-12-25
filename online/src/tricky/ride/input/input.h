// Copied from SSX Tricky's decomp (input/input.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_INPUT_INPUT_H
#define RIDE_INPUT_INPUT_H

#include "riding.h"
#include "input/padcache.h"

namespace ssx::online::tricky::ride {
class cPadDevice;
// What a player can do with the buttons (the type's name is SSX 3's). The grabs are numbered as in kTrickInputs, which has each
// one's animation beside its number; the others are in the order of the list IS_BOOL in data/config/btnmap*.dat, whose names
// they have.
enum eInputStates {
    kIS_CanadianBacon = 0,
    kIS_ChickenSalad = 1,
    kIS_Crail = 2,
    kIS_Cross = 3,
    kIS_Experimental = 4,
    kIS_FlyingSquirrel = 5,
    kIS_Indy = 6,
    kIS_Iguana = 7,
    kIS_Japan = 8,
    kIS_Lein = 9,
    kIS_Melancholy = 10,
    kIS_Method = 11,
    kIS_Mute = 12,
    kIS_Nosegrab = 13,
    kIS_Nuclear = 14,
    kIS_RoastBeef = 15,
    kIS_Rocket = 16,
    kIS_Seatbelt = 17,
    kIS_Skunk = 18,
    kIS_Slob = 19,
    kIS_Spaghetti = 20,
    kIS_Stiffy = 21,
    kIS_Stalefish = 22,
    kIS_Stalemaskey = 23,
    kIS_SwissCheese = 24,
    kIS_Tailgrab = 25,
    kIS_NoGrab = 26,
    kIS_Antic = 27,
    kIS_AnticAbort = 28,
    kIS_Boost = 29,
    kIS_CameraToggle = 30,
    kIS_CameraReverse = 31,
    kIS_Tweak = 32,
    kIS_LateSpinMode = 33,
    kIS_RailSpinMode = 34,
    kIS_PrewindTurnMode = 35,
    kIS_RandomGrab = 36,
    kIS_Reset = 37,
    kIS_ShoveLeft = 38,
    kIS_ShoveRight = 39,
    kIS_LessonWait = 40,
    kIS_Num = 41,
};

// What a player can do with the sticks, in the order of the list IS_ANALOG in data/config/btnmap*.dat, whose names they have.
// Descriptive name of the type.
enum eInputAxes {
    kISAxis_Brake = 0,
    kISAxis_Crouch = 1,
    kISAxis_Spin = 2,
    kISAxis_Flip = 3,
    kISAxis_Turn = 4,
    kISAxis_ShoveSide = 5,
    kISAxis_ShoveFwd = 6,
    kISAxis_RailSpin = 7,
    kISAxis_LateSpin = 8,
    kISAxis_LateFlip = 9,
    kISAxis_AirTurn = 10,
    kISAxis_AirTilt = 11,
    kISAxis_PrewindTurn = 12,
    kISAxis_PrewindSpin = 13,
    kISAxis_PrewindFlip = 14,
    kISAxis_GateRock = 15,
    kISAxis_Num = 16,
};

// The stick directions an axis can be read from: the left and right stick and the d-pad, each whole or only one way. The names
// are those of kPadButtonNames (input/input.cpp). Descriptive name of the type.
enum ePadAnalog {
    ANALOG_NULL = 0x0,
    ANALOG_JOY_L_X = 0x1,
    ANALOG_JOY_L_POS_X = 0x2,
    ANALOG_JOY_L_NEG_X = 0x4,
    ANALOG_JOY_L_Y = 0x8,
    ANALOG_JOY_L_POS_Y = 0x10,
    ANALOG_JOY_L_NEG_Y = 0x20,
    ANALOG_JOY_R_X = 0x40,
    ANALOG_JOY_R_POS_X = 0x80,
    ANALOG_JOY_R_NEG_X = 0x100,
    ANALOG_JOY_R_Y = 0x200,
    ANALOG_JOY_R_POS_Y = 0x400,
    ANALOG_JOY_R_NEG_Y = 0x800,
    ANALOG_PAD_X = 0x1000,
    ANALOG_PAD_POS_X = 0x2000,
    ANALOG_PAD_NEG_X = 0x4000,
    ANALOG_PAD_Y = 0x8000,
    ANALOG_PAD_POS_Y = 0x10000,
    ANALOG_PAD_NEG_Y = 0x20000,
    // Descriptive names: all of a stick, all sideways, and all that go only one way.
    ANALOG_JOY_L_ALL = 0x3F,
    ANALOG_JOY_R_ALL = 0xFC0,
    ANALOG_PAD_ALL = 0x3F000,
    ANALOG_ALL_X = 0x71C7,
    ANALOG_ALL_POS = 0x12492,
    ANALOG_ALL_NEG = 0x24924,
};

// The controls of one player: which buttons and sticks of a pad do what.
class cInput {
public:
    // Descriptive name: what an axis is read from.
    struct tAxis {
        int Inputs; // ePadAnalog
        int Inverted;
    };

    // Descriptive names: the tests that isExact, isAny, isExactPressed and isAnyPressed below make.
    virtual bool checkExact(int index);
    virtual bool checkAny(int index);
    virtual bool checkExactPressed(int index);
    virtual bool checkAnyPressed(int index);

    // Descriptive name: gives the player a pad with the default controls.
    void setDefaults(cPadDevice* pad);

    // An index is one of eInputStates here.
    // Descriptive name: whether the buttons held are exactly those of a control.
    bool isExact(int index);
    // Descriptive name: whether the buttons that just went down are exactly those of a control.
    bool isExactPressed(int index);
    // Descriptive name: whether any of a control's buttons is held.
    int isAny(int index);
    // Descriptive name: whether any of a control's buttons just went down.
    int isAnyPressed(int index);
    // Descriptive name: sets a control's buttons, and the others that must be up for it.
    void setButtons(int index, unsigned int buttons, int others);
    // Descriptive name: sets the buttons that the texts show for a control.
    void setShownButtons(int index, int buttons);
    // Descriptive name: returns the buttons that the texts show for a control.
    int getShownButtons(int index);
    // Descriptive name: returns a control's buttons.
    unsigned int getButtons(int index);

    // An index is one of eInputAxes here.
    // Descriptive name: returns an axis's position, from -1 to 1.
    float getAxis(int index);
    // Descriptive name: returns an axis's position, 0 inside the dead zone or when it points the wrong way.
    float readAxis(int index);
    // Descriptive name: sets what an axis is read from, and whether it is inverted.
    void setAxis(int index, int inputs, int inverted);

    // Descriptive name: copies all the controls out.
    void getMap(unsigned int* buttons, int* masks, tAxis* axes);
    // Descriptive name: replaces all the controls.
    void setMap(unsigned int* buttons, int* masks, tAxis* axes);

    // Descriptive name: returns the pad the controls are on.
    cPadDevice* getPad();

    // Descriptive names.
    /* 0x000 */ cPadDevice* Pad;
    /* 0x004 */ unsigned int Buttons[kIS_Num]; // PAD_NONE: the control has none
    /* 0x0A8 */ int Masks[kIS_Num]; // the buttons that isExact looks at
    /* 0x14C */ tAxis Axes[kISAxis_Num];
    /* 0x1CC */ int ShownButtons[kIS_Num]; // for the rider's own kind of board, whichever they ride
    /* 0x270 */ // vtable pointer
};

// Descriptive name: a control in a button map file: its buttons, and the others that must be up for it.
struct tInputPair {
    int Buttons;
    int Others;
};

// Descriptive name: reads a button map file, a text with three lists of controls.
class cPadConfigParser {
public:
    cPadConfigParser() : Text(0), Remaining(0), NumBools(0), NumBoolGrabs(0), NumAnalogs(0) {}
    ~cPadConfigParser() {}

    // Descriptive name: reads data/config/btnmap<index>.dat; whether all of it is there.
    int load(const char* text, int size);

    // The list IS_BOOL: the controls from kIS_Antic on.
    // Descriptive name: adds a control.
    void addBool(const char* buttons, const char* others);
    // Descriptive name: returns a control's buttons.
    int getBoolButtons(int index);
    // Descriptive name: returns the buttons that must be up for a control.
    int getBoolOthers(int index);

    // The list IS_BOOLGRAB: the buttons for the rows of kTrickInputs.
    // Descriptive name: adds a grab.
    void addBoolGrab(const char* buttons, const char* others);
    // Descriptive name: returns a grab's buttons.
    int getBoolGrabButtons(int index);
    // Descriptive name: returns the buttons that must be up for a grab.
    int getBoolGrabOthers(int index);

    // The list IS_ANALOG: the axes.
    // Descriptive name: adds an axis.
    void addAnalog(const char* inputs, const char* inverted);
    // Descriptive name: returns what an axis is read from.
    int getAnalogInputs(int index);
    // Descriptive name: returns whether an axis is inverted.
    int getAnalogInverted(int index);

    // Descriptive name: reads the three lists.
    void parse();
    // Descriptive name: turns a list of button names into their mask.
    int parseButtons(const char* names);
    // Descriptive name: goes to the first entry of a list; whether it was found.
    int findEntry(const char* name);
    // Descriptive name: whether a list ends here.
    int isAtEnd();
    // Descriptive name: skips white space; whether any text is left.
    int skipSpace();
    // Descriptive name: goes to the start of the next line; whether any text is left.
    int nextLine();

    // Descriptive names.
    /* 0x00 */ const char* Text;
    /* 0x04 */ int Remaining; // characters left in Text
    /* 0x08 */ int NumBools;
    /* 0x0C */ int NumBoolGrabs;
    /* 0x10 */ int NumAnalogs;
    /* 0x14 */ tInputPair Bools[kIS_Num - kIS_Antic];
    /* 0x84 */ tInputPair BoolGrabs[15];
    /* 0xFC */ cInput::tAxis Analogs[kISAxis_Num];
};

// Descriptive names: give a control or an axis what a button map file has for it, and set the buttons that are shown for it.
#define setMappedButtons(input, parser, state) \
    input->setButtons(state, parser.getBoolButtons(state - kIS_Antic), parser.getBoolOthers(state - kIS_Antic))
#define setMappedShownButtons(input, parser, state) \
    input->setShownButtons(state, parser.getBoolButtons(state - kIS_Antic))
#define setMappedAxis(input, parser, axis) \
    input->setAxis(axis, parser.getAnalogInputs(axis), parser.getAnalogInverted(axis))

} // namespace ssx::online::tricky::ride

#endif /* RIDE_INPUT_INPUT_H */
