// Copied from SSX (2000)'s decomp (ai/control/finishlinecontrol.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/boarderanim.h"
#include "ai/boarderhandler.h"
#include "main/gametable.h"
#include "camera/camera.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
void putAtDistance__8cBoarderffi(cBoarder* rider, float first, float second);
void playFinishHoldClip(cFinishLineControl* control);
// Descriptive names.
static inline tRaceRoster& getRace(cGameData& table) { return table.Roster; }
static inline cReplay* getReplay()
{
    cGame* game = gApplication.getGame();
    cReplay* replay = game->Replay;
    ASSERT(game != 0);
    return replay;
}
int playGoodFinishClip(cFinishLineControl& control, int rider);
int playBadFinishClip(cFinishLineControl& control, int rider);
extern int kFinishClips[];
extern int kRiderFinishClipMasks[];

// Whether he has stood for a while: four seconds since the line.
int cFinishLineControl::isFinishWaitOver()
{
    return cFinishLineControlState::FinishState > cFinishLineControlState::kFinish_Stop && FinishFrames > 240;
}

// Whether he has shown how he took his place.
int cFinishLineControl::isReactionDone()
{
    return cFinishLineControlState::FinishState == cFinishLineControlState::kFinish_Hold;
}

// Brakes first if he is fast.
void cFinishLineControl::gainFocus(int previous)
{
    ASSERT(previous != 3);
    if (Speed > 277.77777f) {
        cFinishLineControlState::FinishState = cFinishLineControlState::kFinish_Brake;
    } else {
        cFinishLineControlState::FinishState = cFinishLineControlState::kFinish_Stop;
    }
    FinishFrames = 0;
}

// What a rider does after the line: slows down, stops, and shows how he took his place.
void cFinishLineControl::update(const tControlCmd& cmd)
{
    FinishFrames += tickFrame60();
    bool isLate = FinishFrames > 300;
    switch (cFinishLineControlState::FinishState) {
    case cFinishLineControlState::kFinish_Brake:
        setupCrouchBrake(0.0f, 1.0f);
        if (isLate || EA::Math::fAbs(Brake.X) == 1.0f || Speed < 277.77777f) {
            setupLean(0.0f);
            cFinishLineControlState::FinishState = cFinishLineControlState::kFinish_Stop;
        }
        break;
    case cFinishLineControlState::kFinish_Stop:
        moveCrouch(0.0f);
        setupLean(0.0f);
        moveBrake(0.0f);
        Velocity *= tickKeep(0.93f);
        Speed *= tickKeep(0.93f);
        if (isLate || (Brake.X == 0.0f && Lean.X == 0.0f)) {
            RiderAnim->play(kAID_R_CRUISE2FINISH, 0, kClipPoint_Start);
            cFinishLineControlState::FinishState = cFinishLineControlState::kFinish_StandUp;
            Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
            Speed = 0.0f;
        }
        break;
    case cFinishLineControlState::kFinish_StandUp:
        Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        Speed = 0.0f;
        if (isLate || RiderAnim->isClipFinished()) {
            tRaceRoster& race = getRace(gGameData);
            int mode = race.Mode;
            if (mode == kGameModeCircuitShowoff || mode == kGameModePracticeShowoff) {
                if (getShowoffMedal(getRaceStats().Score,
                                  race.Track) == kMedalNone) {
                    playBadFinishClip(*this, Entry->TrickSet);
                } else {
                    playGoodFinishClip(*this, Entry->TrickSet);
                }
            } else {
                if (RaceRanking < (getRace(gGameData).NumPlayers + 1) / 2) {
                    playGoodFinishClip(*this, Entry->TrickSet);
                } else {
                    playBadFinishClip(*this, Entry->TrickSet);
                }
            }
            setMotionState(MS_Static);
            cFinishLineControlState::FinishState = cFinishLineControlState::kFinish_Reaction;
        }
        break;
    case cFinishLineControlState::kFinish_Reaction:
        if (RiderAnim->isClipFinished()) {
            playFinishHoldClip(this);
            cFinishLineControlState::FinishState = cFinishLineControlState::kFinish_Hold;
        }
        break;
    case cFinishLineControlState::kFinish_Hold:
        break;
    }
}

// Whether the rider has the clip.
static inline int riderHasClip(int rider, int line)
{
    ASSERT(line >= 0);
    return (kRiderFinishClipMasks[rider] >> line) & 1;
}

// Plays one of the clips the rider has, picked at random: the seven for a good result: a medal, or a place in the first half.
int playGoodFinishClip(cFinishLineControl& control, int rider)
{
    int clip = _AIrand() % 7;
    while (!riderHasClip(rider, clip)) {
        clip++;
        if (clip == 7) {
            clip = 0;
        }
    }
    return control.RiderAnim->play(kFinishClips[clip], 0, kClipPoint_Start);
}

