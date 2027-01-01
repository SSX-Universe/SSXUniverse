// Copied from SSX Tricky's decomp (ai/boarder.cpp): changed only to run in SSX Online (// ONLINE:).
#include <cmath>

#include "riding.h"
#include "outside.h"
#include "ai/boarder.h"
#include "ai/boarderhandler.h"
#include "bx/bxutil.h"
#include "math/eamath.h"
#include "math/quat.h"
#include "path/pathsys.h"
#include "main/riderstats.h"
#include "intersect/intersect.h"
#include "intersect/worldline.h"
#include "input/input.h"
#include "ai/animbanks.h"

namespace ssx::online::tricky::ride {
// Descriptive file name (the real one isn't known).
static tRGB BoarderMagenta = tRGB(1.0f, 0.0f, 1.0f); // descriptive names; nothing in the file uses these four
static tRGB BoarderPurple = tRGB(0.5f, 0.0f, 0.5f);
static tRGB BoarderBlue = tRGB(0.0f, 0.0f, 1.0f);
static tRGB BoarderNavy = tRGB(0.0f, 0.0f, 0.5f);

cBoarder::cBoarder()
{
    t4Vector position(0.0f, 0.0f, 0.0f, 1.0f);
    t4Vector velocity(0.0f, 0.0f, 0.0f, 0.0f);
    Position = position;
    Velocity = velocity;
    AirPredictor.setRider(this);
    LaunchAmount = 0.0f;
    SphereTree.setBones(DefaultBones);
    Opacity = 1.0f;
    ViewIndex = -1;
    mWipeoutSlideHandle = -1;
    Unknown3C = 0;
    FadeAlpha = 0;
    BoardSoundsMuted = 0;
    BoardSoundSteps = 0;
}

cBoarder::~cBoarder()
{
    dropModel(1);
}

void cBoarder::dropModel(int dropAnimations)
{
    Model.reset();
    if (dropAnimations) {
        RiderAnim.reset();
    }
}

void cBoarder::setEntry(int index, tRosterEntry* entry)
{
    AIIndex = index;
    BoardKind = entry->BoardKind;
    Entry = entry;
    IsGoofyStance = entry->IsGoofy;
}

void cBoarder::createModelBanks(int isSmall)
{
    if (isSmall) {
        Model.createBanks(330000, 5000);
    } else {
        Model.createBanks(600000, 20000);
    }
}

// Puts the rider at the start of their path and resets them.
void cBoarder::initAlways()
{
    LastImpactNormal = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    Opacity = 1.0f;
    LoCheckOffset = 0.0f;
    HiCheckOffset = 0.0f;
    NormalDivergence = 0.0f;
    AirBounceyFactor = 0.0f;
    IsResetFree = 0;
    LeanAngle = 0;
    SurfaceChanged = 0;
    PrevEventMask = 0;
    EventMask = 0;
    RailBoardTolScale.set(1.0f);
    scheduleGoodReaction(0, 0.0f);
    scheduleBadReaction(0);
    RiderAnim.reset();
    for (int i = 0; i < 50; i++) {
        DefaultBones[i] = t4Matrix::Identity;
    }
    SphereTree.setBones(Model.Parts[kModelPart_Body] ? Model.Parts[kModelPart_Body]->Matrices : 0);
    SphereTree.init(Entry->Scale);
    GroundHint.Clear();
    MotionState = MS_None;
    ControlState = CS_None;

    t4Vector direction = AIPath->getPathHeading(0.0f);
    float angle = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
    t4Vector position = t4Vector(AIPath->Start, 1.0f) + getStartGateHorizOffset() * direction;
    putAt(position, t4Vector(0.0f, 0.0f, 0.0f, 0.0f), 0, angle, 0.0f);
    if (Model.isLoaded()) {
        updateSkeleton();
    }
    setMotionState(MS_Static);
    setControlState(CS_Void);
    CurGrab = kIS_NoGrab;
    TweakState = kTweak_None;
    GrabHoldTicks = 0;
    SnowDensity = cAppMan::TheAppMan->Game->SnowDensity;
    for (int i = 0; i < kMaxRiders; i++) {
        Slots[i].CollideTick = 0;
        Slots[i].ShovedTick = Slots[i].FeltTick = -1000; // ONLINE
        Slots[i].ShovedDown = false, Slots[i].NumFelt = 0;
        Slots[i].PunchTick = 0;
        Slots[i].XYDist = 1e10f;
        Slots[i].Theta = 0.0f;
        Slots[i].StartAnger = Slots[i].Anger = Entry->Opinions[i].Anger;
        Slots[i].MaxAnger = Entry->Opinions[i].MaxAnger;
        Slots[i].AngerLimit = Entry->Opinions[i].AngerLimit;
        Slots[i].Relation = Entry->Opinions[i].Relation;
        Slots[i].Annoyance = 0;
        Slots[i].NumBumps = 0;
        Slots[i].NumHardBumps = 0;
        Slots[i].NumKnockdowns = 0;
        Slots[i].AttackPoints = 0;
    }

    const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[eST_Snow_Packed];
    SurfaceType = eST_Snow_Packed;
    ChatterMag = 0;
    PissedOff = false;
    PowderDepth1G = surface->PowderDepth1G;
    PowderDepth3G = surface->PowderDepth3G;
    SurfacePos = Position;
    IsRidingFakie = Entry->IsGoofy;
    GridCell = -1;
    PrevGridCell = -1;
    PrevRanking = -1;
    tRaceRoster* roster = gGameData.getRoster();
    RaceRanking = 0;
    TimeWarp = 1.0f;
    BoostWarp = 0.0f;
    CheckID = -1;
    StartPos = t3Vector(Position.Vector.X, Position.Vector.Y, Position.Vector.Z);
    SpeedBoostSec = 0.0f;
    TrickBoostSec = 0.0f;
    HasTrickBoost = 0;
    RideHeight = 0.0f;
    GroundAmount = 0.0f;
    ForwardDistance = 0.0f;
    WalkTurn = 0.0f;
    DistanceLeft = MinDistanceLeft = TrackPath->BaseDistanceLeft;
    PathPos = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    LapDistanceLeft = 0.0f;
    IntersectPos = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    FinishTime = -1;
    if (roster->Laps > 0) { // ONLINE: by the course's paths, as it may be another game's
        for (int i = 0; i < gPaths.NumTrackPaths; i++) {
            cEventPath* path = &gPaths.TrackPaths[i];
            tPathEventNode* event = path->findEvent(PE_Lap);
            if (event) {
                LapDistanceLeft = path->BaseDistanceLeft - event->ParamStart;
                break;
            }
        }
        LapsLeft = roster->Laps + 1; // one goes off each time the rider crosses the line
    } else {
        LapsLeft = 0;
    }
    updateTrackPath();
    TotalPathDistance = DistanceLeft;
    if (roster->Laps > 0) {
        TotalPathDistance += gPaths.getMainPath()->BaseDistanceLeft * roster->Laps;
    }
    NumCheckpoints = 0;
    BoostPowerBar = Entry->StartBoost;
    UberStateSec = 0.0f;
    NextUberTrick = BXrand() & 3;
    AirPredictor.reset();
    RiderMetrix.evReset();
    RiderMetrix.reset();
    RailslideMode = kRSM_None;
    RiderMetrix.setRider(this);
}

float cBoarder::getDistanceLeft()
{
    if (LapsLeft == 0) {
        return DistanceLeft;
    }
    float lapLength = gPaths.getMainPath()->BaseDistanceLeft;
    if (lapLength <= 0.0f) {
        lapLength = 1.0f;
    }
    if (DistanceLeft < LapDistanceLeft) {
        return LapsLeft * lapLength + DistanceLeft;
    }
    return (LapsLeft - 1) * lapLength + DistanceLeft;
}

void cBoarder::initAnimation()
{
    cBoarderAnim* animation = &RiderAnim;
    animation->Rider = this;
    animation->reset();
}

void cBoarder::updateAnimation()
{
    RiderAnim.updateAnimation(tickStep(1.0f));
}

void cBoarder::expireAnimation()
{
    RiderAnim.expireAnimation();
}

void cBoarder::update()
{
    updateWorldSounds();
    if (!Model.Loaded) {
        return;
    }
    if (!cAppMan::TheAppMan->Game->isPaused()) {
        ForwardDistance += Velocity * Forward * tickStep(TimeWarp / 60.0f);
        // Everything that moves towards a target goes on by one frame.
        AirCycle.update();
        Brake.update();
        Crouch.update();
        Lean.update();
        AnimLean.update();
        PrewindSpin.update();
        PrewindFlip.update();
        LeanOffset.update();
        BoostPulse.update();
        BoostPulseHold.update();
        RailBoardTolScale.update();
        AirAdjRotFB = rateslide(AirAdjRotFB, AirAdjTargetFB, tickStep(1.0f / 12.0f));
        AirAdjRotLR = rateslide(AirAdjRotLR, AirAdjTargetLR, tickStep(1.0f / 12.0f));

        const tSurfData* surface = &cAppMan::TheAppMan->Game->SnowCache->SurfData[SurfaceType];
        float target = 0.0f;
        if (MotionState == MS_Ground) {
            target = surface->RideHeight;
        }
        RideHeight = rateslide(RideHeight, target, tickStep(100.0f / 60.0f));
        float angle = 0.0f;
        if (BoardKind != kBoard_Alpine && MotionState != MS_Static) {
            angle = EA::Math::fATan2(BoardMatrix.getZAxis() * Side, BoardMatrix.getZAxis() * Forward);
        }
        WalkTurn = rateslide(WalkTurn, angle, tickStep(deg2rad(3)));
        PowderDepth1G = rateslide(PowderDepth1G, surface->PowderDepth1G, tickStep(100.0f / 60.0f));
        PowderDepth3G = rateslide(PowderDepth3G, surface->PowderDepth3G, tickStep(100.0f / 60.0f));
        target = 0.0f;
        if (MotionState == MS_Ground) {
            target = 1.0f;
        }
        GroundAmount = rateslide(GroundAmount, target, tickStep(0.1f / 60.0f));

        SpeedBoostSec -= TICK_DT;
        if (SpeedBoostSec <= 0.0f) {
            SpeedBoostSec = 0.0f;
        }
        TrickBoostSec -= TICK_DT;
        if (TrickBoostSec <= 0.0f) {
            TrickBoostSec = 0.0f;
        }
        Handler->resolveMotion();

        // The top speed depends on the boost. After a boost it goes back by 3.47 a frame; in the air there is none.
        float speed = ~Velocity;
        float allowed = speed;
        if (MotionState != MS_Air) {
            float limit = 2788.8394f;
            if (SpeedBoostSec > 0.0f) {
                limit = 3347.2222f;
            } else if (BoostWarp > 0.0f) {
                if (BoostPowerBar > kBoostLevelHigh) {
                    limit = 3347.2222f;
                } else if (BoostPowerBar > kBoostLevelMedium) {
                    limit = 3072.1418f;
                } else if (BoostPowerBar > 0.0f) {
                    limit = 2932.43f;
                }
            }
            if (port_rule_speed(this) && limit < speed) {
                limit = speed; // PORT: Uncapped speed; without it they slow down again by the game's 3.47 a frame
            }
            float slower = TerminalVelocity - tickStep(3.472222f);
            if (limit < slower) {
                TerminalVelocity = slower;
            } else {
                TerminalVelocity = limit;
            }
            if (TerminalVelocity < speed) {
                Velocity *= TerminalVelocity / speed;
                allowed = TerminalVelocity;
            }
        }
        if (tickFrame60()) {
            RiderMetrix.addSpeed(allowed);
        }

        if (cAppMan::TheAppMan->Game->AI->CurrentAIState == AIS_Race) {
            PrevEventMask = EventMask;
            EventMask = 0;
            updateTrackPath();
            updateAIPath();
        }
        float density = cAppMan::TheAppMan->Game->SnowDensity;
        if (EventMask & (1 << PE_Tunnel)) {
            density = 0.0f;
        }
        SnowDensity = rateslide(SnowDensity, density, tickStep(1.0f / 120.0f));

        tControlCmd cmd;
        getControlCmd(&cmd);
        LastCommand = cmd.Data[0]; // ONLINE: to hold a ride against a recording
        CommandState = ControlState;
        Handler->updateControl(cmd);
        // A rider who is stuck, thrown about between surfaces or fallen out of the course goes back to the path.
        LastImpactNormal *= tickKeep(0.98f);
        NormalDivergence *= tickKeep(0.95603746f);
        if (NormalDivergence > 4.492007f) {
            IsResetFree = 1;
            resetToPath(kResetHeight);
            NormalDivergence = 0.0f;
        }
        AirBounceyFactor *= tickKeep(0.9782825f);
        if (AirBounceyFactor > 12.002146f) {
            IsResetFree = 1;
            resetToPath(kResetHeight);
            AirBounceyFactor = 0.0f;
        }
        if (Position.Vector.Z < gCourseData.bottomAt(Position) - 10000.0f) { // ONLINE: gCourseData.Bottom
            IsResetFree = 1;
            resetToPath(kResetHeight);
        }
        RiderMetrix.update();
        if (ControlState != CS_ResetWait) {
            updateHairAnim();
        }
        int aiState = cAppMan::TheAppMan->Game->AI->CurrentAIState;
        if (aiState >= AIS_Countdown && aiState != AIS_EndRace) {
            checkOpponentCollisions();
        }
        updateAnger();
        updateLeanOffset();
    }
    Handler->cBoarderRender::update();
}

void cBoarder::setPaths(cEventPath* trackPath, cAIPath* aiPath)
{
    TrackPath = trackPath;
    AIPath = aiPath;
    PathParam = 0;
    PrevPathParam = 0;
    PathDistXY = 0;
    AIPathIntersect.NodeID = -1;
    TrackPathIntersect.NodeID = -1;
}

// Descriptive name: how far ahead on the path the rider looks for the way to go.
static const float kPathLookAhead = 800.0f;

void cBoarder::updateAIPath()
{
    // Where the rider is on the path, and the point ahead that they ride to.
    PrevPathParam = PathParam;
    PathParam = AIPath->intersectPath(Position, &PathPos, &PathDistXY, &AIPathIntersect);
    IntersectPos = AIPath->getPathPos(PathParam + kPathLookAhead, 0);
    // Look for another path once a second when they are far from this one, and at a fork. Near its end they have to take one.
    if (FinishTime < 0) {
        if (PathDistXY > 500.0f && tickFrame60() && cAppMan::TheAppMan->Game->AI->Tick % 60 == 0) {
            checkAIPathSwitch(0);
        } else if (AIPath->getLength() - 200.0f < PathParam) {
            checkAIPathSwitch(1);
        } else if (AIPath->isForkInPath(PrevPathParam, PathParam)) {
            checkAIPathSwitch(0);
        }
    }
    PathHeading = EA::Math::fATan2(IntersectPos.Vector.Y - PathPos.Vector.Y, IntersectPos.Vector.X - PathPos.Vector.X);
}

void cBoarder::updateTrackPath()
{
    t4Vector nearest(0.0f, 0.0f, 0.0f, 1.0f);
    float distance;
    float along = TrackPath->intersectPath(Position, &nearest, &distance, &TrackPathIntersect);
    DistanceLeft = TrackPath->BaseDistanceLeft - along;
    // The smallest distance left so far starts again when the rider begins a new lap.
    if (LapsLeft > 0) {
        cEventPath* path = gPaths.getMainPath();
        if (DistanceLeft - MinDistanceLeft > path->BaseDistanceLeft * 0.5f) {
            MinDistanceLeft = DistanceLeft;
        }
    }
    // The events the rider has passed since the last frame.
    tPathEventNode** events;
    int count;
    if (DistanceLeft < MinDistanceLeft) {
        count = TrackPath->getEventsInRange(MinDistanceLeft, DistanceLeft, &events, &EventMask, 0);
        MinDistanceLeft = DistanceLeft;
    } else {
        count = TrackPath->getEventsInRange(MinDistanceLeft, MinDistanceLeft, &events, &EventMask, 0);
    }
    // Is another path nearer? Checked once a second far away from this one, and at its end and its forks.
    if (FinishTime < 0) {
        cEventPath* previous = TrackPath;
        if (distance > 500.0f && tickFrame60() && cAppMan::TheAppMan->Game->AI->Tick % 60 == 0) {
            checkTrackPathSwitch(0);
        } else if (TrackPath->getLength() - 200.0f < along) {
            checkTrackPathSwitch(1);
        } else if (TrackPath->isForkInPath(MinDistanceLeft, DistanceLeft)) {
            checkTrackPathSwitch(0);
        }
        if (TrackPath != previous) {
            EventMask = 0;
            TrackPathIntersect.NodeID = -1;
            along = TrackPath->intersectPath(Position, &nearest, &distance, &TrackPathIntersect);
            DistanceLeft = TrackPath->BaseDistanceLeft - along;
            if (DistanceLeft < MinDistanceLeft) {
                count += TrackPath->getEventsInRange(MinDistanceLeft, DistanceLeft, &events, &EventMask, count);
                MinDistanceLeft = DistanceLeft;
            }
        }
    }
    // Tell the rider about those events, and about the ones that have ended.
    int found = 0;
    int i;
    for (i = 0; i < count; i++) {
        found |= 1 << events[i]->Type;
        flagEventPathEvent(events[i]);
    }
    for (i = 0; i < 32; i++) {
        if (((~found & PrevEventMask) >> i) & 1) {
            tPathEventNode event;
            event.Type = static_cast<tPathEventType>(i);
            event.Arg = 0;
            flagEventPathEvent(&event);
        }
    }
}

// Picks the event path that fits where the rider is and heads for. With leave set, they must change paths.
void cBoarder::checkTrackPathSwitch(int leave)
{
    t4Vector position = getAhead(kPathLookAhead);
    cEventPath* paths[3];
    t4Vector nearest;
    float distance;
    float best = 1e37f;
    cEventPath* found = TrackPath;
    int count = gPaths.getNearTrackPaths(position, paths, 3);
    for (int i = 0; i < count; i++) {
        if (leave && paths[i] == TrackPath) {
            continue;
        }
        float along = paths[i]->intersectPath(position, &nearest, &distance);
        if (paths[i] == TrackPath && fabsf(paths[i]->BaseDistanceLeft - DistanceLeft - along) > 1600.0f) {
            TrackPathIntersect.NodeID = -1;
        }
        t4Vector ahead = position - paths[i]->getPathPos(along + kPathLookAhead, 0);
        t4Vector away = Position - nearest;
        float total = away * away + ahead * ahead;
        if (total < best) {
            found = paths[i];
            best = total;
        }
    }
    TrackPath = found;
}

// Picks the AI path that fits where the rider is and heads for. With leave set, they must change paths. A computer rider also
// looks at the paths' attributes and wants 0, 50 or 100, by the race and how it goes.
void cBoarder::checkAIPathSwitch(int leave)
{
    t4Vector position = getAhead(kPathLookAhead);
    cAIPath* paths[6];
    t4Vector nearest;
    float distance;
    float best = 1e37f;
    cAIPath* found = 0;
    int wanted = 50;
    if (Driver == kDriver_Computer) {
        if (BoardKind == kBoard_Alpine) {
            if (RaceRanking == 0) {
                wanted = 0;
            } else if (BoostPowerBar < 0.0f) {
                wanted = 100;
            }
        } else if (BoardKind == kBoard_BX) {
            if (BoostPowerBar < 0.10337617f) {
                wanted = 100;
            } else if (RaceRanking == 2 || RaceRanking == 3) {
                wanted = 0;
            }
        } else {
            if (BoostPowerBar < 0.31186903f) {
                wanted = 100;
            } else if (RaceRanking == 3 || RaceRanking == 4) {
                wanted = 0;
            }
        }
        float skill = getSkill();
        unsigned int chance = _AIrand() % 100;
        if (chance > static_cast<unsigned int>(skill * 100.0f)) {
            wanted = 50;
        }
    }
    int count = gPaths.getNearAIPaths(position, paths, 6, 0);
    for (int i = 0; i < count; i++) {
        if (paths[i] == AIPath && leave) {
            continue;
        }
        float along = paths[i]->intersectPath(position, &nearest, &distance);
        if (along > paths[i]->getLength() - 200.0f) {
            continue;
        }
        t4Vector ahead = position - paths[i]->getPathPos(along + kPathLookAhead, 0);
        t4Vector away = Position - nearest;
        float total = away * away + ahead * ahead;
        if (Driver == kDriver_Computer) {
            int difference = paths[i]->PathAttributes - wanted;
            if (difference < 0) {
                difference = -difference;
            }
            total -= (100 - difference) * 23187.357f;
        }
        if (total < best) {
            found = paths[i];
            best = total;
            if (found == AIPath) {
                found = 0;
            }
        }
    }
    if (found) {
        AIPath = found;
        AIPathIntersect.NodeID = -1;
        PathParam = found->intersectPath(Position, &PathPos, &PathDistXY, &AIPathIntersect);
        IntersectPos = AIPath->getPathPos(PathParam + kPathLookAhead, 0);
        PrevPathParam = PathParam;
    }
}

// Follows the AI path to a distance ahead of the rider, changing to another one when that fits better.
void cBoarder::chooseResetPath(float ahead)
{
    cAIPath* paths[6];
    t4Vector nearest;
    t4Vector position;
    float distance;
    cAIPath* found = 0;
    float best = 1e37f;
    float length = AIPath->getLength();
    if (PathParam + ahead <= length) {
        position = AIPath->getPathPos(PathParam + ahead, 0);
    } else {
        t4Vector direction = AIPath->getPathHeading(length);
        t4Vector end = AIPath->getPathPos(length, 0);
        position = end + direction * (ahead - (length - PathParam));
    }
    int count = gPaths.getNearResetPaths(position, paths, 6);
    for (int i = 0; i < count; i++) {
        float along = paths[i]->intersectPath(position, &nearest, &distance);
        if (paths[i]->getLength() - 200.0f < along) {
            continue;
        }
        t4Vector onward = position - paths[i]->getPathPos(along + kPathLookAhead, 0);
        t4Vector away = position - nearest;
        float total = away * away + onward * onward;
        if (total < best) {
            found = paths[i];
            best = total;
            if (found == AIPath) {
                found = 0;
            }
        }
    }
    if (found) {
        AIPath = found;
        AIPathIntersect.NodeID = -1;
    }
    PathParam = AIPath->intersectPath(position, &PathPos, &PathDistXY, &AIPathIntersect);
    IntersectPos = AIPath->getPathPos(PathParam + kPathLookAhead, 0);
    PrevPathParam = PathParam;
}

// Puts the rider back on their path, near the others when far behind.
void cBoarder::resetToPath(float height)
{
    if (FinishTime >= 0 || !isResetPermitted(AIPath, PathParam)) {
        return;
    }
    if (Driver == kDriver_Player) {
        gpBXAudio->PlayReset(this);
    }
    tRaceRoster* roster = gGameData.getRoster();
    if (roster->Mode == kGameModePracticeKnockdown) {
        // As far ahead as the others have left to go on average.
        // ONLINE: without those who are at the finish, which would take whoever is lost nearly there.
        float sum = 0.0f;
        int others = 0;
        for (int i = 0; i < roster->Count; i++) {
            const cBoarder* of = cAppMan::TheAppMan->Game->getRider(i);
            if (of == this || of->FinishTime >= 0) {
                continue;
            }
            sum += of->DistanceLeft;
            others++;
        }
        if (others > 0) {
            // ONLINE: that is how far ahead to put them, and the game's unfinished mode gave what is left, kilometres of it
            startReset(DistanceLeft - sum / others, height);
            return;
        }
    } else if (gGameData.Roster.Count >= 2 && DistanceLeft > 10000.0f && roster->Laps == 0 &&
               (roster->Mode == kGameModePracticeRace || roster->Mode == kGameModePracticeTimedRace ||
                roster->Mode == kGameModeCircuitRace)) {
        // The faster the rider next in the ranking goes, the further ahead a player is put.
        int place = RaceRanking >= roster->Count - 1 ? RaceRanking - 1 : RaceRanking + 1;
        float speed = 0.0f;
        for (int i = 0; i < roster->getCount(); i++) {
            // Looked up twice, as in the original.
            cBoarder* other = cAppMan::TheAppMan->getGame()->getRider(i);
            if (cAppMan::TheAppMan->getGame()->getRider(i)->getPlace() == place) {
                speed = ~other->getVelocity();
                break;
            }
        }
        if (Entry->SlotId < 0) {
            speed = 0.0f;
        }
        Handler->ResetHeight = height;
        Handler->cResetWaitControlState::Unknown14 = -1;
        Handler->ResetAhead = speed * 0.8003195f;
        setMotionState(MS_Static);
        setControlState(CS_ResetWait);
        return;
    }
    Handler->ResetHeight = height;
    Handler->cResetWaitControlState::Unknown14 = -1;
    Handler->ResetAhead = 0.0f;
    setMotionState(MS_Static);
    setControlState(CS_ResetWait);
}

// Nothing calls it.
void* func_00119218(void* object)
{
    return object;
}

// Descriptive name: another rider near the place this one is put at, and the plane along that rider's way.
struct tNearRider {
    /* 0x00 */ cBoarder* Rider;
    /* 0x10 */ t4Vector Side; // to the side of the way, in the ground plane
    /* 0x20 */ float Distance;
    /* 0x24 */ int IsPassed; // whether the place was moved away from that rider already
    /* 0x28 */ float Gap; // how far the place is from the way, to one side or the other
    /* 0x2C */ int Direction; // to which side the place was moved
};

// Puts the rider in place on the AI path, height above the ground and in the path's direction. With avoid, beside the
// riders within 1,000 units: 200 to the side of each one's way.
void cBoarder::putAtPath(float height, int avoid)
{
    PathPos = AIPath->getResetPos(PathParam);
    t4Vector direction = AIPath->getPathHeading(PathParam);
    float heading = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
    if (avoid) {
        // The riders near the place, each as the line they ride along.
        tNearRider riders[kMaxRiders];
        int count = 0;
        tRaceRoster* roster = gGameData.getRoster();
        for (int i = 0; i < roster->Count; i++) {
            cBoarder* other = cAppMan::TheAppMan->Game->getRider(i);
            if (other != this && ~(other->Position - PathPos) < 1000.0f) {
                riders[count].Rider = other;
                riders[count].IsPassed = 0;
                count++;
            }
        }
        if (count) {
            for (int i = 0; i < count; i++) {
                cBoarder* other = riders[i].Rider;
                t4Vector way = !other->Velocity;
                t4Vector across = way % t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
                t4Vector side = !across;
                riders[i].Side = side;
                riders[i].Distance = -(other->Position * side);
            }
            t4Vector offset(0.0f, 0.0f, 0.0f, 0.0f);
            int isMoved = 0;
            int last = -1;
            // Each time round moves the place away from the nearest way it is too close to, to one side of it.
            while (true) {
                float nearest = 200.0f;
                int index = -1;
                for (int i = 0; i < count; i++) {
                    if (!riders[i].IsPassed) {
                        float gap = (PathPos + offset) * riders[i].Side + riders[i].Distance;
                        if (EA::Math::fAbs(gap) < 199.0f && EA::Math::fAbs(gap) < nearest) {
                            riders[i].Gap = gap;
                            nearest = EA::Math::fAbs(gap);
                            index = i;
                        }
                    }
                }
                if (index < 0) {
                    break;
                }
                // To the nearer side, or to the other one (-1) when that would lead back towards a rider passed before.
                int away = 1;
                for (int i = 0; i < count; i++) {
                    if (riders[i].IsPassed) {
                        float agreement;
                        if ((riders[index].Gap >= 0.0f && away > 0) || (riders[index].Gap < 0.0f && away < 0)) {
                            if (riders[i].Direction > 0) {
                                agreement = riders[i].Side * riders[index].Side;
                            } else {
                                agreement = (-1.0f * riders[i].Side) * riders[index].Side;
                            }
                        } else {
                            if (riders[i].Direction > 0) {
                                agreement = riders[i].Side * (-1.0f * riders[index].Side);
                            } else {
                                agreement = (-1.0f * riders[i].Side) * (-1.0f * riders[index].Side);
                            }
                        }
                        if (agreement <= 0.0f) {
                            away = -1;
                        }
                    }
                }
                float amount;
                if (riders[index].Gap >= 0.0f) {
                    if (away > 0) {
                        riders[index].Direction = 1;
                        amount = 200.0f - riders[index].Gap;
                    } else {
                        riders[index].Direction = -1;
                        amount = -(riders[index].Gap + 200.0f);
                    }
                } else {
                    if (away > 0) {
                        riders[index].Direction = -1;
                        amount = -(riders[index].Gap + 200.0f);
                    } else {
                        riders[index].Direction = 1;
                        amount = 200.0f - riders[index].Gap;
                    }
                }
                last = index;
                isMoved = 1;
                offset += amount * riders[last].Side;
                riders[last].IsPassed = 1;
            }
            // Take the new place, unless it's too far away or behind a wall: then further back on the path.
            if (isMoved) {
                bool isBlocked = false;
                if (~offset > 800.0f) {
                    isBlocked = true;
                }
                t4Vector up(0.0f, 0.0f, height, 0.0f);
                tIntersectInfo info;
                cWorldLine line(PathPos + up, PathPos + up + offset, 0.5f, kIntPrecision_Med);
                if (terrainIntersect(&gCourseData, &line, &info, 0) >= 0.0f) {
                    isBlocked = true;
                }
                if (!isBlocked) {
                    t4Vector way = !riders[last].Rider->Velocity;
                    if (way * direction > 0.866f /* 30 degrees */) {
                        direction = way;
                        heading = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
                    }
                    PathPos += offset;
                } else {
                    putAtDistance(DistanceLeft + 500.0f, height, 0);
                }
            }
        }
    }
    // They start with 30 km/h along the path.
    direction.Vector.X *= kph2cps(30);
    direction.Vector.Y *= kph2cps(30);
    direction.Vector.Z = 0.0f;
    if (!hasAllUberTricks()) {
        UberStateSec = 0.0f;
    }
    putAt(PathPos, direction, 0, heading, height);
    if (ViewIndex >= 0) {
        cAppMan::TheAppMan->Game->getView(ViewIndex)->Camera->restartActiveView();
    }
}

void cBoarder::startReset(float ahead, float height)
{
    if (FinishTime < 0 && isResetPermitted(AIPath, PathParam)) {
        if (ahead < 0.0f) {
            ahead = 0.0f;
        }
        Handler->ResetHeight = height;
        Handler->ResetAhead = ahead;
        Handler->cResetWaitControlState::Unknown14 = -1;
        setMotionState(MS_Static);
        setControlState(CS_ResetWait);
    }
}

void cBoarder::startReset(float ahead, float height, int unknown14)
{
    if (FinishTime < 0 && isResetPermitted(AIPath, PathParam)) {
        Handler->cResetWaitControlState::Unknown14 = unknown14;
        Handler->ResetAhead = ahead;
        Handler->ResetHeight = height;
        setMotionState(MS_Static);
        setControlState(CS_ResetWait);
    }
}

void cBoarder::putAtDistance(float distanceLeft, float height, int avoid)
{
    t4Vector position;
    TrackPath = gPaths.findTrackPathAt(&position, distanceLeft);
    float best = 1e37f;
    cAIPath* paths[6];
    int count = gPaths.getNearResetPaths(position, paths, 6);
    t4Vector nearest;
    float distance;
    for (int i = 0; i < count; i++) {
        float along = paths[i]->intersectPath(position, &nearest, &distance);
        // ONLINE: the distance is as seen from above, but SSX 3's peaks lie on top of each other.
        const float apart = distance + (std::abs(nearest.Vector.Z - position.Vector.Z) > 10000.0f ? 1e9f : 0.0f);
        if (apart < best) {
            best = apart;
            AIPath = paths[i];
            PathDistXY = distance;
            PathParam = along;
            PrevPathParam = along;
            PathPos = nearest;
            AIPathIntersect.NodeID = -1;
        }
    }
    IntersectPos = AIPath->getPathPos(PathParam + kPathLookAhead, 0);
    PathHeading = EA::Math::fATan2(IntersectPos.Vector.Y - PathPos.Vector.Y, IntersectPos.Vector.X - PathPos.Vector.X);
    TrackPathIntersect.NodeID = -1;
    AIPathIntersect.NodeID = -1;
    DistanceLeft =
        TrackPath->BaseDistanceLeft - TrackPath->intersectPath(PathPos, &nearest, &distance, &TrackPathIntersect);
    if (LapsLeft > 0) {
        float length = gPaths.getMainPath()->BaseDistanceLeft;
        float ahead = DistanceLeft - MinDistanceLeft;
        if (ahead < 0.0f || ahead > length * 0.5f) {
            MinDistanceLeft = DistanceLeft;
        }
    }
    putAtPath(height, avoid);
}

void cBoarder::putNearRider(float behind, float height, int index)
{
    float distanceLeft = cAppMan::TheAppMan->Game->getRider(index)->DistanceLeft + behind;
    if (distanceLeft < 0.0f) {
        distanceLeft = 0.0f;
    }
    putAtDistance(distanceLeft, height, 1);
}

// Puts the rider in place by a start position: 300 units to the side of it, ahead of it or both.
void cBoarder::putAtStart(const t4Matrix& start)
{
    t4Vector position;
    position = t4Vector(start.Rows[3]);
    t4Vector offset(0.0f, 0.0f, 0.0f, 0.0f);
    if (AIIndex == 0) {
        offset = t4Vector(-1.0f, 0.0f, 0.0f, 0.0f);
    } else if (AIIndex == 1) {
        offset = t4Vector(-1.0f, 1.0f, 0.0f, 0.0f);
    } else if (AIIndex == 2) {
        offset = t4Vector(0.0f, 1.0f, 0.0f, 0.0f);
    } else if (AIIndex == 3) {
        offset = t4Vector(1.0f, 1.0f, 0.0f, 0.0f);
    } else if (AIIndex == 4) {
        offset = t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
    }
    offset = start * offset * 300.0f;
    position += offset;
    t4Vector direction = start * t4Vector(0.0f, 1.0f, 0.0f, 0.0f);
    float angle = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
    putAt(position, t4Vector(0.0f, 0.0f, 0.0f, 0.0f), 0, angle, 0.0f);
    if (ViewIndex >= 0) {
        cAppMan::TheAppMan->Game->getViewCamera(ViewIndex)->restartView();
    }
}

// Descriptive name: whether an event of a type has begun since the previous mask.
static inline int isEventNew(int previous, int current, int type)
{
    return ((current & ~previous) >> type) & 1;
}

// Descriptive name: whether an event of a type has ended since the previous mask.
static inline int isEventOver(int previous, int current, int type)
{
    return ((~current & previous) >> type) & 1;
}

void cBoarder::flagEventPathEvent(tPathEventNode* event)
{
    if (((EventMask & ~PrevEventMask) >> event->Type) & 1) {
        if (cAppMan::TheAppMan->Game->LessonMan) {
            // A lesson hears only of its own events and of the finish line.
            if (event->Type == PE_LessonEvent) {
                cAppMan::TheAppMan->Game->LessonMan->onEvent(event->Arg);
            }
            if (event->Type == PE_FinishLine) {
                cAppMan::TheAppMan->Game->LessonMan->onFinishLine();
            }
            return;
        }
        // What changes the race: the finish, a lap, a checkpoint.
        if (event->Type == PE_FinishLine && LapsLeft == 0) {
            doFinishEvent();
        }
        if (event->Type == PE_Lap && LapsLeft > 0) {
            RiderMetrix.showLapsLeft(LapsLeft);
            LapsLeft--;
        }
        if (event->Type == PE_Checkpoint && FinishTime < 0) {
            gpBXAudio->SayCheckpoint(this);
            flagEventPathCheckpoint(event->Arg);
        }
        if (isEventNew(PrevEventMask, EventMask, event->Type)) {
            if (event->Type == PE_Checkpoint) {
                gpBXAudio->SayCheckpoint(this);
                gpBXAudio->SayRankingChange(this, PrevRanking, RaceRanking);
                PrevRanking = RaceRanking;
            }
            // Music and the announcer only for the rider the view is on.
            if (cAppMan::TheAppMan->Game->isFocusRider(AIIndex)) {
                switch (event->Type) {
                case PE_MusicStart:
                    gpBXAudio->MUSIC_Event(RACE_MUSIC_START);
                    break;
                case 9: // not known, nor is the music's event 9
                    gpBXAudio->MUSIC_Event(9);
                    break;
                case PE_FinishCheer:
                    if (LapsLeft == 0 && gGameData.Roster.Mode != kGameModePracticeFreeride) {
                        gpBXAudio->MUSIC_Event(RACE_MUSIC_FINISH); // ONLINE: a freeride goes on
                        gpBXAudio->CheerFinish(this);
                    }
                    break;
                case PE_ShortcutStart1:
                    gpBXAudio->SayShortcutStart(this, 0);
                    break;
                case PE_ShortcutStart2:
                    gpBXAudio->SayShortcutStart(this, 1);
                    break;
                case PE_ShortcutComplete:
                    gpBXAudio->SayShortcutComplete(this, 0);
                    break;
                case PE_BigJump:
                    gpBXAudio->SayPathBigJump(this);
                    break;
                case PE_FinishLine:
                    if (LapsLeft == 0 && gGameData.Roster.Mode != kGameModePracticeFreeride) {
                        gpBXAudio->MUSIC_Event(RACE_MUSIC_FINISH); // ONLINE: a freeride goes on
                    }
                    break;
                }
            }
            if (isEventNew(PrevEventMask, EventMask, event->Type)) {
                gpBXAudio->RiderMusicEvent(this, ps2_ptr_cast<int*>(&event->Type), 1);
            }
        }
    }
    if (isEventOver(PrevEventMask, EventMask, event->Type)) {
        gpBXAudio->RiderMusicEvent(this, ps2_ptr_cast<int*>(&event->Type), 0);
    }
    // Sounds that last as long as the rider is in the event.
    if (event->Type == PE_Tunnel) {
        if (isEventNew(PrevEventMask, EventMask, event->Type)) {
            gpBXAudio->RequestTunnelAmbience(kTunnelSound_Tunnel);
        } else if (isEventOver(PrevEventMask, EventMask, event->Type)) {
            gpBXAudio->StopTunnelAmbience();
        }
    }
    if (event->Type == PE_SmallRiver) {
        if (isEventNew(PrevEventMask, EventMask, event->Type)) {
            gpBXAudio->RequestTunnelAmbience(kTunnelSound_SmallRiver);
        } else if (isEventOver(PrevEventMask, EventMask, event->Type)) {
            gpBXAudio->StopTunnelAmbience();
        }
    }
    if (event->Type == PE_TrackAmbience) {
        if (isEventNew(PrevEventMask, EventMask, event->Type)) {
            gpBXAudio->RequestTunnelAmbience(kTunnelSound_Track);
        } else if (isEventOver(PrevEventMask, EventMask, event->Type)) {
            gpBXAudio->StopTunnelAmbience();
        }
    }
}

void cBoarder::rumbleOnHit(const t4Vector& position, const t4Vector& velocity, const t4Vector& normal)
{
    Handler->addTrail(position, velocity, normal);
}

void cBoarder::rumble(float)
{
}

void cBoarder::resetEffects()
{
    resetHandlerEffects(Handler);
}

void cBoarder::launchFromGate()
{
    if (ControlState == CS_GateAnticipate) {
        setControlState(CS_GateLaunch);
    }
}

void cBoarder::waitAtGate(int countdown)
{
    cAppMan::TheAppMan->Game->OverlayMan->showOverlay(kOverlayHUD, -1);
    if (countdown) {
        setControlState(CS_GateAnticipate);
    } else {
        setControlState(CS_SitAndWait);
    }
}

// Descriptive name: turns the rider's sequences to an angle.
static inline void setDirection(cBoarderAnim* sequences, bool fakie, float angle)
{
    sequences->HeadingOffset = minradian(angle);
    sequences->IsFlipped = fakie;
}

// Descriptive name.
static inline t4Matrix* getMatrices(cBoarderModelPart* bones)
{
    return bones ? bones->Matrices : 0;
}

void cBoarder::putAtGate(int countdown)
{
    initAlways();
    RiderAnim.play(kAID_RL_BASECYCLEFAST, 0, PLAY_FROM_START);
    RiderAnim.updateAnimation(1.0f);
    t4Matrix matrix = t4Matrix::Identity;
    Model.poseBoard(&matrix);
    Model.poseBody(&matrix);
    t4Matrix* bones = getMatrices(Model.Parts[kModelPart_Body]);
    t4Matrix* base = getMatrices(Model.Parts[kModelPart_Board]);
    t3Matrix rotation = as3Matrix(base[0]);
    rotation.transpose();
    FootRotation0 = rotation * as3Matrix(bones[kRiderJoint_Foot0]);
    FootRotation1 = rotation * as3Matrix(bones[kRiderJoint_Foot1]);
    RiderAnim.reset();
    IsRidingFakie = Entry->IsGoofy;
    setDirection(&RiderAnim, IsRidingFakie, IsRidingFakie ? EA::Math::kPi : 0.0f);
    if (countdown) {
        RiderAnim.play(kAID_G_GATESTART, 0, PLAY_FROM_START);
        GateRock.clear();
        KneeOffset = getStartGateKneeOffset();
    } else {
        RiderAnim.play(kAID_SG_FREERIDEAMBIENT, 0, PLAY_FROM_START);
        KneeOffset = 0.0f;
    }
    if (Entry->AnimRider == RIDER_LUTHER || Entry->AnimRider == RIDER_MARISOL) {
        RiderAnim.play(kAID_CYCLEFWD, 0, PLAY_FROM_START);
    } else {
        RiderAnim.play(kAID_CYCLESTILL, 0, PLAY_FROM_START);
    }
}

void cBoarder::stopRider()
{
    RiderAnim.reset();
    setControlState(CS_Void);
    setMotionState(MS_Static);
}

void cBoarder::putAtLessonGate()
{
    setControlState(CS_LessonWait);
    putAtGate(0);
}

void cBoarder::flagEventBoostPowerUp(float power)
{
    float amount = power * scaleAbility(Entry->Stats[kAbility_Trick], 0.35966223f, 0.9787758f);
    setTrickScore(amount);
    if (noBoost()) {
        return; // ONLINE
    }
    if (BoostPowerBar < 0.85f && BoostPowerBar + amount >= 1.0f) {
        gpBXAudio->StartTurboUseCheck(this);
    }
    BoostPowerBar += amount;
    BoostPowerBar = bracket(0.0f, BoostPowerBar, 1.0f);
    if (BoostPowerBar == 1.0f && 0.0f < power) {
        float previous = UberStateSec;
        UberStateSec = 20.0f;
        if (previous <= 0.0f) {
            NextUberTrick = (NextUberTrick + 1) % 4;
        }
        gpBXAudio->MaxPowerEvent(this);
        if (previous <= 0.0f) {
            gpBXAudio->StartUberBeat(this);
        }
    }
}

void cBoarder::updateBoost()
{
    if (MotionState == MS_Air && UberStateSec > 0.0f && UberStateSec <= 1.0f / 60.0f) {
        UberStateSec = 1.0f / 60.0f;
    } else {
        UberStateSec -= 1.0f / 60.0f;
        if (UberStateSec < 0.0f) {
            UberStateSec = 0.0f;
        }
    }
    if (noBoost()) { // ONLINE
        BoostPowerBar = 0.0f;
        UberStateSec = 0.0f;
    } else if (hasAllUberTricks() || port_rule_boost(this)) { // PORT: Unlimited boost is what the game gives for all uber tricks
        BoostPowerBar = 1.0f;
        UberStateSec = 1.0f;
    } else if (FinishTime < 0 && BoostPowerBar != 0.0f) {
        BoostPowerBar -= scaleAbility(Entry->Stats[kAbility_BoostKeep], -15.210359f, 15.483508f) * 9.166667e-06f;
        if (BoostPowerBar < 0.0f) {
            BoostPowerBar = 0.0f;
        }
    }
}

cBoarderHandler::cBoarderHandler()
{
    Handler = this;
}

void cBoarderHandler::_setMotionState(int state)
{
    if (state != MotionState) {
        loseMotionState(state);
        int previous = MotionState;
        MotionState = static_cast<eMotionState>(state);
        gainMotionState(previous);
    }
}

void cBoarderHandler::loseMotionState(int next)
{
    switch (MotionState) {
    case MS_None:
        break;
    case MS_Air:
        cAirMotion::loseFocus(next);
        break;
    case MS_Ground:
        cGroundMotion::loseFocus(next);
        break;
    case MS_Railslide:
        cRailSlideMotion::loseFocus(next);
        break;
    case MS_Static:
        break;
    case MS_Wipeout:
        cWipeOutMotion::loseFocus(next);
        break;
    case MS_WipeoutRecover:
        cWipeOutRecoverMotion::loseFocus(next);
        break;
    }
}

void cBoarderHandler::gainMotionState(int previous)
{
    switch (MotionState) {
    case MS_None:
        break;
    case MS_Air:
        cAirMotion::gainFocus(previous);
        break;
    case MS_Ground:
        cGroundMotion::gainFocus(previous);
        break;
    case MS_Railslide:
        cRailSlideMotion::gainFocus(previous);
        break;
    case MS_Static:
        break;
    case MS_Wipeout:
        cWipeOutMotion::gainFocus(previous);
        break;
    case MS_WipeoutRecover:
        cWipeOutRecoverMotion::gainFocus(previous);
        break;
    }
}

void cBoarderHandler::resolveMotion()
{
    switch (MotionState) {
    case MS_None:
        break;
    case MS_Air:
        cAirMotion::resolve();
        break;
    case MS_Ground:
        cGroundMotion::resolve();
        break;
    case MS_Railslide:
        cRailSlideMotion::resolve();
        break;
    case MS_Static:
        cStaticMotion::resolve();
        break;
    case MS_Wipeout:
        cWipeOutMotion::resolve();
        break;
    case MS_WipeoutRecover:
        cWipeOutRecoverMotion::resolve();
        break;
    }
}

void cBoarderHandler::_setControlState(eControlState state)
{
    if (state != ControlState) {
        loseControlState(state);
        eControlState previous = ControlState;
        ControlState = state;
        gainControlState(previous);
    }
}

void cBoarderHandler::loseControlState(eControlState next)
{
    switch (ControlState) {
    case CS_None:
        break;
    case CS_Bump:
        cBumpControl::loseFocus(next);
        break;
    case CS_Cruise:
        cCruiseControl::loseFocus(next);
        break;
    case CS_ChangeFakie:
        cChangeFakieControl::loseFocus(next);
        break;
    case CS_FakieCruise:
        cFakieCruiseControl::loseFocus(next);
        break;
    case CS_GateAnticipate:
        cGateAnticipateControl::loseFocus(next);
        break;
    case CS_Jump:
        cJumpControl::loseFocus(next);
        break;
    case CS_LandHard:
        cLandHardControl::loseFocus(next);
        break;
    case CS_LandNormal:
        cLandNormalControl::loseFocus(next);
        break;
    case CS_Prewind:
        cPrewindControl::loseFocus(next);
        break;
    case CS_Railslide:
        cRailSlideControl::loseFocus(next);
        break;
    case CS_Spin:
        cSpinControl::loseFocus(next);
        break;
    case CS_Wipeout:
        cWipeOutControl::loseFocus(next);
        break;
    case CS_WipeoutRecover:
        cWipeOutRecoverControl::loseFocus(next);
        break;
    case CS_ResetWait:
        cResetWaitControl::loseFocus(next);
        break;
    }
}

void cBoarderHandler::gainControlState(eControlState previous)
{
    switch (ControlState) {
    case CS_None:
        break;
    case CS_Bump:
        cBumpControl::gainFocus(previous);
        break;
    case CS_Cruise:
        cCruiseControl::gainFocus(previous);
        break;
    case CS_ChangeFakie:
        cChangeFakieControl::gainFocus(previous);
        break;
    case CS_FinishLine:
        cFinishLineControl::gainFocus(previous);
        break;
    case CS_Gate2Base:
        cGate2BaseControl::gainFocus(previous);
        break;
    case CS_GateAnticipate:
        cGateAnticipateControl::gainFocus(previous);
        break;
    case CS_GateLaunch:
        cGateLaunchControl::gainFocus(previous);
        break;
    case CS_LandHard:
        cLandHardControl::gainFocus(previous);
        break;
    case CS_LandNormal:
        cLandNormalControl::gainFocus(previous);
        break;
    case CS_NaturalAir:
        cNaturalAirControl::gainFocus(previous);
        break;
    case CS_Prewind:
        cPrewindControl::gainFocus(previous);
        break;
    case CS_Railslide:
        cRailSlideControl::gainFocus(previous);
        break;
    case CS_Spin:
        cSpinControl::gainFocus(previous);
        break;
    case CS_Wipeout:
        cWipeOutControl::gainFocus(previous);
        break;
    case CS_LessonWait:
        cLessonWaitControl::gainFocus(previous);
        break;
    case CS_ResetWait:
        cResetWaitControl::gainFocus(previous);
        break;
    }
}

void cBoarderHandler::updateControl(const tControlCmd& cmd)
{
    switch (ControlState) {
    case CS_None:
        break;
    case CS_Void:
        cVoidControl::update(cmd);
        break;
    case CS_Bump:
        cBumpControl::update(cmd);
        break;
    case CS_Cruise:
        cCruiseControl::update(cmd);
        break;
    case CS_ChangeFakie:
        cChangeFakieControl::update(cmd);
        break;
    case CS_FakieCruise:
        cFakieCruiseControl::update(cmd);
        break;
    case CS_FinishLine:
        cFinishLineControl::update(cmd);
        break;
    case CS_Gate2Base:
        cGate2BaseControl::update(cmd);
        break;
    case CS_GateAnticipate:
        cGateAnticipateControl::update(cmd);
        break;
    case CS_GateLaunch:
        cGateLaunchControl::update(cmd);
        break;
    case CS_Jump:
        cJumpControl::update(cmd);
        break;
    case CS_LandHard:
        cLandHardControl::update(cmd);
        break;
    case CS_LandNormal:
        cLandNormalControl::update(cmd);
        break;
    case CS_NaturalAir:
        cNaturalAirControl::update(cmd);
        break;
    case CS_Prewind:
        cPrewindControl::update(cmd);
        break;
    case CS_Railslide:
        cRailSlideControl::update(cmd);
        break;
    case CS_Spin:
        cSpinControl::update(cmd);
        break;
    case CS_SitAndWait:
        cSitAndWaitControl::update(cmd);
        break;
    case CS_GetupFromSit:
        cGetupFromSitControl::update(cmd);
        break;
    case CS_Wipeout:
        cWipeOutControl::update(cmd);
        break;
    case CS_WipeoutRecover:
        cWipeOutRecoverControl::update(cmd);
        break;
    case CS_LessonWait:
        cLessonWaitControl::update(cmd);
        break;
    case CS_ResetWait:
        cResetWaitControl::update(cmd);
        break;
    }
}

cBxCamera* cBoarder::getViewCamera()
{
    if (ViewIndex != -1) {
        return cAppMan::TheAppMan->Game->getViewCamera(ViewIndex);
    }
    return 0;
}

// Nothing calls it.
bool cBoarder::func_0011CAC0()
{
    if (Entry != 0) {
        return Entry->Unknown66 == -1;
    }
    return true;
}

// Puts the rider at a place, with a velocity, a heading and a height above the ground. With isStill set they only stand there,
// as the cameras' scenes need it: off the path, without control and with their animation going on.
void cBoarder::putAt(const t4Vector& position, const t4Vector& velocity, int isStill, float heading, float height)
{
    Position = position;
    Velocity = velocity;
    TerminalVelocity = 0.0f;
    scheduleGoodReaction(0, 0.0f);
    scheduleBadReaction(0);
    resetOrientation();
    rotateOrientation(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), heading);
    SpinAngle = 0.0f;
    FlipAngle = 0.0f;
    Brake.clear();
    Crouch.clear();
    Lean.clear();
    PrewindSpin.clear();
    PrewindFlip.clear();
    LeanOffset.clear();
    AirCycle.clear();
    GateRock.clear();
    BoostPulse.clear();
    BoostPulseHold.clear();
    RailslideMode = kRSM_None;
    AnimLean.clear();
    GroundNormal = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
    AirAdjTargetLR = 0.0f;
    AirAdjTargetFB = 0.0f;
    AirAdjRotLR = 0.0f;
    AirAdjRotFB = 0.0f;
    if (isStill) {
        DistanceLeft = MinDistanceLeft = -1.0f;
        TrackPathIntersect.NodeID = -1;
        LapsLeft = 0;
    } else {
        t4Vector below = position;
        t4Vector above = position;
        above.Vector.Z += 200.0f;
        below.Vector.Z -= height + 200.0f;
        tIntersectInfo info;
        cWorldLine line(below, above, 0.0f, kIntPrecision_High);
        if (terrainIntersect(&gCourseData, &line, &info, &GroundHint) > 0.0f) {
            Position = info.Ipos;
            GroundNormal = info.Inorm;
            t4Vector axis = GroundNormal % Up;
            float sine = ~axis;
            if (sine > 0.00001f) {
                axis /= sine;
                if (sine > 0.99999f) {
                    sine = 0.99999f;
                }
                // How far the ground leans.
                float angle = -EA::Math::fASin(sine);
                rotateOrientation(axis, angle);
            }
        }
    }
    DigDir = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    DampGroundNormal = GroundNormal;
    Position.Vector.Z += height;
    AirPredictor.reset();
    if (!isStill) {
        RiderAnim.reset();
    }
    IsRidingFakie = Entry->IsGoofy;
    RiderAnim.setHeadingOffset(IsRidingFakie ? EA::Math::kPi : 0.0f);
    RiderAnim.setIsFlipped(IsRidingFakie);
    if (isStill) {
        setMotionState(MS_Static);
        setControlState(CS_Void);
    } else if (height > 0.0f) {
        setMotionState(MS_Air);
        setControlState(CS_NaturalAir);
        RiderAnim.play(kAID_J_AIRT2S, 0, PLAY_FROM_START);
        AirPredictor.startLaunchIntoAir();
        TweakState = kTweak_Dropped;
    } else {
        updateGround();
        setMotionState(MS_Ground);
        setControlState(CS_Cruise);
    }
    updateCollideInfo();
    if (IsResetFree) {
        RiderMetrix.evReset();
        IsResetFree = 0;
    } else {
        flagEventBoostPowerUp(RiderMetrix.evReset());
    }
    Handler->clearStreamers();
    Handler->setAborted(false);
    endHighlight();
    if (isStill && Model.Loaded) {
        updateSkeleton();
    }
}

