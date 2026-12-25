// Copied from SSX Tricky's decomp (lib/spch/spchrslv.cpp): changed only to run in SSX Online (// ONLINE:).
#include "spch_internal.h"

namespace ssx::online::tricky::sound {
// Takes a file of events for a channel, unless it has it already.
int iSPCH_BindData(VoxDat* bank, int channel)
{
    int unknown08, datId;
    int result = 0;
    int i;

    if (bank->Format == VOXDAT_FORMAT) {
        SPCH_GetEventDatInfo(bank, &unknown08, &datId);
        for (i = 0; i < SPCH_MAXEVENTDATS; i++) {
            if (gEventDats[i].bank && gEventDats[i].bank->datId == datId && gEventDats[i].bank->Unknown08 == unknown08) {
                return result;
            }
        }
        for (i = 0; i < SPCH_MAXEVENTDATS; i++) {
            if (gEventDats[i].bank == 0) {
                gEventDats[i].bank = bank;
                gEventDats[i].channel = channel;
                result = 1;
                break;
            }
        }
    }
    return result;
}

int SPCH_AddEventDB(VoxDat* bank, unsigned int channel)
{
    int result = 0;
    if (channel < SPCH_MAXCHANNELS) {
        result = iSPCH_BindData(bank, channel);
    }
    return result;
}

int SPCH_ResolveData(VoxDat* bank)
{
    return SPCH_AddEventDB(bank, 0);
}

} // namespace ssx::online::tricky::sound
