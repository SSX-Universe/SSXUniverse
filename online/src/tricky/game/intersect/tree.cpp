// Copied from SSX Tricky's decomp (intersect/tree.cpp): changed only to run in SSX Online (// ONLINE:); the unpacking only.
#include "common.h"
#include "intersect/tree.h"

namespace ssx::online::tricky::game {
int sphTreeUnRLE(unsigned char* dest, unsigned char* src, int room)
{
    if (src == 0) {
        return 0;
    }
    unsigned char* out = dest;
    int count;
    do {
        count = *ps2_ptr_cast<signed char*>(src++);
        if (count < 0) {
            int left = -count;
            if (left > room - (out - dest)) { // ONLINE
                return 0;
            }
            do {
                *out++ = *src++;
            } while (--left);
        } else if (count != 0) {
            int left = count + 1;
            if (left > room - (out - dest)) { // ONLINE
                return 0;
            }
            do {
                *out++ = *src++;
                src--;
            } while (--left);
            src++;
        }
    } while (count != 0);
    return out - dest;
}

} // namespace ssx::online::tricky::game
