// Copied from SSX 3 (the decomp's src/lib/spch/spchrand.c).
#include "lib/spch/spchpriv.h"

extern unsigned int seedX[];

unsigned int iSPCH_EACrandom(void) {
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

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
unsigned int seedX[] = {0xF22D0E56, 0x883126E9, 0xC624DD2F, 0x702C49C, 0x9E353F7D, 0x6FDF3B64};
unsigned short gRandArray[32][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}};

/* 32 history pairs of {value, tag}, as iSPCH_InitRandom declares them. */
extern unsigned short gRandArray[32][2];
extern int gRandArrayIndex; /* gp+0x1768: index of the newest pair */

unsigned int iSPCH_EACrandom(void);

int iSPCH_Rand(int range, int tag) {
    int lim = range / 2;
    int tries = 0;
    int stop = 0;
    int best;
    int bestDist = -1;
    int v;
    int t;

    if (lim > 10) {
        lim = 10;
    }
    best = (iSPCH_EACrandom() >> 16) * range >> 16;
    if (tag == -1) {
        return best;
    }
    t = tag & 0xFFFF;
    do {
        int n;
        int pos;
        int found;
        int i;
        int j;
        int done;

        v = (iSPCH_EACrandom() >> 16) * range >> 16;
        n = lim;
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
    gRandArrayIndex++;
    if (gRandArrayIndex >= 32) {
        gRandArrayIndex = 0;
    }
    gRandArray[gRandArrayIndex][0] = best;
    gRandArray[gRandArrayIndex][1] = t;
    return v;
}

extern unsigned short gRandArray[32][2];
extern unsigned int seedX[];
extern int gRandArrayIndex; /* gp+0x1768 */

void iSPCH_InitRandom(int seed) {
    unsigned int v;
    int i;

    for (i = 0; i < 32; i++) {
        gRandArray[i][0] = 0xFFFF;
        gRandArray[i][1] = 0xFFFF;
    }
    seed += seed << 16;
    v = seed + 0xF22D0E56;
    seedX[0] = v;
    v += 0x96041893;
    seedX[1] = v;
    v += 0x3DF3B646;
    seedX[2] = v;
    v += 0x40DDE76D;
    seedX[3] = v;
    v += 0x97327AE1;
    seedX[4] = v;
    v += 0xD1A9FBE7;
    gRandArrayIndex = 0;
    seedX[5] = v;
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
int gRandArrayIndex = 0;