void cBoarder::updateTimeWarp(float warp)
{
    const float kStep = tickStep(0.008446341f);
    if (warp + kStep < TimeWarp) {
        warp = TimeWarp - kStep;
    } else if (TimeWarp < warp - kStep) {
        warp = TimeWarp + kStep;
    }
    TimeWarp = warp;
}

void cBoarder::setupBoostWarp(bool isHeld, bool isPressed)
{
    float strength;
    if (isHeld && BoostPowerBar > 0.0f && !noBoost()) { // ONLINE
        if (BoostWarp == 0.0f) {
            cReplay* replay = cAppMan::TheAppMan->Game->Replay;
            if (!replay || !replay->isPlayback()) {
                gpBXAudio->TurboOn(this, isPressed);
            }
            if (isPressed) {
                strength = BoostPowerBar > kBoostLevelHigh ? 0.7499248f
                    : (BoostPowerBar > kBoostLevelMedium ? 0.55031186f : 0.6500709f);
                BoostPulse.RateSlide(strength, 2.1442268f);
                BoostPulseHold.set(1.0f);
            }
        }
        if (BoostPowerBar > kBoostLevelHigh) {
            BoostWarp = 1.0f;
            strength = 0.7499248f;
        } else if (BoostPowerBar > kBoostLevelMedium) {
            BoostWarp = 0.6013535f;
            strength = 0.55031186f;
        } else {
            BoostWarp = 0.2500284f;
            strength = 0.6500709f;
        }
        if (!hasAllUberTricks() && !port_rule_boost(this)) {
            BoostPowerBar -= tickStep(0.0007501507f);
        }
        // The pulse holds its full strength for a moment, then it dies away.
        if (strength <= BoostPulse.X) {
            if (BoostPulseHold.X == 1.0f) {
                BoostPulseHold.TimeSlide(0.0f, 0.06430332f);
            } else if (BoostPulseHold.X <= 0.0f) {
                BoostPulse.RateSlide(0.0f, 1.5258708f);
            }
        }
    } else {
        cReplay* replay = cAppMan::TheAppMan->Game->Replay;
        if (!replay || !replay->isPlayback()) {
            if (isHeld && isPressed) {
                gpBXAudio->TurboDeny(this);
            }
            if (BoostWarp > 0.0f) {
                gpBXAudio->TurboOff(this);
            }
        }
        BoostWarp = 0.0f;
        BoostPulse.RateSlide(0.0f, 1.5258708f);
    }
}

