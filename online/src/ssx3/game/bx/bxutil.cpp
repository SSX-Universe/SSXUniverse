// Copied from SSX 3 (the decomp's src/bx/bxutil.cpp), the part of it for what may depend on chance.
#include "common.h"
#include "bx/bxutil.h"
#include "vector.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

static cRandom BXrandom; // ONLINE: only the camera's shaking asks for one

void BXsrand(unsigned int seed)
{
    BXrandom.seed(seed);
}

unsigned int BXrand()
{
    return BXrandom.random();
}

void cRandom::init()
{
    seed(1);
}

void cRandom::seed(unsigned int seed)
{
    uint64_t ax = seed;

    ax += 0xF22D0E56;
    Seed[0] = ax;
    ax += 0x96041893;
    Seed[1] = ax;
    ax += 0x3DF3B646;
    Seed[2] = ax;
    ax += 0x40DDE76D;
    Seed[3] = ax;
    ax += 0x97327AE1;
    Seed[4] = ax;
    ax += 0xD1A9FBE7;
    Seed[5] = ax;
}

// Adds the state to itself shifted by one word (carrying from word to word), then increments the
// state as a 192-bit counter.
unsigned int cRandom::random()
{
    unsigned int ax;
    unsigned int c = 0;

    ax = Seed[5] + Seed[4] + c;
    c = (ax < Seed[5] || ax < Seed[4]) ? 1 : 0;
    Seed[4] = ax;
    ax = ax + Seed[3] + c;
    c = ax < Seed[3];
    Seed[3] = ax;
    ax = ax + Seed[2] + c;
    c = ax < Seed[2];
    Seed[2] = ax;
    ax = ax + Seed[1] + c;
    c = ax < Seed[1];
    Seed[1] = ax;
    ax = ax + Seed[0] + c;
    c = ax < Seed[0];
    Seed[0] = ax;

    if (++Seed[5] == 0 && ++Seed[4] == 0 && ++Seed[3] == 0 && ++Seed[2] == 0 && ++Seed[1] == 0)
    {
        ++Seed[0];
        ++ax;
    }
    return ax;
}

} // namespace ssx::online::ssx3::game
