// Copied from SSX 3 (the decomp's src/ai/being.h).
#ifndef AI_BEING_H
#define AI_BEING_H

#include "vector.h"

namespace ssx::online::ssx3::game {

struct tInstanceRecord;

// What riders (and other living things in the world) offer. cRider has it as a base at 0x6C0. Slot order
// from the rider's retail vtable (0x459C18) and the PSP build's method list; only the slots up to the last
// one called are declared.
class cBeing : public cZeroed {
public:
    // The defaults are inline: retail emits them, the destructor and the vtable (0x00459CC8) once
    // (#pragma implementation in inline/being_140680).
    virtual ~cBeing() {}
    virtual const t4Vector& getVelocity() const { return t4Vector::Zero; } // const: cRider overrides it
    virtual bool isIntersecting(tInstanceRecord* instance) const { return false; } // PSP signature
    virtual void applyBoost(const t4Vector& boost) {}
    virtual const t4Vector& getPosition() { return t4Vector::Zero; }
    virtual const t4Matrix& getTransform() { return t4Matrix::Identity; }
    virtual int getAIIndex() const { return 0; }
    virtual bool isHuman() const { return false; }
    virtual bool isComputer() const { return false; }
    // Names of slots 10 to 15 from the July 17 build's cBeing vtable.
    virtual void transport(const t4Matrix& mat) {}
    virtual void resetToPath() {}
    virtual void initForMission(const t4Matrix& mat) {}
    virtual void flagEventSpeedBoost(float seconds) {}
    virtual void flagEventTrickBoost(float seconds) {}
    virtual void flagEventTrickMultiplier(float multiplier) {}
};

} // namespace ssx::online::ssx3::game

#endif /* AI_BEING_H */
