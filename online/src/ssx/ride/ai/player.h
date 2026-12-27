// Copied from SSX (2000)'s decomp (ai/player.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_PLAYER_H
#define RIDE1_AI_PLAYER_H

#include "riding.h"
#include "ai/boarderhandler.h"
#include "replay/recordheader.h"

namespace ssx::online::ssx1::ride {
class cInput;
class cPadConfigParser;
union tControlCmd;

// ONLINE: the motors of cPS2Device (input/ps2pad.cpp), for whoever has the controller to read.
class cPadMotors {
public:
    void setSmallMotor(int on, int frames);
    void setLargeMotor(int frames, float strength);
    void update(); // once a sixtieth of a second

    int SmallMotor = 0, LargeMotor = 0; // 0 or 1, and 0 to 255
    int SmallMotorFrames = -1, LargeMotorFrames = -1; // the frames left, -1 for ever
};

// The pad rumble of a player (descriptive name; SSX 3 keeps its two levels in cPlayer itself; input/padrumble.h).
class cPadRumble {
public:
    cPadRumble(cPadMotors* pad);
    void addHit(const t4Vector& velocity, const t4Vector& normal); // a hit
    void addAmount(float amount);
    void update(); // passes the level to the pad and lets it fade

    cPadMotors* Pad;
    float Level; // the rumble's level; descriptive name
};

// The player's saved state, at 0x890. Size 0xC.
struct tPlayerState {
    /* 0x0 */ int StateSize;
    /* 0x4 */ int StateMarker;
    /* 0x8 */ int RandomGrab; // descriptive name: the grab chosen while kIS_RandomGrab is held
};

// A human player's rider: takes the commands from the pad, shakes it, and records the highlights for the replay. The
// offsets are this game's; the names are SSX Tricky's.
class cPlayer : public cBoarderHandler {
public:
    cPlayer();
    virtual ~cPlayer();
    // The rider himself, the handler's virtual base (descriptive name).
    cBoarder* Rider() { return this; }
    void setInput(cInput* input, cPadConfigParser* parser); // ONLINE: with the button map read, or 0 for the default one
    void updateSpeedScale();
    bool isEventAhead(int type, float ahead);
    virtual void update();
    virtual void getControlCmd(tControlCmd* cmd);
    virtual void rumbleOnHit(const t4Vector& position, const t4Vector& a, const t4Vector& b);
    virtual void rumble(float value);
    cInput* getInput();

    /* 0x890 */ tPlayerState State;
    /* 0x89C */ int Unknown89C; // nothing uses it
    /* 0x8A0 */ cInput* Input;
    cPadMotors Motors; // ONLINE: the pad's
    cPadRumble Rumble;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_PLAYER_H */
