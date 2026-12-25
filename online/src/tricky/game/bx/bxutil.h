// Copied from SSX Tricky's decomp (bx/bxutil.h): changed only to run in SSX Online (// ONLINE:).
#ifndef BX_BXUTIL_H
#define BX_BXUTIL_H

#include "common.h"

namespace ssx::online::tricky::game {
// A random number generator with a state of 192 bits (SSX 3's names). The game has one for everything (BXrandom) and one
// for the riders and what else a replay has to repeat (AIrandom), whose state the replay keeps.
class cRandom {
public:
    cRandom() { init(); }

    void init();
    void seed(unsigned int seed);
    unsigned int random();
    
    /* 0x00 */ unsigned int Seed[6];
};

extern cRandom BXrandom;
extern cRandom AIrandom;

void BXsrand(unsigned int seed);
unsigned int BXrand();
// Descriptive name: seeds the AI's random numbers.
void seedAIRandom(unsigned int seed);
unsigned int _AIrand();
float AIfrand(float lo, float hi);
float AIrangernd(float centre, float range);
// Descriptive name: saves the state of the AI's random numbers to a replay frame.

// The bits of a float: random mantissa bits with the exponent of 1.0 give a value in [1, 2). Descriptive names.
#define FLOAT_MANTISSA_MASK 0x7FFFFF
#define FLOAT_ONE_BITS 0x3F800000

// A random float in [0, range) (SSX 3's name).
inline float frand(float range)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (BXrand() & FLOAT_MANTISSA_MASK) | FLOAT_ONE_BITS;
    return (value.f - 1.0f) * range;
}

// A random float in [lo, hi).
inline float frand(float lo, float hi)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (BXrand() & FLOAT_MANTISSA_MASK) | FLOAT_ONE_BITS;
    return lo + (hi - lo) * (value.f - 1.0f);
}

} // namespace ssx::online::tricky::game

#endif /* BX_BXUTIL_H */