int cBoarder::chooseRandomGrab()
{
    int (*row)[kNumTrickCols] = kTrickInputs[Entry->TrickSet][Entry->BoardKind];
    return row[_AIrand() % kNumTrickRows][kTrickCol_Input];
}

int cBoarder::chooseBasicGrab()
{
    int (*row)[kNumTrickCols] = kTrickInputs[Entry->TrickSet][Entry->BoardKind];
    return row[_AIrand() & 3][kTrickCol_Input];
}

// Descriptive name.
static inline int clamp(int x, int low, int high)
{
    return x < low ? low : (high < x ? high : x);
}

// Every 18 ticks, picks how the rider's hair moves from their speed and the direction they move in.
void cBoarder::updateHairAnim()
{
    if (ControlState == CS_Void) {
        return;
    }
    int phase = cAppMan::TheAppMan->Game->AI->Tick % 18;
    float speed = ~Velocity;
    if (phase != 0 || !tickFrame60()) {
        return;
    }
    int id;
    if (speed < kph2cps(5)) {
        id = kAID_CYCLESTILL;
        if (Entry->AnimRider == RIDER_LUTHER || Entry->AnimRider == RIDER_MARISOL) {
            int current = RiderAnim.getCurrentAnimID(kSEQR_Body);
            if (current == kAID_SG_FREERIDEAMBIENT || current == kAID_SG_FREERIDEGU || current == kAID_G_GATE2BASE ||
                current == kAID_G_GATESTART) {
                id = kAID_CYCLEFWD;
            }
        }
    } else {
        float forward = Velocity * RiderMatrix.getYAxis();
        if (speed < kph2cps(30)) {
            id = forward < 0.0f ? kAID_CYCLEBWD : kAID_CYCLEFWD;
        } else {
            float side = Velocity * RiderMatrix.getXAxis();
            float up = Velocity * RiderMatrix.getZAxis();
            float sideSize = EA::Math::fAbs(side);
            float upSize = EA::Math::fAbs(up);
            if (sideSize < upSize && upSize > kph2cps(22)) {
                id = up < 0.0f ? kAID_CYCLEUP : kAID_CYCLEDOWN;
            } else if (sideSize > kph2cps(15)) {
                id = side < 0.0f ? kAID_CYCLELEFT : kAID_CYCLERIGHT;
            } else {
                id = forward < 0.0f ? kAID_CYCLEBWDFAST : kAID_CYCLEFWDFAST;
            }
        }
    }
    if (id != RiderAnim.getCurrentAnimID(kSEQR_Hair)) {
        RiderAnim.play(id, 0, PLAY_FROM_START);
    }
}

