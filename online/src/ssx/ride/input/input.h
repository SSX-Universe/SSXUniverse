// Copied from SSX (2000)'s decomp (input/input.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_INPUT_INPUT_H
#define RIDE1_INPUT_INPUT_H

#include "riding.h"
#include "input/padcache.h"

namespace ssx::online::ssx1::ride {
// What a player can do with the buttons (the type's name is SSX 3's). From AllShift on, the names and the order are those of the
// list IS_BOOL in data/config/btnmap*.dat, which cPlayer::setInput stores one after the other from 27. The grabs before them are
// numbered as in kTrickInputs: updateTweak has the animation of
// each and cRiderMetrix::evReleaseGrab that animation's name in the table of trick names (Tricky has Indy before Iguana).
enum eInputStates {
    kIS_CanadianBacon = 0,
    kIS_ChickenSalad = 1,
    kIS_Crail = 2,
    kIS_Cross = 3,
    kIS_Experimental = 4,
    kIS_FlyingSquirrel = 5,
    kIS_Iguana = 6,
    kIS_Indy = 7,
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
    kIS_AllShift = 27,
    kIS_Antic = 28,
    kIS_AnticAbort = 29,
    kIS_AutoPop = 30,
    kIS_Boost = 31,
    kIS_CameraToggle = 32,
    kIS_CameraReverse = 33,
    kIS_DismissLeft = 34,
    kIS_DismissRight = 35,
    kIS_Modifier = 36,
    kIS_Tweak = 37,
    kIS_LateSpinMode = 38,
    kIS_RailSpinMode = 39,
    kIS_RandomGrab = 40,
    kIS_Reset = 41,
    kIS_StartRace = 42,
    kIS_TauntLeft = 43,
    kIS_TauntRight = 44,
    kIS_ShoveLeft = 45,
    kIS_ShoveRight = 46,
    kIS_LessonWait = 47,
    kIS_Num = 48,
};

// What a player can do with the sticks: the names and the order of the list IS_ANALOG in data/config/btnmap*.dat. Descriptive
// name of the type.
enum eInputAxes {
    kISAxis_Brake = 0,
    kISAxis_Crouch = 1,
    kISAxis_Spin = 2,
    kISAxis_Flip = 3,
    kISAxis_Turn = 4,
    kISAxis_Shove = 5,
    kISAxis_RailSpin = 6,
    kISAxis_LateSpin = 7,
    kISAxis_LateFlip = 8,
    kISAxis_AirTurn = 9,
    kISAxis_AirTilt = 10,
    kISAxis_PrewindTurn = 11,
    kISAxis_PrewindSpin = 12,
    kISAxis_PrewindFlip = 13,
    kISAxis_GateRock = 14,
    kISAxis_Num = 15,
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

// The controls of one player: which buttons and sticks of a pad do what. SSX Tricky has fewer buttons (41) and one axis more.
class cInput {
public:
    // Descriptive name: what an axis is read from.
    struct tAxis {
        int Inputs; // ePadAnalog
        int Inverted;
    };

    // Descriptive names, all of them. An index is one of eInputStates, or of eInputAxes for an axis.
    virtual bool checkExact(int index);
    virtual bool checkAny(int index);
    virtual bool checkExactPressed(int index);
    virtual bool checkAnyPressed(int index);

    float readAxis(int index);
    float getAxis(int index);
    void setButtons(int index, unsigned int buttons, int others);
    void setAxis(int index, int inputs, int inverted);
    cPadDevice* getPad();
    void clearKey();
    int getKey();

    /* 0x000 */ cPadDevice* Pad;
    /* 0x004 */ unsigned int Buttons[kIS_Num]; // PAD_NONE: the control has none
    /* 0x0C4 */ int Masks[kIS_Num]; // the buttons that checkExact looks at
    /* 0x184 */ tAxis Axes[kISAxis_Num];
    /* 0x1FC */ // vtable pointer
};

// Descriptive name: a control in a button map file: its buttons, and the others that must be up for it.
struct tInputPair {
    int Buttons;
    int Others;
};

// Descriptive name: reads a button map file (data/config/btnmap*.dat), a text with three lists: IS_BOOL has the controls from
// kIS_AllShift on, IS_BOOLGRAB the buttons for the rows of kTrickInputs, IS_ANALOG the axes.
class cPadConfigParser {
public:
    cPadConfigParser() : NumBools(0), NumBoolGrabs(0), NumAnalogs(0) {}
    ~cPadConfigParser() {}

    int load(const char* text, int size);
    int parseButtons(const char* names);
    void addBool(const char* buttons, const char* others);
    int getBoolButtons(int index);
    int getBoolOthers(int index);
    void addBoolGrab(const char* buttons, const char* others);
    void addAnalog(const char* inputs, const char* inverted);
    int getAnalogInputs(int index);
    int getAnalogInverted(int index);
    int getBoolGrabButtons(int index);
    int getBoolGrabOthers(int index);
    int skipSpace();
    int findEntry(const char* name);
    int isAtEnd();
    int nextLine();
    void parse(); // parses its text

    /* 0x00 */ const char* Text;
    /* 0x04 */ int Remaining; // characters left in Text
    /* 0x08 */ int NumBools;
    /* 0x0C */ int NumBoolGrabs;
    /* 0x10 */ int NumAnalogs;
    /* 0x14 */ tInputPair Bools[kIS_Num - kIS_AllShift];
    /* 0xBC */ tInputPair BoolGrabs[15];
    /* 0x134 */ cInput::tAxis Analogs[kISAxis_Num];
};

// Descriptive names: give a control or an axis what a button map file has for it.
#define setMappedButtons(input, parser, state) \
    input->setButtons(state, parser.getBoolButtons(state - kIS_AllShift), parser.getBoolOthers(state - kIS_AllShift))
#define setMappedAxis(input, parser, axis) \
    input->setAxis(axis, parser.getAnalogInputs(axis), parser.getAnalogInverted(axis))

// The free functions of input.cpp that take a cInput (ai/ai calls them by these names).
extern "C" {
void setDefaults(cInput* input, cPadDevice* pad); // sets up the pad and the default controls
int inputCheckExact(cInput* input, int index);
int isAny(cInput* input, int index);
int inputCheckExactPressed(cInput* input, int index);
int isAnyPressed(cInput* input, int index);
}
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_INPUT_INPUT_H */
