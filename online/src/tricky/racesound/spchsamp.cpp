// Copied from SSX Tricky's decomp (lib/spch/spchsamp.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
extern unsigned int (*gExtVecs[3])(void); // only the last is called, the clock; the type of the others is a guess

void iSPCH_InitSampleRequest(SampleRequest* sample)
{
    sample->start = -1;
    sample->length = 0;
    sample->count = 0;
    sample->ids[0] = 0xFF;
    sample->ids[1] = 0xFF;
    sample->ids[2] = 0xFF;
    sample->ids[3] = 0xFF;
}

// Reads a sample's place, size and parameters from its bank's header. Its end is where the next sample with data of its
// own starts. Returns 0 if the bank doesn't have it.
int iSPCH_GetSampleSizeData(VOXBANKHDR* bank, int index, SampleRequest* out)
{
    int result = 0;
    int done = 0;
    int end = 0;

    iSPCH_InitSampleRequest(out);
    if (index < bank->width) {
        unsigned char* rec = bank->rows;
        int numparms = bank->flags & VOXBANK_NUMPARMS;
        int stride = numparms + 2;

        out->count = numparms;
        rec += index * stride;
        for (int i = 0; i < numparms && i < 4; i++) { // ONLINE: as many as there is room for
            out->ids[i] = rec[i + 2];
        }
        // Shares the data of another sample.
        if (rec[0] & 0x80) {
            index = rec[1];
            rec = bank->rows;
            rec += index * stride;
        }
        unsigned char* next = rec + stride;
        int i = index + 1;
        int scale = (bank->scale + 1) << 8;
        int start = (rec[0] << 8) + rec[1];
        start *= scale;
        out->start = start;
        while (done == 0) {
            if (i >= bank->width) {
                done = 1;
                end = bank->end * scale;
            } else if (next[0] & 0x80) {
                next += stride;
                i++;
            } else {
                done = 1;
                end = (next[0] << 8) + next[1];
                end *= scale;
            }
        }
        out->length = end - start;
        result = 1;
    }
    return result;
}

unsigned int SPCHEXT_gettick(void)
{
    unsigned int result = 0;

    if (gExtVecs[2] != 0) {
        result = gExtVecs[2]();
    }
    return result;
}

} // namespace ssx::online::tricky::sound
