// Copied from SSX Tricky's decomp (ai/control/lessonwaitcontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "ai/boarderhandler.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
void cLessonWaitControl::gainFocus(int previous)
{
    RiderAnim.play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
    cLessonWaitControlState::Unknown08 = 0;
}

void cLessonWaitControl::update(const tControlCmd& cmd)
{
}

} // namespace ssx::online::tricky::ride
