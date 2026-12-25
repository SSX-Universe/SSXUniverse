// Copied from SSX Tricky's decomp (bx/random.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "bx/bxutil.h"

namespace ssx::online::tricky::game {
// What the state starts with (SSX 3's name).
extern const unsigned int InitSeed[6] = { 0xF22D0E56, 0x883126E9, 0xC624DD2F, 0x0702C49C, 0x9E353F7D, 0x6FDF3B64 };

void cRandom::init()
{
    memcpy(Seed, InitSeed, sizeof(Seed));
}

// The state is a 192-bit number whose highest word is Seed[0]. This adds it to itself shifted by one word, then counts it up
// by one, and returns the highest word.
unsigned int cRandom::random()
{
    unsigned int sum = Seed[5] + Seed[4];
    unsigned int carry = sum < Seed[5] || sum < Seed[4];
    Seed[4] = sum;
    sum = sum + Seed[3] + carry;
    carry = sum < Seed[3];
    Seed[3] = sum;
    sum = sum + Seed[2] + carry;
    carry = sum < Seed[2];
    Seed[2] = sum;
    sum = sum + Seed[1] + carry;
    carry = sum < Seed[1];
    Seed[1] = sum;
    sum = sum + Seed[0] + carry;
    Seed[0] = sum;

    if (++Seed[5] == 0 && ++Seed[4] == 0 && ++Seed[3] == 0 && ++Seed[2] == 0 && ++Seed[1] == 0) {
        ++Seed[0];
        ++sum;
    }
    return sum;
}

// Adds the seed to every word of InitSeed: the numbers here are the steps from one of its words to the next.
void cRandom::seed(unsigned int seed)
{
    unsigned long long word = seed;

    word += 0xF22D0E56;
    Seed[0] = word;
    word += 0x96041893;
    Seed[1] = word;
    word += 0x3DF3B646;
    Seed[2] = word;
    word += 0x40DDE76D;
    Seed[3] = word;
    word += 0x97327AE1;
    Seed[4] = word;
    word += 0xD1A9FBE7;
    Seed[5] = word;
}

// bx/bxutil.cpp

void BXsrand(unsigned int seed)
{
    BXrandom.seed(seed);
}

unsigned int BXrand()
{
    return BXrandom.random();
}

void seedAIRandom(unsigned int seed)
{
    AIrandom.seed(seed);
}

unsigned int _AIrand()
{
    return AIrandom.random();
}

// A float in [lo, hi).
float AIfrand(float lo, float hi)
{
    union {
        unsigned int i;
        float f;
    } value;

    value.i = (_AIrand() & FLOAT_MANTISSA_MASK) | FLOAT_ONE_BITS;
    return lo + (hi - lo) * (value.f - 1.0f);
}

// A float in [centre - range, centre + range).
float AIrangernd(float centre, float range)
{
    return centre + range * AIfrand(-1.0f, 1.0f);
}

cRandom BXrandom;
cRandom AIrandom;

} // namespace ssx::online::tricky::game
