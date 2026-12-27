// Copied from SSX (2000)'s decomp (lib/spch/spchrand.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
extern int gRandArrayIndex;
extern unsigned short gRandArray[32][2];
extern unsigned int seedX[6];

// EA Canada's random number generator: a 192-bit number that is added to itself.
unsigned int iSPCH_EACrandom(void)
{
    unsigned int x = seedX[5] + seedX[4];
    unsigned int c = 0;

    if (x < seedX[5] || x < seedX[4]) {
        c = 1;
    }
    seedX[4] = x;
    x = x + seedX[3] + c;
    c = x < seedX[3];
    seedX[3] = x;
    x = x + seedX[2] + c;
    c = x < seedX[2];
    seedX[2] = x;
    x = x + seedX[1] + c;
    c = x < seedX[1];
    seedX[1] = x;
    x = x + seedX[0] + c;
    seedX[0] = x;
    if (++seedX[5] == 0 && ++seedX[4] == 0 && ++seedX[3] == 0 && ++seedX[2] == 0 &&
        ++seedX[1] == 0) {
        seedX[0] = x + 1;
        x = seedX[0];
    }
    return x;
}

// Starts the generator again from a seed.
void iSPCH_SeedRandom(unsigned int seed)
{
    seedX[0] = (seed += 0xF22D0E56);
    seedX[1] = (seed += 0x96041893);
    seedX[2] = (seed += 0x3DF3B646);
    seedX[3] = (seed += 0x40DDE76D);
    seedX[4] = (seed += 0x97327AE1);
    seedX[5] = (seed += 0xD1A9FBE7);
}

// How many numbers with this tag ago v came up, or -1 when it isn't among the last n of them (32 at most).
int iSPCH_FindRecentRand(unsigned short v, int n, unsigned short t)
{
    int pos;
    int found;
    int i;
    int j;
    int done;

    if (n > 32) {
        n = 32;
    }
    pos = gRandArrayIndex;
    found = -1;
    i = 0;
    j = 0;
    done = 0;
    do {
        if (i < n) {
            if (gRandArray[pos][1] == t) {
                i++;
                if (gRandArray[pos][0] == v) {
                    done = 1;
                    found = i - 1;
                }
            }
        } else {
            done = 1;
        }
        pos--;
        j++;
        if (pos < 0) {
            pos += 32;
        }
        if (j > 32) {
            done = 1;
        }
    } while (!done);
    return found;
}

void iSPCH_AddRecentRand(unsigned short value, unsigned short tag)
{
    if (++gRandArrayIndex >= 32) {
        gRandArrayIndex = 0;
    }
    gRandArray[gRandArrayIndex][0] = value;
    gRandArray[gRandArrayIndex][1] = tag;
}

void iSPCH_InitRandom(unsigned int seed)
{
    for (int i = 0; i < 32; i++) {
        gRandArray[i][0] = 0xFFFF;
        gRandArray[i][1] = 0xFFFF;
    }
    gRandArrayIndex = 0;
    iSPCH_SeedRandom(seed + (seed << 16));
}

// A random number below range. It tries to find one that hasn't come up lately with the same tag, but then returns
// the number it tried last instead of the best one.
int iSPCH_Rand(int range, int tag)
{
    int lim = range / 2;
    int tries = 0;
    int stop = 0;
    int bestDist = -1;
    int best = 0; // set on the first try
    int v;

    if (lim > 10) {
        lim = 10;
    }
    do {
        int found;
        v = (iSPCH_EACrandom() >> 16) * range >> 16;
        found = iSPCH_FindRecentRand(v, lim, tag);
        if (found == -1) {
            best = v;
            stop = 1;
        } else if (bestDist < found) {
            bestDist = found;
            best = v;
        }
        if (++tries >= 32) {
            stop = 1;
        }
    } while (!stop);
    iSPCH_AddRecentRand(best, tag);
    return v;
}

// The unit's .data, at the end of the file (doc/data_sections.md).

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
unsigned int seedX[6] = { 0xF22D0E56, 0x883126E9, 0xC624DD2F, 0x0702C49C, 0x9E353F7D, 0x6FDF3B64 };

unsigned short gRandArray[32][2] = { 0 };

// The unit's small variables.
int gRandArrayIndex = 0;

} // namespace ssx::online::ssx1::sound
