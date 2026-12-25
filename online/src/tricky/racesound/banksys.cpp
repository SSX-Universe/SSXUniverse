// Copied from SSX Tricky's decomp (sound/banksys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "controller.h"

namespace ssx::online::tricky::sound {
cBankSys::cBankSys(int MaxBanks, eSOUNDDEF_MODE audioMode)
    : cBankManager(MaxBanks, audioMode)
{
    gBankSys = this;
    mBank = new int[MAX_OPTS_LEVELS];
    mPatch = new int[MAX_OPTS_LEVELS];
}

cBankSys::~cBankSys()
{
    if (mBank) {
        delete[] mBank;
    }
    if (mPatch) {
        delete[] mPatch;
    }
    gBankSys = 0;
}

int cBankSys::Play2DCallback(cMonitorInstance* Inst)
{
    gBankSys->SFX_Begin(Inst->mData1, Inst->mData2);
    gBankSys->OPTS_VolControl(static_cast<float*>(Inst->mPtr));
    gBankSys->OPTS_Vol(Inst->mData3);
    gBankSys->SFX_End();
    return 1;
}

int cBankSys::SFX_End()
{
    int baseVol = OPTS_GetVol();
    if (OPTS_GetPos()) {
        OPTS_Vol(0);
    } else if (OPTS_GetVolControl()) {
        OPTS_ScaleVol(*OPTS_GetVolControl());
    }
    int inst = mInst;
    SNDSYS_entercritical();
    int handle = SNDBANK_play(BANK_Handle(mBank[inst]), mPatch[inst], OPTS_Current());
    SNDSYS_leavecritical();
    if (handle >= 0 || !OPTS_GetCloseOnEnd()) {
        cBankMonitorInstance* monitor = BANKMONITOR_Create(handle, baseVol, MONITOR_BANK);
        if (monitor) {
            monitor->SetBank(BANK_Handle(mBank[inst]), mPatch[inst]);
        }
        cDelayOpts* delay = OPTS_GetDelay();
        if (delay->mCount > 0) {
            int delayTime = 0;
            int vol = baseVol * delay->mLevel / 100;
            while (delay->mCount > 0) {
                delay->mCount--;
                delayTime += delay->mTime;
                vol = vol * delay->mFeedback / 100;
                if (vol > 127) {
                    vol = 127;
                }
                if (vol < 0) {
                    vol = 0;
                }
                if (vol == 0) {
                    break;
                }
                MONITOR_Create(delayTime, static_cast<tMonitorCallback>(&cBankSys::Play2DCallback),
                               OPTS_GetVolControl(), mBank[inst], mPatch[inst], vol, 0);
            }
        }
    }
    OPTS_Close();
    return handle;
}

cBankSys* gBankSys = 0;
// Nothing refers to these: two curves of 128 entries.
int D_00342C50[2][128] = {
    {
        35, 37, 38, 40, 41, 41, 43, 44, 45, 46, 47, 48, 49, 49, 50, 51, 51, 52, 53, 55, 57, 57, 58, 59, 60, 62, 63,
        63, 66, 67, 69, 71, 72, 72, 73, 73, 74, 75, 75, 75, 76, 76, 76, 78, 78, 78, 79, 79, 79, 79, 80, 80, 80, 81,
        81, 81, 81, 81, 82, 82, 82, 82, 82, 82, 83, 83, 83, 83, 83, 83, 83, 83, 83, 82, 82, 82, 82, 82, 82, 82, 82,
        82, 82, 82, 82, 82, 82, 83, 83, 83, 83, 83, 83, 84, 83, 84, 84, 84, 84, 84, 85, 85, 86, 86, 87, 89, 89, 91,
        92, 93, 94, 97, 98, 100, 101, 103, 105, 107, 110, 112, 115, 117, 120, 122, 123, 124, 127, 127,
    },
    {
        0, 1, 3, 5, 7, 9, 13, 15, 16, 16, 18, 20, 21, 22, 23, 24, 24, 25, 26, 26, 26, 26, 26, 26, 25, 25, 24, 24, 23,
        23, 22, 22, 21, 20, 20, 19, 18, 17, 17, 16, 15, 14, 13, 12, 11, 10, 10, 10, 9, 9, 8, 8, 8, 7, 7, 7, 6, 6, 6,
        6, 5, 5, 5, 5, 4, 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 3, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1,
        1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    },
};

} // namespace ssx::online::tricky::sound
