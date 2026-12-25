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

class cPlayerState : public cReplayRecordHeader {
public:
    /* 0x08 */ int RandomGrab; // descriptive name: the grab picked for the button of a random grab, kIS_NoGrab when it isn't held
};

class cPlayer : public cBoarderHandler, public cPlayerState {
public:
    cPlayer();
    virtual ~cPlayer();
    virtual void getControlCmd(tControlCmd* cmd);
    virtual void rumble(float amount);
    cInput* getInput() { return Input; }
    // Descriptive name: whether the AI path has an event of a type within a distance ahead of the rider.
    bool isEventAhead(int type, float distance);
    void setInput(cInput* input, cPadConfigParser* parser); // ONLINE: with the button map read, or 0 for the default one
    // Descriptive name: speeds the player up a little by how far behind the rider in CheckID they are.
    void updateSpeedScale();

    /* 0x870 */ cInput* Input;
    float Rumble; // ONLINE: how much the pad is to shake for since somebody last took it
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_PLAYER_H */
