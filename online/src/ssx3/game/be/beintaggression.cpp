// Copied from SSX 3 (the decomp's src/be/beintaggression.cpp).
#include "common.h"
#include "be/beintaggression.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

cBEAggressionInterface* cBEAggressionInterface::getThis()
{
    static cBEAggressionInterface only;
    return &only;
}

// The aggression state of the victim toward the attacker. ONLINE: there are no rivals yet.
int cBEAggressionInterface::getState(int attacker, int victim)
{
    return SSXApp->Aggression[victim][attacker].aggState;
}

// How angry the victim is at the attacker.
int cBEAggressionInterface::getAggression(int attacker, int victim)
{
    return SSXApp->Aggression[victim][attacker].aggLevel;
}

// Adds the hit's points to how the victim feels about the attacker: five points make a level,
// which the state limits.
void cBEAggressionInterface::applyAggression(int attacker, int victim, eBEAggBehaviors behavior)
{
    int level = SSXApp->Aggression[attacker][victim].aggLevel;
    int tick = SSXApp->Aggression[attacker][victim].tick;
    int points = 0;
    int state = SSXApp->Aggression[attacker][victim].aggState;
    switch (behavior) {
    case kAGG_MILDCONTACT:
        points = 1;
        break;
    case kAGG_MODCONTACT:
        points = 2;
        break;
    case kAGG_HARDCONTACT:
        points = 4;
        break;
    case kAGG_BERTUZZI:
        points = 6;
        break;
    }
    tick += points;
    int newLevel = tick / 5;
    int result = newLevel;
    if (level < result) {
        switch (state) {
        case kAGG_FRIEND:
            if (newLevel >= kAGG_HARD) {
                result = kAGG_MOD;
                tick = 10;
            }
            break;
        case kAGG_NEUTRAL:
            if (newLevel >= kAGG_CHASE) {
                result = kAGG_MOD;
                tick = 10;
                state = kAGG_ENEMY;
            }
            break;
        case kAGG_RIVAL:
            if (newLevel <= kAGG_NONE) {
                result = kAGG_MILD;
                tick = 5;
            } else if (newLevel >= kAGG_CHASE) {
                result = kAGG_HARD;
                tick = 15;
            }
            break;
        case kAGG_ENEMY:
            if (newLevel <= kAGG_NONE) {
                result = kAGG_MILD;
                tick = 5;
            } else if (newLevel >= kAGG_NUMLEVELS) {
                result = kAGG_CHASE;
                tick = 20;
            }
            break;
        }
    }
    SSXApp->Aggression[attacker][victim].tick = tick;
    SSXApp->Aggression[attacker][victim].aggLevel = result;
    SSXApp->Aggression[attacker][victim].aggState = state;
}

// Saves the rider count, then every rider's feelings toward each character.
// Loads what writeToReplayFrame saved.

} // namespace ssx::online::ssx3::game