float cBoarder::getMass()
{
    float scale = Entry->Weight * scaleAbility(Entry->Stats[kAbility_Collision], 2.1457789f, 0.79599f);
    return BoostWarp * 7.999995f * scale + scale;
}

// Starts a wipe-out: the unbanked trick points are lost.
void cBoarder::flagEventWipeout(const tCollideInfo& wipeOut)
{
    cRiderMetrix* tricks = &RiderMetrix;
    float trickPower = tricks->getCurTrickPower();
    if (trickPower > 0.0f && UberStateSec > 0.0f && !hasAllUberTricks()) {
        BoostPowerBar = BoostPowerBar < kBoostLevelHigh ? BoostPowerBar : kBoostLevelHigh;
        UberStateSec = 0.0f;
    }
    gpBXAudio->Wipeout(this, trickPower);
    Handler->Hit = wipeOut;
    setControlState(CS_Wipeout);
    setMotionState(MS_Wipeout);
    setWipeoutScore(~wipeOut.Reflect);
    tricks->CurTrickAirTicks = -1;
}

int cBoarder::hasFinishedWaiting()
{
    if (Elsewhere) { // ONLINE
        return ElsewhereWaits;
    }
    int result = 0;
    if (FinishTime >= 0 && ControlState == CS_FinishLine) {
        result = Handler->isFinishWaitOver() != 0;
    }
    return result;
}

