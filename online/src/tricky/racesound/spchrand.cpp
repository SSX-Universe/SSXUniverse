// Copied from SSX Tricky's decomp (lib/spch/spchrand.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
// How many of the last numbers iSPCH_Rand remembers. Descriptive name.
#define NUMRECENTRANDS 32

extern int gRandArrayIndex;
extern unsigned short gRandArray[NUMRECENTRANDS][2]; // each a number and its tag
extern unsigned int seedX[6];

// EA Canada's random number generator: a 192-bit number that is added to itself.
unsigned int iSPCH_EACrandom(void)
{
    unsigned int x = seedX[5] + seedX[4];
    unsigned int carry = 0;

    if (x < seedX[5] || x < seedX[4]) {
        carry = 1;
    }
    seedX[4] = x;
    x = x + seedX[3] + carry;
    carry = x < seedX[3];
    seedX[3] = x;
    x = x + seedX[2] + carry;
    carry = x < seedX[2];
    seedX[2] = x;
    x = x + seedX[1] + carry;
    carry = x < seedX[1];
    seedX[1] = x;
    x = x + seedX[0] + carry;
    seedX[0] = x;
    if (++seedX[5] == 0 && ++seedX[4] == 0 && ++seedX[3] == 0 && ++seedX[2] == 0 &&
        ++seedX[1] == 0) {
        seedX[0] = x + 1;
        x = seedX[0];
    }
    return x;
}

void iSPCH_SeedRandom(unsigned int seed)
{
    seedX[0] = (seed += 0xF22D0E56);
    seedX[1] = (seed += 0x96041893);
    seedX[2] = (seed += 0x3DF3B646);
    seedX[3] = (seed += 0x40DDE76D);
    seedX[4] = (seed += 0x97327AE1);
    seedX[5] = (seed += 0xD1A9FBE7);
}

// How many numbers with this tag ago value came up, or -1 when it isn't among the last count of them.
int iSPCH_FindRecentRand(unsigned short value, int count, unsigned short tag)
{
    int pos;
    int found;
    int i;
    int j;
    int done;

    if (count > NUMRECENTRANDS) {
        count = NUMRECENTRANDS;
    }
    pos = gRandArrayIndex;
    found = -1;
    i = 0;
    j = 0;
    done = 0;
    do {
        if (i < count) {
            if (gRandArray[pos][1] == tag) {
                i++;
                if (gRandArray[pos][0] == value) {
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
            pos += NUMRECENTRANDS;
        }
        if (j > NUMRECENTRANDS) {
            done = 1;
        }
    } while (!done);
    return found;
}

void iSPCH_AddRecentRand(unsigned short value, unsigned short tag)
{
    if (++gRandArrayIndex >= NUMRECENTRANDS) {
        gRandArrayIndex = 0;
    }
    gRandArray[gRandArrayIndex][0] = value;
    gRandArray[gRandArrayIndex][1] = tag;
}

void iSPCH_InitRandom(unsigned int seed)
{
    for (int i = 0; i < NUMRECENTRANDS; i++) {
        gRandArray[i][0] = 0xFFFF;
        gRandArray[i][1] = 0xFFFF;
    }
    gRandArrayIndex = 0;
    iSPCH_SeedRandom(seed + (seed << 16));
}

// A random number below range. It tries to find one that hasn't come up lately with the same tag, but then returns the
// number it tried last instead of the best one.
int iSPCH_Rand(int range, int tag)
{
    int depth = range / 2;
    int tries = 0;
    int stop = 0;
    int best;
    int bestAge = -1;
    int number;

    if (depth > 10) {
        depth = 10;
    }
    best = (iSPCH_EACrandom() >> 16) * range >> 16;
    do {
        int found;
        number = (iSPCH_EACrandom() >> 16) * range >> 16;
        found = iSPCH_FindRecentRand(number, depth, tag);
        if (found == -1) {
            best = number;
            stop = 1;
        } else if (bestAge < found) {
            bestAge = found;
            best = number;
        }
        if (++tries >= 32) {
            stop = 1;
        }
    } while (!stop);
    iSPCH_AddRecentRand(best, tag);
    return number;
}

unsigned int seedX[6] = { 0xF22D0E56, 0x883126E9, 0xC624DD2F, 0x702C49C, 0x9E353F7D, 0x6FDF3B64 };
int gRandArrayIndex = 0;
unsigned short gRandArray[NUMRECENTRANDS][2] = { { 0 } };

} // namespace ssx::online::tricky::sound
