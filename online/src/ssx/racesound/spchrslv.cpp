// Copied from SSX (2000)'s decomp (lib/spch/spchrslv.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::ssx1::sound {
// Adds a file of events for a channel, unless four are there already or one with the same datId is.
int iSPCH_AddEventDat(VoxDat* dat, int channel)
{
    int result = 0;
    int i;

    if (dat->Format == VOXDAT_FORMAT) {
        int datId = iSPCH_GetBankNumber(dat);

        for (i = 0; i < SPCH_MAXEVENTDATS; i++) {
            if (gEventDats[i].bank && gEventDats[i].bank->datId == datId) {
                return result;
            }
        }
        for (i = 0; i < SPCH_MAXEVENTDATS; i++) {
            if (gEventDats[i].bank == 0) {
                gEventDats[i].bank = dat;
                gEventDats[i].channel = channel;
                result = 1;
                break;
            }
        }
    }
    return result;
}

int SPCH_AddEventDB(VoxDat* dat, unsigned int channel)
{
    int result = 0;
    if (channel < SPCH_MAXCHANNELS) {
        result = iSPCH_AddEventDat(dat, channel);
    }
    return result;
}

int SPCH_AddDefaultEventDB(VoxDat* dat)
{
    return SPCH_AddEventDB(dat, 0);
}

} // namespace ssx::online::ssx1::sound