int cBoarder::hasReacted()
{
    int result = 0;
    if (FinishTime >= 0) {
        if (ControlState == CS_Void || (ControlState == CS_FinishLine && Handler->isReactionDone())) {
            result = 1;
        }
    }
    return result;
}

void cBoarder::doFinishEvent()
{
    if (gGameData.Roster.Mode == kGameModePracticeFreeride) {
        return; // ONLINE: they are put back at the start instead
    }
    if (FinishTime < 0) {
        FinishTime = cAppMan::TheAppMan->Game->AI->EventTimer * 100.0f;
        if ((gGameData.Roster.Mode == kGameModePracticeShowoff || gGameData.Roster.Mode == kGameModeCircuitShowoff) &&
            FinishTime == 0) {
            RiderMetrix.ScoreIsZero = 1;
        }
        if (ViewIndex >= 0) {
            cGame* game = cAppMan::TheAppMan->Game;
            if (game->LessonMan == 0) {
                cReplay* replay = game->Replay;
                if (!replay || !replay->isPlayback()) {
                    cAppMan::TheAppMan->Game->OverlayMan->showOverlay(kOverlayPopFinish, ViewIndex);
                }
            }
        }
    }
}

// Descriptive name: the part of v along n.
static inline t4Vector along(const t4Vector& v, const t4Vector& n) { return v * n * n; }

