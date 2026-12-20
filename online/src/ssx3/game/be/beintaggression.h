// Copied from SSX 3 (the decomp's src/be/beintaggression.h).
#ifndef BE_BEINTAGGRESSION_H
#define BE_BEINTAGGRESSION_H

#include "outside.h"

namespace ssx::online::ssx3::game {

// How riders feel about each other. Only the members that are used here.
// How hard one rider hit another (PSP names).
enum eBEAggBehaviors {
    kAGG_MILDCONTACT = 0,
    kAGG_MODCONTACT = 1,
    kAGG_HARDCONTACT = 2,
    kAGG_BERTUZZI = 3,
    kAGG_NUMBEHAVIORS = 4,
};

class cBEAggressionInterface : public cBEInterface {
public:
    static cBEAggressionInterface* getThis();
    int getAggression(int attacker, int victim);
    int getState(int attacker, int victim); // unnamed (see docs/unnamed_symbols.md)
    void applyAggression(int attacker, int victim, eBEAggBehaviors behavior);
};

} // namespace ssx::online::ssx3::game

#endif /* BE_BEINTAGGRESSION_H */
