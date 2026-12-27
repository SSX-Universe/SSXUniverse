// Copied from SSX (2000)'s decomp (ai/control/lessonwaitcontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "ai/riderplayer.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Stands and waits.
void cLessonWaitControl::gainFocus(int previous)
{
    RiderAnim->play(kAID_RL_BASECYCLEFAST, 0, kClipPoint_Start);
    cLessonWaitControlState::IdleSec = 0;
}

// While the rider waits in a lesson: a new idle clip, picked at random, a second after the last one ended.
void cLessonWaitControl::update(const tControlCmd& cmd)
{
    if (RiderAnim->CurrentAnimID == kAID_StartGateBreatheCycle) {
        cLessonWaitControlState::IdleSec += TICK_DT;
        if (cLessonWaitControlState::IdleSec > 1.0f) {
            cLessonWaitControlState::IdleSec = 0.0f;
            switch (_AIrand() % 15) {
            case 0:
                RiderAnim->play(kAID_StartGateAdjustBinding, 0, kClipPoint_Start);
                break;
            case 1:
                RiderAnim->play(kAID_StartGateAdjustGloves, 0, kClipPoint_Start);
                break;
            case 2:
                RiderAnim->play(kAID_StartGateArmCycle, 0, kClipPoint_Start);
                break;
            case 3:
                RiderAnim->play(kAID_StartGateClapOnce, 0, kClipPoint_Start);
                break;
            case 4:
                RiderAnim->play(kAID_StartGateClick2Binding, 0, kClipPoint_Start);
                break;
            case 5:
                RiderAnim->play(kAID_StartGateHerculesPose, 0, kClipPoint_Start);
                break;
            case 6:
                RiderAnim->play(kAID_StartGateMilitarySalute, 0, kClipPoint_Start);
                break;
            case 7:
                RiderAnim->play(kAID_StartGateSwayCycle, 0, kClipPoint_Start);
                break;
            case 8:
                RiderAnim->play(kAID_StartGateSwingArms, 0, kClipPoint_Start);
                break;
            case 9:
                RiderAnim->play(kAID_StartGateWave2Crowd, 0, kClipPoint_Start);
                break;
            case 10:
                RiderAnim->play(kAID_StartGateWave2Hands, 0, kClipPoint_Start);
                break;
            case 11:
                RiderAnim->play(kAID_StartGateBackStretch, 0, kClipPoint_Start);
                break;
            case 12:
                RiderAnim->play(kAID_StartGateOneLegStretch, 0, kClipPoint_Start);
                break;
            case 13:
                RiderAnim->play(kAID_StartGateSquatStretch, 0, kClipPoint_Start);
                break;
            case 14:
                RiderAnim->play(kAID_StartGateTouchToes, 0, kClipPoint_Start);
                break;
            }
        }
    }
}
} // namespace ssx::online::ssx1::ride