// The turn that takes the rider's rotation to the one that stands on the landing AirPredictor expects and looks along the
// velocity, forwards or backwards, whichever is the smaller turn.
void cBoarder::getAirTurn(t4Vector& axis, float& angle)
{
    bool isTurning = AirPredictor.GuessLandSurface != 6 && AirPredictor.GuessLandSurface != eST_Rock_WipeOut;
    if (!isTurning) {
        angle = 0.0f;
        return;
    }
    t4Vector up =
        !(AirPredictor.GuessLandNormal + t4Vector(0.0f, 0.0f, AirPredictor.GuessLandNormal.Vector.Z * 0.5f, 0.0f));
    tquat rotation;
    tquat other;
    identity(rotation);
    rotation.prerotateto(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), up);
    t4Vector forward = rotation.xform(t4Vector(0.0f, 1.0f, 0.0f, 0.0f));
    other = rotation;
    t4Vector direction = !(Forward - along(Forward, up));
    t4Vector turn = forward % direction;
    // First upright on the landing, then turned about its normal until the rider looks where they do now.
    float sine = ~turn;
    float between;
    if (sine > 0.0001f) {
        turn /= sine;
        if (sine > 0.99999f) {
            sine = 0.99999f;
        }
        if (forward * direction < 0.0f) {
            between = EA::Math::kPi - EA::Math::fASin(sine);
        } else {
            between = EA::Math::fASin(sine);
        }
        rotation.prerotate(turn, between);
    } else if (forward * direction < 0.0f) {
        rotation.prerotate(up, EA::Math::kPi);
    }
    rotation = multiply(Rotation.invert(), rotation);
    rotation.getAngleAxis(angle, axis);
    // The same, but landing with the other end of the board in front. An alpine board can't ride backwards.
    if (BoardKind != kBoard_Alpine) {
        float otherAngle;
        t4Vector otherAxis;
        if (sine > 0.0001f) {
            between -= EA::Math::kPi;
            other.prerotate(turn, between);
        } else if (forward * direction > 0.0f) {
            other.prerotate(up, EA::Math::kPi);
        }
        other = multiply(Rotation.invert(), other);
        other.getAngleAxis(otherAngle, otherAxis);
        if (EA::Math::fAbs(minradian(otherAngle)) < EA::Math::fAbs(minradian(angle))) {
            angle = otherAngle;
            axis = otherAxis;
        }
    }
}

