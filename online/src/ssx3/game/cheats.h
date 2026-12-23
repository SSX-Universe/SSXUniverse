// Copied from the SSX 3 port (games/ssx3/port/include/ps2/cheats.h and port/game/cheats.cpp): what the Cheats page changes
// in the game's own code. ONLINE: here they are an event's modifiers, for everybody in it, so there is no player to ask for.
#ifndef GAME_CHEATS_H
#define GAME_CHEATS_H

namespace ssx::online::ssx3::game {

class cRider;

// What an event changes about the game; as the game has it to start with. The same on every machine of a party.
struct tModifiers {
    int BoostMode = 1;           // eBoostMode: kBOOST_Normal
    int RecoveryMode = 1;        // how fast riders get up (kWRM_Normal)
    bool Spectral = false;       // the Ultra Uber of the game's own button code (cCheatFX); players only, as in the game
    bool NoSpeedLimit = false;
    bool FastAcceleration = false;
    bool NoReset = false;        // players only: a computer rider has no reset button
    float RiderSize = 1.0f;      // times their own
    float AirGravity = 1.0f;     // times the game's, while in the air
};

// How fast the rider may go, in cm/s: `limit`, the game's own, or as good as none.
float port_speed_limit(float limit);
bool port_speed_uncapped();
// What pushes the rider along the snow by itself or by boosting: `force`, or more of it.
float port_boost_force(const cRider* rider, float force);
// The game is about to put the rider back on the course by itself: whether they are kept where they are. A rider lying after
// a fall, who would have stayed there until the reset, gets up on the spot.
bool port_reset_refused(cRider* rider);

} // namespace ssx::online::ssx3::game

#endif
