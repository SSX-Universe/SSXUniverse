// Copied from SSX Tricky's decomp (sound/controller.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_CONTROLLER_H
#define TRICKY_SOUND_SOUND_CONTROLLER_H

#include "crowdsys.h"

namespace ssx::online::tricky::sound {
// Only what decompiled code uses is declared.
class cController : public cCrowdSys {
public:
    cController(int MaxBanks, int numStreams, eSOUNDDEF_MODE audioMode);
    ~cController();
    // Overrides of cMonitor's slot 4 and cBankMonitor's slot 7 (SSX 3's names).
    virtual void MONITOR_Update();
    virtual void BANKMONITOR_Update(float Time);
    // Updates the async loader, the crowd, the bank monitors, the music, the speech and the streams (SSX 3's name).
    void Update(float time);

    int Unknown382C; // cleared by the constructor
};

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_CONTROLLER_H */
