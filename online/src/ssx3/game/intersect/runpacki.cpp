// Copied from SSX 3 (the decomp's src/intersect/runpacki.cpp).
#include "common.h"
#include "intersect/tree.h"

namespace ssx::online::ssx3::game {

// Expands a run-length coded sphere tree into dest and returns its size. A negative count -n is followed by n
// literal bytes; a positive count n by one byte repeated n + 1 times; a zero count ends the data.
int sphTreeUnRLE(unsigned char* dest, unsigned char* src)
{
    if (src == 0) {
        return 0;
    }
    unsigned char* s = src;
    unsigned char* d = dest;
    signed char count = 1;
    while (count != 0) {
        count = *s++;
        if (count < 0) {
            int n = -count;
            do {
                *d++ = *s++;
            } while (--n != 0);
        } else if (count != 0) {
            int n = count + 1;
            do {
                *d++ = *s++;
                s--;
            } while (--n != 0);
            s++;
        }
    }
    return d - dest;
}

} // namespace ssx::online::ssx3::game
