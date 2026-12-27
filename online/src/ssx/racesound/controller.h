// Copied from SSX (2000)'s decomp (sound/controller.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp's header (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24) and
// rewritten for this game from sound/controller (0x2045F8-0x204960).
#pragma once

#include "speechsys.h"

namespace ssx::online::ssx1::sound {
// The whole sound system, the base of cBXAudio. This game has no crowd system: the class sits directly on
// cSpeechSys and adds no members.
class cController : public cSpeechSys {
public:
    cController(int MaxBanks, int numStreams);
    ~cController();
    // Overrides of cMonitor's slot 4 and cBankMonitor's slot 5 (SSX 3's names).
    virtual void MONITOR_Update();
    virtual void BANKMONITOR_Update(float Time);
    // Slot 10: updates the async loader, the bank monitors, the music, the speech and the streams (SSX 3's name).
    virtual void Update(float time);
};

} // namespace ssx::online::ssx1::sound