void cBoarder::flagEventAddPoints(int points)
{
    switch (gGameData.Roster.Mode) {
    case kGameModePracticeShowoff:
    case kGameModeCircuitShowoff:
        flagEventBoostPowerUp(RiderMetrix.evAddPoints(points));
        break;
    }
}

void cBoarder::flagEventTrickMultiplier(float multiplier)
{
    if (gGameData.Roster.Mode == kGameModePracticeShowoff || gGameData.Roster.Mode == kGameModeCircuitShowoff) {
        if (MotionState == MS_Air || MotionState == MS_Railslide) {
            RiderMetrix.evCollectMultiplier(multiplier);
        }
    }
    if (Driver == kDriver_Player) {
        gpBXAudio->PlayMultiplierSound(multiplier);
    }
}

void cBoarder::flagEventPathCheckpoint(int bonusSeconds)
{
    if (gGameData.Roster.Mode == kGameModePracticeShowoff || gGameData.Roster.Mode == kGameModeCircuitShowoff) {
        return; // ONLINE: riders of other machines count as well, so the event says who was first (flagEventCheckpointTime)
    } else if (gGameData.Roster.Mode == kGameModePracticeRace || gGameData.Roster.Mode == kGameModeCircuitRace) {
        int lead = getLead();
        RiderMetrix.evCheckpoint(0, lead);
    }
    gpBXAudio->SayCheckpoint(this);
}

void cBoarder::flagEventCheckpointTime(int bonusSeconds)
{
    if (FinishTime >= 0) {
        return;
    }
    float seconds = bonusSeconds;
    RiderMetrix.evCheckpoint(1, seconds);
    cAppMan::TheAppMan->Game->AI->EventTimer += seconds;
    gpBXAudio->SayCheckpoint(this);
}

void cBoarder::flagEventTimeBonus(float seconds)
{
    if (gGameData.Roster.Mode == kGameModePracticeShowoff || gGameData.Roster.Mode == kGameModeCircuitShowoff) {
        RiderMetrix.addTimeBonus(seconds);
        cAppMan::TheAppMan->Game->AI->EventTimer += seconds;
    }
    gpBXAudio->PlayTimeBonusSound(seconds);
}

void cBoarder::extendSpeedBoost(float seconds)
{
    SpeedBoostSec = seconds < SpeedBoostSec ? SpeedBoostSec : seconds;
}

void cBoarder::extendTrickBoost(float seconds)
{
    TrickBoostSec = seconds < TrickBoostSec ? TrickBoostSec : seconds;
    HasTrickBoost = 1;
}

void cBoarder::addShowoffBoost(float power)
{
    if (gGameData.Roster.Mode == kGameModePracticeShowoff || gGameData.Roster.Mode == kGameModeCircuitShowoff) {
        flagEventBoostPowerUp(power);
    }
}

void cBoarder::recordWipeout()
{
    if (gGameData.Roster.Mode == kGameModePracticeKnockdown && FinishTime >= 0) {
        return; // ONLINE: the results are up by then, and others may still be riding
    }
    RiderMetrix.evWipeout(gGameData.Roster.Mode == kGameModePracticeKnockdown);
}

