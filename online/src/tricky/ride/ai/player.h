// Copied from SSX Tricky's decomp (ai/player.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_PLAYER_H
#define RIDE_AI_PLAYER_H

#include "riding.h"
#include "math/vector.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::ride {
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

// Descriptive name: the pad rumble of a player (SSX 3 keeps its two levels in cPlayer itself).
class cPadRumble {
public:
    cPadRumble(cPadMotors* pad);
    // Descriptive name: adds a hit to the rumble, by the speed into the surface.
    void addHit(const t4Vector& velocity, const t4Vector& normal);
    // Descriptive name: adds an amount to the rumble, up to 2.
    void addAmount(float amount);
    // Descriptive name: passes the rumble's level to the pad and lets it fade.
    void update();

    cPadMotors* Pad;
    float Level; // descriptive name: 0 for none up to 2
};

class cPlayerState : public cReplayRecordHeader {
public:
    /* 0x08 */ int RandomGrab; // descriptive name: the grab picked for the button of a random grab, kIS_NoGrab when it isn't held
};

class cPlayer : public cBoarderHandler, public cPlayerState {
public:
    cPlayer();
    virtual ~cPlayer();
    virtual void getControlCmd(tControlCmd* cmd);
    virtual void rumbleOnHit(const t4Vector& position, const t4Vector& velocity, const t4Vector& normal);
    virtual void rumble(float amount);
    cInput* getInput() { return Input; }
    // Descriptive name: whether the AI path has an event of a type within a distance ahead of the rider.
    bool isEventAhead(int type, float distance);
    void setInput(cInput* input, cPadConfigParser* parser); // ONLINE: with the button map read, or 0 for the default one
    // Descriptive name: speeds the player up a little by how far behind the rider in CheckID they are.
    void updateSpeedScale();

    /* 0x870 */ cInput* Input;
    cPadMotors Motors; // ONLINE: the pad's
    cPadRumble Vibration;
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_PLAYER_H */