// Plays one of the clips the rider has, picked at random: the ones after the seven, for a bad result.
int playBadFinishClip(cFinishLineControl& control, int rider)
{
    int clip = _AIrand() % 9 + 7;
    while (!riderHasClip(rider, clip)) {
        clip++;
        if (clip == 9) {
            clip = 7;
        }
    }
    return control.RiderAnim->play(kFinishClips[clip], 0, kClipPoint_Start);
}

// Plays one of the clips the rider has, picked at random: four of the bad result's; nothing calls it.
int playBadFinishClip2(cFinishLineControl& control, int rider)
{
    int clip = (_AIrand() & 3) + 9;
    while (!riderHasClip(rider, clip)) {
        clip++;
        if (clip == 4) {
            clip = 9;
        }
    }
    return control.RiderAnim->play(kFinishClips[clip], 0, kClipPoint_Start);
}

// Starts the second half of the pose he holds at the finish.
void playFinishHoldClip(cFinishLineControl* control)
{
    switch (control->RiderAnim->CurrentAnimID) {
    case kAID_Finish0To:
        control->RiderAnim->play(kAID_Finish0Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish1To:
        control->RiderAnim->play(kAID_Finish1Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish2To:
        control->RiderAnim->play(kAID_Finish2Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish3To:
        control->RiderAnim->play(kAID_Finish3Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish4To:
        control->RiderAnim->play(kAID_Finish4Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish5To:
        control->RiderAnim->play(kAID_Finish5Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish6To:
        control->RiderAnim->play(kAID_Finish6Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish7To:
        control->RiderAnim->play(kAID_Finish7Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish8To:
        control->RiderAnim->play(kAID_Finish8Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish9To:
        control->RiderAnim->play(kAID_Finish9Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish10To:
        control->RiderAnim->play(kAID_Finish10Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish11To:
        control->RiderAnim->play(kAID_Finish11Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish12To:
        control->RiderAnim->play(kAID_Finish12Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish13To:
        control->RiderAnim->play(kAID_Finish13Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish14To:
        control->RiderAnim->play(kAID_Finish14Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish15To:
        control->RiderAnim->play(kAID_Finish15Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish16To:
        control->RiderAnim->play(kAID_Finish16Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish17To:
        control->RiderAnim->play(kAID_Finish17Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish18To:
        control->RiderAnim->play(kAID_Finish18Hold, 0, kClipPoint_Start);
        break;
    case kAID_Finish19To:
        control->RiderAnim->play(kAID_Finish19Hold, 0, kClipPoint_Start);
        break;
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

void cVoidControl::update(const tControlCmd& cmd)
{
}

// Shows the rider again, and takes the black off the view.
void cResetWaitControl::loseFocus(int next)
{
    Opacity = 1.0f;
    FadeAlpha = 0.0f;
    if (ViewIndex >= 0) {
        gApplication.getGame()->OverlayMan->hideOverlay(kOverlayBlackFade, ViewIndex);
    }
}

void cResetWaitControl::gainFocus(int previous)
{
    cResetWaitControlState::WaitSec = 0.0f;
}

// Fades the rider and then his player's picture out, and puts him back after 0.8 seconds, which ends the control
// (loseFocus shows both again at once).
void cResetWaitControl::update(const tControlCmd& cmd)
{
    cResetWaitControlState::WaitSec += TICK_DT;
    Opacity = bracket(0.0f, (0.5f - cResetWaitControlState::WaitSec) * 2.0f, 1.0f);
    if (cResetWaitControlState::WaitSec > 0.2f) {
        if (ViewIndex >= 0) {
            gApplication.getGame()->OverlayMan->showOverlay(kOverlayBlackFade, ViewIndex);
        }
        FadeAlpha = bracket(0.0f, 1.0f - (0.5f - cResetWaitControlState::WaitSec) / 0.3f, 1.0f);
    }
    if (cResetWaitControlState::WaitSec > 0.8f) {
        if (ResetDistanceLeft < 0.0f) {
            putAtPath(ResetHeight);
        } else {
            putAtDistance(ResetDistanceLeft, ResetHeight, 0);
        }
    }
}

// Writes its state to a frame of the replay.

// Reads its state back from a frame of the replay.

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
int kFinishClips[20] = {
    kAID_Finish0To, kAID_Finish1To, kAID_Finish2To, kAID_Finish3To, kAID_Finish4To,
    kAID_Finish5To, kAID_Finish6To, kAID_Finish7To, kAID_Finish8To, kAID_Finish9To,
    kAID_Finish10To, kAID_Finish11To, kAID_Finish12To, kAID_Finish13To, kAID_Finish14To,
    kAID_Finish15To, kAID_Finish16To, kAID_Finish17To, kAID_Finish18To, kAID_Finish19To,
};

// A bit for each of kFinishClips's lines that a rider has.
int kRiderFinishClipMasks[8] = { 0xF7FBF, 0xF7FEB, 0xF7FBB, 0xFFFFF, 0xFFFFF, 0xF7FEF, 0xFFFFF, 0xF7FEB };
} // namespace ssx::online::ssx1::ride