void cBoarder::awardKnockdown(const cBoarder* of)
{
    if (gGameData.Roster.Mode == kGameModePracticeKnockdown && (FinishTime >= 0 || of->FinishTime >= 0)) {
        return; // ONLINE: as recordWipeout
    }
    RiderMetrix.evFrag();
    flagEventBoostPowerUp(1.0f);
}

float cBoarder::getStartGateKneeOffset()
{
    return Entry->Scale / cRace::Now->Rules.Size * -100.0f + 75.0f; // ONLINE: it is taken times their size again
}

float cBoarder::getStartGateHorizOffset()
{
    return Entry->Scale * 90.0f - 90.0f;
}

float cBoarder::getTotalPathDistance()
{
    return TotalPathDistance;
}

int cBoarder::getRaceTime()
{
    int time = FinishTime;
    if (time < 0) {
        time = cAppMan::TheAppMan->Game->AI->EventTimer * 100.0f;
    }
    if (time < 0) {
        return 0;
    }
    return time;
}

void cBoarder::flagEventBump(cBoarder* other)
{
    int index = other->AIIndex;
    tRosterEntry* entry = other->Entry;
    Slots[index].NumBumps++;
    if (entry->SlotId >= 0 && Entry->SlotId < 0) {
        Slots[index].Annoyance += 9;
        if (Slots[index].Annoyance >= Slots[index].AngerLimit) {
            Slots[index].Annoyance = Slots[index].AngerLimit;
        }
        if (Slots[index].Annoyance == Slots[index].AngerLimit) {
            startAnger(other);
        }
    }
}

void cBoarder::flagEventHardBump(cBoarder* other)
{
    int index = other->AIIndex;
    tRosterEntry* entry = other->Entry;
    Slots[index].NumHardBumps++;
    if (entry->SlotId >= 0) {
        if (Entry->SlotId < 0) {
            Slots[index].Annoyance += 15;
            if (Slots[index].Annoyance >= Slots[index].AngerLimit) {
                Slots[index].Annoyance = Slots[index].AngerLimit;
            }
            if (Slots[index].Annoyance == Slots[index].AngerLimit) {
                startAnger(other);
            }
        }
    } else if (Entry->SlotId >= 0) {
        if (other->PissedOff && other->PissedAIIndex == AIIndex) {
            other->coolAnger(kAngerCooling_HardBump);
        }
        other->Slots[AIIndex].AttackPoints += 1;
    }
}

void cBoarder::flagEventKnockdown(cBoarder* other)
{
    int index = other->AIIndex;
    tRosterEntry* entry = other->Entry;
    Slots[index].NumKnockdowns++;
    if (entry->SlotId >= 0) {
        if (Entry->SlotId < 0) {
            Slots[index].Annoyance += 30;
            if (Slots[index].Annoyance >= Slots[index].AngerLimit) {
                Slots[index].Annoyance = Slots[index].AngerLimit;
            }
            if (Slots[index].Annoyance == Slots[index].AngerLimit) {
                startAnger(other);
            }
        }
    } else if (Entry->SlotId >= 0) {
        if (other->PissedOff && other->PissedAIIndex == AIIndex) {
            other->coolAnger(kAngerCooling_Knockdown);
        }
        other->Slots[AIIndex].AttackPoints += 2;
    }
}

void cBoarder::startAnger(cBoarder* other)
{
    if (!PissedOff) {
        PissedOff = true;
        HasGivenUpAnger = false;
        AngerStartTick = cAppMan::TheAppMan->Game->AI->Tick;
        PissedAIIndex = other->AIIndex;
    } else if (PissedAIIndex == other->AIIndex) {
        AngerStartTick = cAppMan::TheAppMan->Game->AI->Tick;
        HasGivenUpAnger = false;
    } else {
        coolAnger(kAngerCooling_GaveUp);
        PissedOff = true;
        HasGivenUpAnger = false;
        AngerStartTick = cAppMan::TheAppMan->Game->AI->Tick;
        PissedAIIndex = other->AIIndex;
    }
    if (Slots[PissedAIIndex].Anger >= 80.98926f) {
        PissedOffType = kAnger_High;
        gpBXAudio->SayRiderAngry(this, other);
        Slots[PissedAIIndex].AttackPoints += 3;
    } else if (Slots[PissedAIIndex].Anger >= 60.0f) {
        PissedOffType = kAnger_Medium;
        Slots[PissedAIIndex].AttackPoints += 2;
    } else {
        PissedOffType = kAnger_Low;
        Slots[PissedAIIndex].AttackPoints += 1;
    }
    if (Slots[PissedAIIndex].Relation == RELATION_FRIEND) {
        PissedOffType = kAnger_Low;
    }
    Slots[PissedAIIndex].Anger += 15;
    if (Slots[PissedAIIndex].Anger > Slots[PissedAIIndex].MaxAnger) {
        Slots[PissedAIIndex].Anger = Slots[PissedAIIndex].MaxAnger;
    }
    Slots[PissedAIIndex].Annoyance = 0;
}

void cBoarder::coolAnger(int reason)
{
    if (PissedOff) {
        switch (reason) {
        case kAngerCooling_GaveUp:
            HasGivenUpAnger = true;
            Slots[PissedAIIndex].Annoyance -= 15;
            break;
        case kAngerCooling_HardBump:
            Slots[PissedAIIndex].Annoyance -= 45;
            break;
        case kAngerCooling_Knockdown: {
            int annoyance = Slots[PissedAIIndex].Annoyance;
            int half = annoyance / 2;
            int lower = annoyance - 45;
            if (half > 45) {
                lower = annoyance - half;
            }
            Slots[PissedAIIndex].Annoyance = lower;
            break;
        }
        }
        if (Slots[PissedAIIndex].Annoyance < 0) {
            Slots[PissedAIIndex].Annoyance = 0;
        }
    }
}

void cBoarder::updateAnger()
{
    if (PissedOff && PissedOffType == kAnger_Medium && !HasGivenUpAnger
        && AngerStartTick + 360.44952f < cAppMan::TheAppMan->Game->AI->Tick) {
        coolAnger(kAngerCooling_GaveUp);
    }
}

void cBoarder::updateRelation(cBoarder* other)
{
    int index = other->AIIndex;
    float bumps = Slots[index].NumBumps;
    float hardBumps = Slots[index].NumHardBumps;
    float knockdowns = Slots[index].NumKnockdowns;
    float startAnger = Slots[index].StartAnger;
    float anger = Slots[index].Anger;
    float total = bumps + hardBumps + knockdowns;
    // The harder the contacts were on average, the more of the change in the race is kept; without any, none.
    if (total != 0.0f) {
        Slots[index].Anger = startAnger + (bumps + hardBumps * 2.0f + knockdowns * 3.0f) / (total * 3.0f) * (anger - startAnger);
    } else {
        Slots[index].Anger = startAnger;
    }
}

int cBoarder::getLead()
{
    int count = cAppMan::TheAppMan->getGame()->AI->NumberOfRidersAllocated;
    for (int i = 0; i < count; i++) {
        cBoarder* other = cAppMan::TheAppMan->Game->getRider(i);
        if ((RaceRanking == 0 && other->RaceRanking == 1) || (RaceRanking > 0 && other->RaceRanking == 0)) {
            float target = getTotalPathDistance();
            float otherRemaining = target - other->getDistanceLeft();
            float remaining = target - getDistanceLeft();
            float rate;
            if (remaining <= 0.0f) {
                if (otherRemaining <= 0.0f) {
                    return 0;
                }
                rate = other->getRaceTime() / otherRemaining;
            } else {
                rate = getRaceTime() / remaining;
            }
            int ownTime = getRaceTime();
            return static_cast<int>(rate * (otherRemaining - remaining)) + ownTime - other->getRaceTime();
        }
    }
    return 0;
}

int cBoarder::estimateFinishTime()
{
    if (FinishTime >= 0) {
        return getRaceTime();
    }
    float target = getTotalPathDistance();
    float remaining = target - getDistanceLeft();
    if (remaining <= 0.0f) {
        return getRaceTime();
    }
    return getRaceTime() * target / remaining;
}

bool cBoarder::isRecord()
{
    tRecordTable* records = gGameData.getRecords(kRecordList_Race, gGameData.Roster.Course);
    return estimateFinishTime() < records->Entries[records->Count - 1].Value;
}

void cBoarder::scheduleGoodReaction(int isWanted, float amount)
{
    if (isWanted) {
        GoodReactionTick = cAppMan::TheAppMan->Game->AI->Tick;
        GoodReactionAmount = amount;
        BadReactionTick = -1;
    } else {
        GoodReactionTick = -1;
    }
}

void cBoarder::scheduleBadReaction(int isWanted)
{
    if (isWanted) {
        GoodReactionTick = -1;
        BadReactionTick = cAppMan::TheAppMan->Game->AI->Tick;
    } else {
        BadReactionTick = -1;
    }
}

bool cBoarder::hasAllUberTricks()
{
    return RiderMetrix.Totals.NumUberTricks >= 6;
}

void cBoarder::setBoardSoundsMuted(int isMuted)
{
    if (BoardSoundsMuted != isMuted) {
        BoardSoundsMuted = isMuted;
        if (!isMuted) {
            BoardSoundSteps = 5;
        }
    }
}

int cBoarder::takeBoardSoundStep()
{
    if (BoardSoundSteps > 0) {
        return BoardSoundSteps--;
    }
    return 0;
}

bool cBoarder::isHoldingTrick()
{
    if (GrabHoldTicks > 0) {
        return true;
    }
    if (TweakState != kTweak_Uber) {
        return false;
    }
    return RiderAnim.getCurrentAnimFramePercent(kSEQR_Body) >= 0.5f;
}

} // namespace ssx::online::tricky::ride
