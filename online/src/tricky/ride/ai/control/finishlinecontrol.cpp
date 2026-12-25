// Copied from SSX Tricky's decomp (ai/control/finishlinecontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderhandler.h"
#include "outside.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// Whether the rider has stopped and four seconds have passed since the finish.
int cFinishLineControl::isFinishWaitOver()
{
    return FinishState > kFINISH_IntoStance && FinishFrames > 240;
}

int cFinishLineControl::isReactionDone()
{
    return FinishState == kFINISH_Done;
}

void cFinishLineControl::gainFocus(int previous)
{
    if (~Velocity > kph2cps(10.0f)) {
        FinishState = kFINISH_Brake;
    } else {
        FinishState = kFINISH_IntoStance;
    }
    FinishFrames = 0;
}

void cFinishLineControl::update(const tControlCmd& cmd)
{
    FinishFrames += tickFrame60();
    // After five seconds nothing is waited for any more.
    bool isLate = FinishFrames > 300;
    switch (FinishState) {
    case kFINISH_Brake:
        setupCrouchBrake(0.0f, 1.0f);
        if (isLate || EA::Math::fAbs(Brake.X) == 1.0f || ~Velocity < kph2cps(10.0f)) {
            setupLean(0.0f);
            FinishState = kFINISH_IntoStance;
        }
        break;
    case kFINISH_IntoStance:
        moveCrouch(0.0f);
        setupLean(0.0f);
        moveBrake(0.0f);
        Velocity *= tickKeep(0.93f);
        if (isLate || (Brake.X == 0.0f && Lean.X == 0.0f)) {
            RiderAnim.play(kAID_R_CRUISE2FINISH, 0, PLAY_FROM_START);
            FinishState = kFINISH_Stand;
            Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        }
        break;
    case kFINISH_Stand:
        Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        if (isLate || RiderAnim.isCurrentAnimEndFlag(kSEQR_Body)) {
            cGameData& data = gGameData;
            tRaceRoster& roster = data.Roster;
            // Glad about a medal, a beaten time, a lesson's trick or a place in the first half.
            if (roster.Mode == kGameModeCircuitShowoff || roster.Mode == kGameModePracticeShowoff) {
                if (getShowoffMedal(RiderMetrix.Totals.TotalPoints, roster.Course) == kMedalNone) {
                    scheduleBadReaction(1);
                } else {
                    scheduleGoodReaction(1, 0.0f);
                }
            } else if (roster.Mode == kGameModePracticeTimedRace) {
                if (RaceRanking == 0 && static_cast<float>(FinishTime) < static_cast<float>(roster.TimeToBeat)) {
                    scheduleGoodReaction(1, 0.0f);
                } else {
                    scheduleBadReaction(1);
                }
            } else if (roster.Mode == kGameModeLesson) {
                if (cAppMan::TheAppMan->Game->LessonMan->TrickDone) {
                    scheduleGoodReaction(1, 0.0f);
                } else {
                    scheduleBadReaction(1);
                }
            } else {
                if (RaceRanking < (data.Roster.Count + 1) / 2) {
                    scheduleGoodReaction(1, 0.0f);
                } else {
                    scheduleBadReaction(1);
                }
            }
            RiderAnim.play(kAID_FL_FINISHCYCLE, 0, PLAY_FROM_START);
            RiderAnim.FrameRateFactor = 0.5f;
            playGoodReaction();
            playBadReaction();
            RiderAnim.FrameRateFactor = 1.0f;
            setMotionState(MS_Static);
            FinishState = kFINISH_Reaction;
        }
        break;
    case kFINISH_Reaction:
        if (RiderAnim.getCurrentAnimCategory(kSEQR_Graft) == kANCAT_None) {
            FinishState = kFINISH_Done;
        }
        break;
    case kFINISH_Done:
        break;
    }
}

// Order matters for the match.

void cVoidControl::update(const tControlCmd& cmd)
{
}

void cResetWaitControl::loseFocus(int next)
{
    cBoarder* rider = this;
    rider->Opacity = 1.0f;
    rider->FadeAlpha = 0.0f;
    if (rider->ViewIndex >= 0) {
        cAppMan::TheAppMan->Game->OverlayMan->hideOverlay(kOverlayBlackFade, rider->ViewIndex);
    }
}

void cResetWaitControl::gainFocus(int previous)
{
    WaitSec = 0.0f;
}

// Fades the picture out and in again around the reset.
void cResetWaitControl::update(const tControlCmd& cmd)
{
    WaitSec += TICK_DT;
    float level = (0.5f - WaitSec) * 2.0f;
    Opacity = bracket(0.0f, level, 1.0f);
    if (WaitSec > 0.2f) {
        if (ViewIndex >= 0) {
            cAppMan::TheAppMan->Game->OverlayMan->showOverlay(kOverlayBlackFade, ViewIndex);
        }
        float alpha = 1.0f - (0.5f - WaitSec) / 0.3f;
        FadeAlpha = bracket(0.0f, alpha, 1.0f);
    }
    if (WaitSec > 0.8f) {
        chooseResetPath(ResetAhead);
        putAtPath(ResetHeight, 0);
    }
    if (cAppMan::TheAppMan->Game->Replay && cAppMan::TheAppMan->Game->Replay->AutoReplay) {
        FadeAlpha = 0.0f;
    }
}

} // namespace ssx::online::tricky::ride
