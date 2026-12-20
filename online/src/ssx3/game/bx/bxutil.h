// Copied from SSX 3 (the decomp's src/bx/bxutil.h), the part of it for what may depend on chance.
#ifndef BX_BXUTIL_H
#define BX_BXUTIL_H

#include "common.h"

namespace ssx::online::ssx3::game {

// Pseudo-random number generator: a 192-bit add-with-carry state. The game keeps one per stream
// (BXrandom, AIrandom, GMrandom) so replays and network games can save and restore each one.
class cRandom {
public:
    cRandom() { init(); }

    void init();
    void seed(unsigned int seed);
    unsigned int random();

    void getSeed(unsigned int* seed) { memcpy(seed, Seed, sizeof(Seed)); }
    void setSeed(unsigned int* seed) { memcpy(Seed, seed, sizeof(Seed)); }

    /* 0x00 */ unsigned int Seed[6];
};

void BXsrand(unsigned int seed);
unsigned int BXrand();
// A random float in [0, range), from the mantissa of a BXrand value. The PSP build's inline is
// frand(lo, hi); retail PS2 has no add of the low bound, so this takes only the range.
inline float frand(float range)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (BXrand() & 0x7FFFFF) | 0x3F800000;
    return (value.f - 1.0f) * range;
}
// The same with range as the first operand of the multiply (no PSP name; cMeshAnimNode::init and
// tAvalancheNode::calculate).
inline float frandScaled(float range)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (BXrand() & 0x7FFFFF) | 0x3F800000;
    return range * (value.f - 1.0f);
}
// A random float in [lo, hi) (the PSP build's two-argument frand).
inline float frand(float lo, float hi)
{
    union {
        unsigned int i;
        float f;
    } value;
    value.i = (BXrand() & 0x7FFFFF) | 0x3F800000;
    return lo + (hi - lo) * (value.f - 1.0f);
}

} // namespace ssx::online::ssx3::game

#endif
