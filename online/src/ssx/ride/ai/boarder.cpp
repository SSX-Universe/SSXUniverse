// Copied from SSX (2000)'s decomp (ai/boarder.cpp): changed only to run in SSX Online (// ONLINE:).
#include <cmath>

#include "riding.h"
#include "ai/boarderanim.h"
#include "ai/boarderhandler.h"
#include "math/eamath.h"
#include "math/quat.h"
#include "camera/camera.h"
#include "path/pathsys.h"
#include "intersect/intersect.h"
#include "intersect/worldline.h"
#include "input/input.h"
#include "main/gametable.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Descriptive file name (the real one isn't known).

// Placement new (as animation/boardermodel has it).
// PORT: placement new is in ps2/compat.h

static inline int getMode() { return gRoster.Mode; }

// The replay, through an inline that asserts the game after the load.
static inline cReplay* getRiderReplay()
{
    cGame* game = gApplication.getGame();
    cReplay* replay = game->Replay;
    ASSERT(game != 0);
    return replay;
}

// Descriptive name: the sixteen elements written column by column.
static inline void setIdentity(t4Matrix& m)
{
    m.Rows[0].Vector.X = 1.0f;
    m.Rows[1].Vector.X = 0.0f;
    m.Rows[2].Vector.X = 0.0f;
    m.Rows[3].Vector.X = 0.0f;
    m.Rows[0].Vector.Y = 0.0f;
    m.Rows[1].Vector.Y = 1.0f;
    m.Rows[2].Vector.Y = 0.0f;
    m.Rows[3].Vector.Y = 0.0f;
    m.Rows[0].Vector.Z = 0.0f;
    m.Rows[1].Vector.Z = 0.0f;
    m.Rows[2].Vector.Z = 1.0f;
    m.Rows[3].Vector.Z = 0.0f;
    m.Rows[0].Vector.W = 0.0f;
    m.Rows[1].Vector.W = 0.0f;
    m.Rows[2].Vector.W = 0.0f;
    m.Rows[3].Vector.W = 1.0f;
}

struct tRiderMatrix {
    t4Vector zAxis() const
    {
        return t4Vector(Rows[2].Vector.X, Rows[2].Vector.Y, Rows[2].Vector.Z, Rows[2].Vector.W);
    }
    t4vect Rows[4];
};
static inline const tSurfData* surfaceOf(const cSurfPropCache* table, int surface)
{
    ASSERT((unsigned)surface < eST_Num);
    return &table->SurfData[surface];
}

cBoarder::cBoarder() : RiderAnim(0), HairAnim(0)
{
    t4Vector position(0.0f, 0.0f, 0.0f, 1.0f);
    Position = position;
    t4Vector velocity(0.0f, 0.0f, 0.0f, 0.0f);
    Velocity = velocity;
    AirPredictor.setRider(this);
    Speed = 0.0f;
    LaunchAmount = 0.0f;
    SphereTree.setBones(DefaultBones);
    Opacity = 1.0f;
    ViewIndex = -1;
    Unknown3C = 0;
    FadeAlpha = 0.0f;
}

cBoarder::~cBoarder()
{
    dropModel();
}

// Lets go of the rider's model and its animation players, once the drawing thread is idle.
void cBoarder::dropModel()
{
    Model.reset();
    if (RiderAnim) {
        RiderAnim->reset();
        RiderAnim = 0;
    }
    if (HairAnim) {
        HairAnim->reset();
        HairAnim = 0;
    }
}

void cBoarder::setEntry(int index, tRosterEntry* entry)
{
    AIIndex = index;
    Entry = entry;
    BoardKind = entry->BoardKind;
    IsGoofyStance = entry->Goofy;
}

// Puts the rider at the start of his AI path and resets him.
void cBoarder::initAlways()
{
    LoCheckOffset = 0.0f;
    Opacity = 1.0f;
    HiCheckOffset = 0.0f;
    NormalDivergence = 0.0f;
    LastImpactNormal = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    AirBounceyFactor = 0.0f;
    IsResetFree = 0;
    SurfaceChanged = 0;
    PrevEventMask = 0;
    EventMask = 0;
    LeanAngle = 0.0f;
    for (int i = 0; i < 50; i++) {
        setIdentity(DefaultBones[i]);
    }
    SphereTree.init(Entry->Scale);
    GroundHint.Clear();

    t4Vector direction = AIPath->getPathHeading(0.0f);
    float angle = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
    t4Vector position = t4Vector(AIPath->Start, 1.0f) +
                        getStartGateHorizOffset() * direction;
    putAt(position, t4Vector(0.0f, 0.0f, 0.0f, 0.0f), angle, 0.0f, 0);
    this->updateSkeleton();

    ASSERT(gApplication.Game);
    SnowDensity = gApplication.getGame()->SnowDensity;
    CurGrab = kIS_NoGrab;
    TweakState = kTweak_None;
    GrabHoldTicks = 0;
    for (int i = 0; i < kMaxRiders; i++) { // ONLINE: six in the game
        Slots[i].CollideTick = 0;
        Slots[i].ShovedTick = Slots[i].FeltTick = -1000; // ONLINE
        Slots[i].ShovedDown = false, Slots[i].NumFelt = 0;
        Slots[i].XYDist = 1e10f;
        Slots[i].Theta = 0.0f;
        Slots[i].NumHits = 0;
    }
    MotionState = MS_None;
    setMotionState(MS_Static);
    ControlState = CS_None;
    setControlState(CS_Void);

    SurfaceType = eST_Snow_Packed;
    ChatterMag = 0.0f;
    GridCell = -1;
    PrevGridCell = -1;
    cGame* game = gApplication.getGame();
    const tSurfData* surface = &game->SnowCache->SurfData[eST_Snow_Packed];
    ASSERT(game);
    PowderDepth1G = surface->PowderDepth1G;
    ASSERT(game);
    PowderDepth3G = surface->PowderDepth3G;
    tRaceRoster& settings = *gGameData.getRoster();
    SurfacePos = Position;
    TimeWarp = 1.0f;
    BoostWarp = 0.0f;
    StartPos = t3Vector(Position.Vector.X, Position.Vector.Y, Position.Vector.Z);
    IsRidingFakie = Entry->Goofy;
    SpeedBoostSec = 0.0f;
    TrickBoostSec = 0.0f;
    RideHeight = 0.0f;
    GroundAmount = 0.0f;
    ForwardDistance = 0.0f;
    WalkTurn = 0.0f;
    PrevRanking = -1;
    RaceRanking = 0;
    CheckID = -1;
    FinishTime = -1;
    HasTrickBoost = 0;
    DistanceLeft = MinDistanceLeft = TrackPath->BaseDistanceLeft;
    PathPos = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    IntersectPos = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    LapDistanceLeft = 0.0f;
    if (settings.Laps > 1) { // ONLINE: on any course with laps, in place of the game's one
        for (int i = 0; i < gPaths.NumTrackPaths; i++) {
            cEventPath* path = &gPaths.TrackPaths[i];
            tPathEventNode* event = path->findEvent(PE_Lap);
            if (event) {
                LapDistanceLeft = path->BaseDistanceLeft - event->ParamStart;
                break;
            }
        }
        LapsLeft = settings.Laps + 1; // one goes off each time the rider crosses the line, the first time at the start
    } else {
        LapsLeft = 0;
    }
    updateTrackPath();
    TotalPathDistance = DistanceLeft;
    if (settings.Laps > 1) {
        TotalPathDistance += gPaths.getMainPath()->BaseDistanceLeft * settings.Laps;
    }
    NumCheckpoints = 0;
    BoostPowerBar = Entry->StartBoost;
    AirPredictor.reset();
    cRiderMetrix* scoring = getScoring();
    scoring->evReset();
    scoring->reset();
    scoring->Rider = this; // PORT: by name
    ExtraAnim = kExtraAnim_None;
    RailslideMode = kRSM_None;
}

// How far it is to the end of the race, the laps still to come with it.
float cBoarder::getDistanceLeft()
{
    if (LapsLeft == 0) {
        return DistanceLeft;
    }
    float step = gPaths.getMainPath()->BaseDistanceLeft;
    if (step <= 0.0f) {
        step = 1.0f;
    }
    if (DistanceLeft < LapDistanceLeft) {
        return LapsLeft * step + DistanceLeft;
    }
    return (LapsLeft - 1) * step + DistanceLeft;
}

// Makes the rider's animation player (one class for the alpine board and one for the others), and a second one for
// the hair of Elise, Kaori and Zoe.
void initAnimation(cBoarder* rider)
{
    if (rider->RiderAnim) {
        return;
    }
    ASSERT(!rider->HairAnim);
    static_assert(sizeof(cRiderAnimAlpine) <= sizeof(rider->RiderAnimSpace) && sizeof(cRiderAnimUsual) <= sizeof(rider->RiderAnimSpace) &&
                  sizeof(cHairAnim) <= sizeof(rider->HairAnimSpace)); // PORT
    if (rider->BoardKind == kBoard_Alpine) {
        rider->RiderAnim = new (rider->RiderAnimSpace) cRiderAnimAlpine;
    } else {
        rider->RiderAnim = new (rider->RiderAnimSpace) cRiderAnimUsual;
    }
    rider->RiderAnim->setRider(rider);

    int head = rider->Entry->HeadModelId;
    if (head == kHead_Elise || head == kHead_Kaori || head == kHead_Zoe || head == kHead_Elise2 || head == kHead_Kaori2 ||
        head == kHead_Zoe2) {
        cHairAnim* hair = new (rider->HairAnimSpace) cHairAnim(rider->Entry->HeadModelId);
        cSkelSequenceList* list = &hair->List;
        list->Rider = rider;
        list->Player = hair;
        rider->HairAnim = hair;
        hair->Rider = rider;
        hair->reset();
    }
}

// Moves the body's and the hair's animations on.
void cBoarder::updateAnimation()
{
    if (RiderAnim) {
        RiderAnim->updateAnimation(tickStep(1.0f));
    }
    if (HairAnim) {
        HairAnim->updateAnimation(tickStep(1.0f));
    }
}

// Ends the body's and the hair's animations that are over.
void cBoarder::expireAnimation()
{
    if (RiderAnim) {
        RiderAnim->expireAnimation();
    }
    if (HairAnim) {
        HairAnim->expireAnimation();
    }
}

// One step of the rider: his eased values, his motion, his paths, then the command and his control.
void cBoarder::update()
{
    if (Model.InUse == 0) {
        return;
    }
    if (!gApplication.getGame()->isPaused()) {
        ForwardDistance += Velocity * Forward * tickStep(TimeWarp / 60.0f);
        AirCycle.update();
        Brake.update();
        Crouch.update();
        Lean.update();
        PrewindSpin.update();
        PrewindFlip.update();
        LeanOffset.update();
        BoostPulse.update();
        BoostPulseHold.update();

        const tSurfData* surface = surfaceOf(gApplication.getGame()->SnowCache, SurfaceType);
        float target;
        if (MotionState == MS_Ground) {
            target = surface->RideHeight;
        } else {
            target = 0.0f;
        }
        RideHeight = rateslide(RideHeight, target, tickStep(100.0f / 60.0f));
        float angle = 0.0f;
        if (BoardKind != kBoard_Alpine && MotionState != MS_Static) {
                angle = EA::Math::fATan2(reinterpret_cast<const tRiderMatrix&>(BoardMatrix).zAxis() * Side,
                                         reinterpret_cast<const tRiderMatrix&>(BoardMatrix).zAxis() * Forward);
        }
        WalkTurn = rateslide(WalkTurn, angle, tickStep(0.05235988f));
        PowderDepth1G = rateslide(PowderDepth1G, surface->PowderDepth1G, tickStep(100.0f / 60.0f));
        PowderDepth3G = rateslide(PowderDepth3G, surface->PowderDepth3G, tickStep(100.0f / 60.0f));
        float time = 0.0f;
        if (MotionState == MS_Ground) {
            time = 1.0f;
        }
        GroundAmount = rateslide(GroundAmount, time, tickStep(0.1f / 60.0f));

        SpeedBoostSec -= TICK_DT;
        if (SpeedBoostSec <= 0.0f) {
            SpeedBoostSec = 0.0f;
        }
        TrickBoostSec -= TICK_DT;
        if (TrickBoostSec <= 0.0f) {
            TrickBoostSec = 0.0f;
        }
        Handler->resolveMotion();

        float limit = 2930.6113f;
        if (SpeedBoostSec > 0.0f) {
            limit = 3347.2222f;
        } else if (BoostWarp > 0.0f) {
            if (BoostPowerBar > 0.66599226f) {
                limit = 3347.2222f;
            } else if (BoostPowerBar > 0.33362994f) {
                limit = 3212.4773f;
            } else if (BoostPowerBar > 0.0f) {
                limit = 3102.5244f;
            }
        }
        if (port_rule_speed(this) && limit < Speed) {
            limit = Speed; // PORT: Uncapped speed; without it they slow down again by the game's 3.47 a frame
        }
        if (TerminalVelocity < limit) {
            TerminalVelocity = limit;
        } else {
            float slower = TerminalVelocity - tickStep(3.472222f);
            TerminalVelocity = limit < slower ? slower : limit;
        }
        if (Speed > TerminalVelocity) {
            Velocity *= TerminalVelocity / Speed;
            Speed = TerminalVelocity;
        }
        if (tickFrame60()) {
            getScoring()->addSpeed(Speed);
        }

        PrevEventMask = EventMask;
        EventMask = 0;
        updateTrackPath();
        updateAIPath();
        float now = gApplication.getGame()->SnowDensity;
        if (EventMask & (1 << PE_Tunnel)) {
            now = 0.0f;
        }
        SnowDensity = rateslide(SnowDensity, now, tickStep(1.0f / 120.0f));
        updateExtraAnim();

        tControlCmd input;
        CommandState = ControlState; // ONLINE: to hold a ride against a recording
        getControlCmd(&input);
        LastCommand = reinterpret_cast<const unsigned int&>(input);
        Handler->updateControl(input);
        LastImpactNormal *= tickKeep(0.98f);
        NormalDivergence *= tickKeep(0.95603746f);
        if (NormalDivergence > 4.492007f) {
            IsResetFree = 1;
            resetToPath(101.46069f);
            NormalDivergence = 0.0f;
        }
        AirBounceyFactor *= tickKeep(0.9782825f);
        if (AirBounceyFactor > 12.002146f) {
            IsResetFree = 1;
            resetToPath(101.46069f);
            AirBounceyFactor = 0.0f;
        }
        if (Position.Vector.Z < gCourseData.bottomAt(Position) - 10000.0f) { // ONLINE: as in SSX Tricky; the courses here can have holes
            IsResetFree = 1;
            resetToPath(101.46069f);
        }
        getScoring()->update();
        if (ControlState != CS_ResetWait) {
            updateHairAnim();
        }
        if (gApplication.getGame()->AI->CurrentAIState != AIS_PreRace &&
            gApplication.getGame()->AI->CurrentAIState != AIS_EndRace) {
            checkOpponentCollisions();
        }
        updateLeanOffset();
    }
    Handler->cBoarderRender::update();
}

// Puts the rider at the start of a track path and an AI path.
void cBoarder::setPaths(cEventPath* first, cAIPath* second)
{
    TrackPath = first;
    AIPath = second;
    PathParam = 0;
    PrevPathParam = 0;
    PathDistXY = 0;
    AIPathIntersect.NodeID = -1;
    TrackPathIntersect.NodeID = -1;
}

// Finds the place on the AI path nearest to the rider, and looks for a better path at a fork, near the path's end, or
// once a second when he is far from it.
void cBoarder::updateAIPath()
{
    PrevPathParam = PathParam;
    PathParam = AIPath->intersectPath(Position, &PathPos, &PathDistXY, &AIPathIntersect);
    IntersectPos = AIPath->getPathPos(PathParam + 800.0f, 0);
    if (FinishTime < 0) {
        if (PathDistXY > 500.0f && tickFrame60() && gApplication.getGame()->AI->Tick % 60 == 0) {
            checkAIPathSwitch(0);
        } else if (AIPath->getLength() - 200.0f < PathParam) {
            checkAIPathSwitch(1);
        } else if (AIPath->isForkInPath(PrevPathParam, PathParam)) {
            checkAIPathSwitch(0);
        }
    }
    PathHeading = EA::Math::fATan2(IntersectPos.Vector.Y - PathPos.Vector.Y, IntersectPos.Vector.X - PathPos.Vector.X);
}

// Follows the event path: how far the rider is from its end, the events passed, and whether another path fits.
void cBoarder::updateTrackPath()
{
    t4Vector nearest;
    float distance;
    int count = 0;
    float along = TrackPath->intersectPath(Position, &nearest, &distance, &TrackPathIntersect);
    DistanceLeft = TrackPath->BaseDistanceLeft - along;
    if (LapsLeft > 0) {
        cEventPath* path = gPaths.getMainPath();
        if (DistanceLeft - MinDistanceLeft > path->BaseDistanceLeft * 0.5f) {
            MinDistanceLeft = DistanceLeft;
        }
    }
    tPathEventNode** events;
    if (DistanceLeft < MinDistanceLeft) {
        count = TrackPath->getEventsInRange(MinDistanceLeft, DistanceLeft, &events, &EventMask, 0);
        ASSERT(count < 50);
        MinDistanceLeft = DistanceLeft;
    }
    if (FinishTime < 0) {
        cEventPath* previous = TrackPath;
        if (distance > 500.0f && tickFrame60() && gApplication.getGame()->AI->Tick % 60 == 0) {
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
                ASSERT(count < 50);
                MinDistanceLeft = DistanceLeft;
            }
        }
    }
    for (int i = 0; i < count; i++) {
        flagEventPathEvent(events[i]);
    }
}

// Picks the event path that fits where the rider is and where he is heading. With leave set, he must change paths.
void cBoarder::checkTrackPathSwitch(int leave)
{
    t4Vector position = Position + 800.0f * !Velocity;
    cEventPath* paths[3];
    t4Vector nearest;
    float distance;
    float best = 1e37f;
    cEventPath* found = TrackPath;
    int count = gPaths.getNearestTrackPaths(position, paths, 3);
    for (int i = 0; i < count; i++) {
        if (leave && paths[i] == TrackPath) {
            continue;
        }
        float along = paths[i]->intersectPath(position, &nearest, &distance);
        if (paths[i] == TrackPath && fabsf(paths[i]->BaseDistanceLeft - DistanceLeft - along) > 1600.0f) {
            TrackPathIntersect.NodeID = -1;
        }
        t4Vector ahead = position - paths[i]->getPathPos(along + 800.0f, 0);
        t4Vector away = Position - nearest;
        float total = away * away + ahead * ahead;
        if (total < best) {
            found = paths[i];
            best = total;
        }
    }
    TrackPath = found;
}

// Picks the AI path that fits where the rider is and where he is heading. With leave set, he must change paths. A
// computer
// rider also looks at the paths' first data word: he wants 0, 50 or 100, by the race and how he is doing.
void cBoarder::checkAIPathSwitch(int leave)
{
    t4Vector position = Position + 800.0f * !Velocity;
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
    int count = gPaths.getNearestAIPaths(position, paths, 6);
    for (int i = 0; i < count; i++) {
        if (paths[i] == AIPath && leave) {
            continue;
        }
        float along = paths[i]->intersectPath(position, &nearest, &distance);
        if (along > paths[i]->getLength() - 200.0f) {
            continue;
        }
        t4Vector ahead = position - paths[i]->getPathPos(along + 800.0f, 0);
        t4Vector away = Position - nearest;
        float total = away * away + ahead * ahead;
        if (Driver == kDriver_Computer) {
            int difference = paths[i]->PathAttributes - wanted;
            if (difference < 0) {
                difference = -difference;
            }
            difference = 100 - difference;
            total -= difference * 23187.357f;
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
        AIPathIntersect.NodeID = -1;
        AIPath = found;
        PathParam = found->intersectPath(Position, &PathPos, &PathDistXY, &AIPathIntersect);
        IntersectPos = AIPath->getPathPos(PathParam + 800.0f, 0);
        PrevPathParam = PathParam;
    }
}

// Starts putting the rider back on his path, this high: where he is, or in a knockdown practice with others at the
// average of their distances from the end.
void cBoarder::resetToPath(float height)
{
    if (FinishTime >= 0 || !AIPath->canResetAt(PathParam)) {
        return;
    }
    tRaceRoster& race = *gGameData.getRoster();
    if (race.Mode == kGameModePracticeKnockdown && race.NumPlayers >= 2) {
        // ONLINE: without those who are at the finish, which would take whoever is lost nearly there.
        float sum = 0.0f;
        int others = 0;
        for (int i = 0; i < race.NumPlayers; i++) {
            const cBoarder* of = gApplication.getGame()->getRider(i);
            if (of == this || of->FinishTime >= 0) {
                continue;
            }
            sum += of->DistanceLeft;
            others++;
        }
        if (others > 0) {
            startReset(sum / others, height);
            return;
        }
    }
    if (Driver == kDriver_Player) {
        gpBXAudio->PlayReset();
    }
    Handler->cResetWaitControlState::ResetDistanceLeft = -1.0f;
    Handler->cResetWaitControlState::ResetHeight = height;
    setMotionState(MS_Static);
    setControlState(CS_ResetWait);
}

// Puts the rider on his AI path at this height, on his way along it, and restarts his view.
void cBoarder::putAtPath(float height)
{
    PathPos = AIPath->getResetPos(PathParam);
    t4Vector direction = AIPath->getPathHeading(PathParam);
    float heading = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
    direction.Vector.X *= 833.33331f;
    direction.Vector.Y *= 833.33331f;
    direction.Vector.Z = 0.0f;
    putAt(PathPos, direction, heading, height, 0);
    if (ViewIndex >= 0) {
        restartView(gApplication.getGame()->getView(ViewIndex)->Camera);
    }
}

// Starts putting the rider back on the path, this far from the end of the course and this high, where the path lets it.
void cBoarder::startReset(float first, float second)
{
    if (FinishTime < 0 && AIPath->canResetAt(PathParam)) {
        if (first < 0.0f) {
            first = 0.0f;
        }
        Handler->cResetWaitControlState::ResetDistanceLeft = first;
        Handler->cResetWaitControlState::ResetHeight = second;
        setMotionState(MS_Static);
        setControlState(CS_ResetWait);
    }
}

// Puts the rider on the AI path nearest to the point at this distance of the track.
void cBoarder::putAtDistance(float first, float second, int third)
{
    t4Vector position;
    TrackPath = gPaths.findTrackPathAt(&position, first);
    float best = 1e37f;
    cAIPath* paths[6];
    int count = gPaths.getNearestAIPaths(position, paths, 6);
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
    IntersectPos = AIPath->getPathPos(PathParam + 800.0f, 0);
    PathHeading = EA::Math::fATan2(IntersectPos.Vector.Y - PathPos.Vector.Y, IntersectPos.Vector.X - PathPos.Vector.X);
    TrackPathIntersect.NodeID = -1;
    AIPathIntersect.NodeID = -1;
    DistanceLeft = TrackPath->BaseDistanceLeft - TrackPath->intersectPath(PathPos, &nearest, &distance,
                                                                          &TrackPathIntersect);
    if (LapsLeft > 0) {
        float length = gPaths.getMainPath()->BaseDistanceLeft;
        if ((DistanceLeft - MinDistanceLeft) < 0.0f || (DistanceLeft - MinDistanceLeft) > length * 0.5f) {
            MinDistanceLeft = DistanceLeft;
        }
    }
    t4Vector direction = AIPath->getPathHeading(PathParam);
    float heading = EA::Math::fATan2(direction.Vector.Y, direction.Vector.X);
    direction.Vector.X *= 833.33331f;
    direction.Vector.Y *= 833.33331f;
    direction.Vector.Z = 0.0f;
    putAt(PathPos, direction, heading, second, 0);
    if (ViewIndex >= 0) {
        restartView(gApplication.getGame()->getView(ViewIndex)->Camera);
    }
}

// What a path event does to the rider.
void cBoarder::flagEventPathEvent(tPathEventNode* event)
{
    if (gApplication.getGame()->LessonMan) {
        if (event->Type == PE_LessonEvent) {
            gApplication.getGame()->LessonMan->playCue(event->Arg);
        }
        if (event->Type == PE_FinishLine) {
            gApplication.getGame()->LessonMan->onFinishLine();
        }
        return;
    }
    if (event->Type == PE_FinishLine && LapsLeft == 0) {
        doFinishEvent();
    }
    if (event->Type == PE_Lap && LapsLeft > 0) {
        getScoring()->showLapsLeft(LapsLeft);
        LapsLeft--;
    }
    if (event->Type == PE_Checkpoint && FinishTime < 0) {
        flagEventPathCheckpoint(event->Arg);
    }
    if (((EventMask & ~PrevEventMask) >> event->Type) & 1) {
        if (event->Type == PE_Checkpoint) {
            gpBXAudio->SayRankingChange(this, PrevRanking, RaceRanking);
            PrevRanking = RaceRanking;
        }
        if (gApplication.getGame()->isFocusRider(AIIndex)) {
            switch (event->Type) {
            case PE_Music0:
                gpBXAudio->MUSIC_Event(0);
                break;
            case PE_Music1:
                gpBXAudio->MUSIC_Event(1);
                break;
            case PE_Music2:
                gpBXAudio->MUSIC_Event(2);
                break;
            case PE_Music3:
                gpBXAudio->MUSIC_Event(3);
                break;
            case PE_Music4:
                gpBXAudio->MUSIC_Event(4);
                break;
            case PE_Music5:
                gpBXAudio->MUSIC_Event(5);
                break;
            case PE_Music6:
                gpBXAudio->MUSIC_Event(6);
                break;
            case PE_Music7:
                gpBXAudio->MUSIC_Event(7);
                break;
            case PE_Music8:
                gpBXAudio->MUSIC_Event(8);
                break;
            }
            switch (event->Type) {
            case PE_StandingRemark:
                if (gRoster.Laps <= 1 || LapsLeft == gRoster.Laps) {
                    gpBXAudio->SayPathRemark(PE_StandingRemark);
                }
                break;
            case PE_FinishLine:
                gpBXAudio->SayPathRemark(PE_FinishLine);
                break;
            }
        }
    }
}

void cBoarder::rumbleOnHit(const t4Vector& position, const t4Vector& a, const t4Vector& b)
{
    Handler->addTrail(position, a, b);
}

void cBoarder::rumble(float)
{
}

void cBoarder::resetEffects()
{
    resetHandlerEffects(Handler);
}

// The race starts: he leaves the gate if he was getting ready for it.
void cBoarder::launchFromGate()
{
    if (ControlState == CS_GateAnticipate) {
        setControlState(CS_GateLaunch);
    }
}

// Shows the HUD, and has the rider get ready for the start, or sit until his player goes.
void cBoarder::waitAtGate(int flag)
{
    gApplication.getGame()->OverlayMan->showOverlay(kOverlayHUD, -1);
    if (flag) {
        setControlState(CS_GateAnticipate);
    } else {
        setControlState(CS_SitAndWait);
    }
}

static inline void setDirection(cRiderAnim* player, int fakie, float angle)
{
    player->HeadingOffset = minradian(angle);
    player->IsFlipped = static_cast<tBool>(fakie);
}

// Puts the rider in the start gate: in the gate's pose with a countdown, or in the free ride one.
void cBoarder::putAtGate(int flag)
{
    cRiderAnim* player = RiderAnim;
    if (Entry->Goofy) {
        ASSERT(player);
        IsRidingFakie = 1;
        setDirection(player, IsRidingFakie, 3.1415927f);
    }
    if (flag) {
        RiderAnim->play(kAID_G_GATESTART, 0, kClipPoint_Start);
        GateRock.set(1.0f);
        KneeOffset = getStartGateKneeOffset();
    } else {
        RiderAnim->play(kAID_StartGateFreeRideAmbient, 0, kClipPoint_Start);
    }
    if (HairAnim) {
        HairAnim->startIdle();
    }
}

// Stops the rider and his animations; without the argument he can't be seen either.
void cBoarder::stopRider(int arg)
{
    if (RiderAnim) {
        RiderAnim->reset();
    }
    if (HairAnim) {
        HairAnim->reset();
    }
    Entry->Goofy = kStanceRegular;
    setControlState(CS_Void);
    setMotionState(MS_Static);
    if (!arg) {
        Opacity = 0.0f;
    }
}

// Keeps the stance he has for the next race.
void cBoarder::storeStance()
{
    Entry->Goofy = IsGoofyStance;
    Opacity = 1.0f;
}

// Puts the rider in the start gate, to wait for the lesson.
void cBoarder::putAtLessonGate()
{
    setControlState(CS_LessonWait);
    putAtGate(1);
}

static inline float ClampUnit(float value, float low,
                              float high) { return value < low ? low : (high < value ? high : value); }
// Adds to the boost bar, by the rider's trick ability, and starts the audio's check when that fills it.
void cBoarder::flagEventBoostPowerUp(float amount)
{
    float gain = amount * (Entry->Stats[kAbility_Trick] * 0.35966223f * (1.0f / 255.0f) +
                           0.9787758f);
    if (gain > 0.0f) {
        setTrickScore(gain);
    }
    if (noBoost()) {
        return; // ONLINE
    }
    if (BoostPowerBar < 0.85f && BoostPowerBar + gain >= 1.0f) {
        gpBXAudio->StartTurboUseCheck(this);
    }
    BoostPowerBar += gain;
    BoostPowerBar = ClampUnit(BoostPowerBar, 0.0f, 1.0f);
}

// Lets the boost bar run down slowly while he races.
void cBoarder::updateBoost()
{
    if (noBoost()) { // ONLINE
        BoostPowerBar = 0.0f;
        return;
    }
    if (port_rule_boost(this)) { // PORT: Unlimited boost
        BoostPowerBar = 1.0f;
        return;
    }
    if (FinishTime < 0 && BoostPowerBar != 0.0f) {
        BoostPowerBar -= (Entry->Stats[kAbility_BoostKeep] * -15.210359f * (1.0f / 255.0f) +
                      15.483508f) * 5.0000003e-06f;
        if (BoostPowerBar < 0.0f) {
            BoostPowerBar = 0.0f;
        }
    }
}

cBoarderHandler::cBoarderHandler()
{
    Handler = this;
}

// Changes the motion: the old one's loseFocus, then the new one's gainFocus.
void cBoarderHandler::_setMotionState(int state)
{
    if (state != MotionState) {
        loseMotionState(state);
        int previous = MotionState;
        MotionState = static_cast<eMotionState>(state);
        gainMotionState(previous);
    }
}

// Calls loseFocus of the motion he is in.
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

// Calls gainFocus of the motion he is in.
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

// Moves the rider by the motion he is in.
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

// Changes the control: the old one's loseFocus, then the new one's gainFocus.
void cBoarderHandler::_setControlState(int state)
{
    if (state != ControlState) {
        loseControlState(state);
        int previous = ControlState;
        ControlState = state;
        gainControlState(previous);
    }
}

// Calls loseFocus of the control he is in.
void cBoarderHandler::loseControlState(int next)
{
    switch (ControlState) {
    case CS_None:
        break;
    case CS_Void:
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
    case CS_FinishLine:
        break;
    case CS_Gate2Base:
        break;
    case CS_GateAnticipate:
        cGateAnticipateControl::loseFocus(next);
        break;
    case CS_GateLaunch:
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
    case CS_NaturalAir:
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
    case CS_SitAndWait:
        break;
    case CS_GetupFromSit:
        break;
    case CS_Air:
        break;
    case CS_Wipeout:
        cWipeOutControl::loseFocus(next);
        break;
    case CS_WipeoutRecover:
        cWipeOutRecoverControl::loseFocus(next);
        break;
    case CS_LessonWait:
        break;
    case CS_ResetWait:
        cResetWaitControl::loseFocus(next);
        break;
    }
}

// Calls gainFocus of the control he is in.
void cBoarderHandler::gainControlState(int previous)
{
    switch (ControlState) {
    case CS_None:
        break;
    case CS_Void:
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
    case CS_FakieCruise:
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
        break;
    case CS_Jump:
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
    case CS_SitAndWait:
        break;
    case CS_GetupFromSit:
        break;
    case CS_Air:
        cAirControl::gainFocus(previous);
        break;
    case CS_Wipeout:
        cWipeOutControl::gainFocus(previous);
        break;
    case CS_WipeoutRecover:
        break;
    case CS_LessonWait:
        cLessonWaitControl::gainFocus(previous);
        break;
    case CS_ResetWait:
        cResetWaitControl::gainFocus(previous);
        break;
    }
}

// Gives the command to the control he is in.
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
    case CS_Air:
        cAirControl::update(cmd);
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

// The camera of the player's view, none for a rider without one.
cBxCamera* cBoarder::getViewCamera()
{
    if (ViewIndex != -1) {
        return gApplication.getGame()->getView(ViewIndex)->Camera;
    }
    return 0;
}

// Puts the rider at a place, with a velocity, a heading and a height above the ground.
void cBoarder::putAt(const t4Vector& position, const t4Vector& velocity, float heading, float height, int flag)
{
    Position = position;
    Velocity = velocity;
    Speed = ~Velocity;
    TerminalVelocity = 0.0f;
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
    AirTurn.clear();
    RailslideMode = kRSM_None;
    ExtraAnim = kExtraAnim_None;
    AirTilt.clear();
    LeanOffset.clear();
    BoostPulse.clear();
    BoostPulseHold.clear();
    GroundNormal = t4Vector(0.0f, 0.0f, 1.0f, 0.0f);
    if (flag) {
        TrackPathIntersect.NodeID = -1;
        DistanceLeft = MinDistanceLeft = -1.0f;
        LapsLeft = 0;
    } else {
        t4Vector below = position;
        t4Vector above = position;
        below.Vector.Z -= height + 200.0f;
        above.Vector.Z += 200.0f;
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
                float angle = -EA::Math::fASin(sine);
                rotateOrientation(axis, angle);
            }
        }
    }
    DampGroundNormal = GroundNormal;
    DigDir = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    Position.Vector.Z += height;
    AirPredictor.reset();
    if (!flag) {
        if (RiderAnim) {
            RiderAnim->reset();
        }
        if (HairAnim) {
            HairAnim->reset();
        }
    }
    if (Entry->Goofy) {
        IsRidingFakie = 1;
        if (RiderAnim) {
            RiderAnim->HeadingOffset = minradian(3.1415927f);
            RiderAnim->IsFlipped = kTrue;
        }
    } else {
        IsRidingFakie = 0;
        if (RiderAnim) {
            RiderAnim->HeadingOffset = minradian(0.0f);
            RiderAnim->IsFlipped = kFalse;
        }
    }
    if (flag) {
        setMotionState(MS_Static);
        setControlState(CS_Void);
    } else if (height > 0.0f) {
        setMotionState(MS_Air);
        setControlState(CS_NaturalAir);
        if (RiderAnim) {
            RiderAnim->play(kAID_J_AIRT2S, 0, kClipPoint_Start);
        }
        AirPredictor.startLaunchIntoAir();
        TweakState = kTweak_NotRising;
    } else {
        updateGround();
        setMotionState(MS_Ground);
        setControlState(CS_Cruise);
    }
    updateCollideInfo();
    if (IsResetFree) {
        getScoring()->evReset();
        IsResetFree = 0;
    } else {
        flagEventBoostPowerUp(getScoring()->evReset());
    }
    Handler->clearAborted();
    cBoarderHandler* handler = Handler;
    handler->HandStreamer.clear();
    handler->BoardStreamer.clear();
    endHighlight();
}

int port_finish_time(const cBoarder* rider)
{
    return rider->FinishTime;
}

// Moves the rider's own speed of time towards a value, by a small step at a time.
void cBoarder::updateTimeWarp(float value)
{
    const float kStep = tickStep(0.008446341f);
    if (value + kStep < TimeWarp) {
        value = TimeWarp - kStep;
    } else if (TimeWarp < value - kStep) {
        value = TimeWarp + kStep;
    }
    TimeWarp = value;
}

// Starts or stops the boost: its sound, its flash, and how much it speeds him up by how full the bar is.
void cBoarder::setupBoostWarp(bool first, bool second)
{
    float limit;
    if (first && BoostPowerBar > 0.0f && !noBoost()) { // ONLINE
        if (BoostWarp == 0.0f) {
            cReplay* replay = getRiderReplay();
            if (!replay || !replay->isPlayback()) {
                gpBXAudio->TurboOn(this, second);
            }
            if (second) {
                limit = BoostPowerBar > 0.66599226f ? 0.7499248f :
                    (BoostPowerBar > 0.33362994f ? 0.55031186f : 0.6500709f);
                BoostPulse.RateSlide(limit, 2.1442268f);
                BoostPulseHold.set(1.0f);
            }
        }
        if (BoostPowerBar > 0.66599226f) {
            BoostWarp = 1.0f;
            limit = 0.7499248f;
        } else if (BoostPowerBar > 0.33362994f) {
            BoostWarp = 0.6013535f;
            limit = 0.55031186f;
        } else {
            BoostWarp = 0.2215446f;
            limit = 0.6500709f;
        }
        if (!port_rule_boost(this))
        BoostPowerBar -= tickStep(0.00061265856f);
        if (limit <= BoostPulse.X) {
            if (BoostPulseHold.X == 1.0f) {
                BoostPulseHold.TimeSlide(0.0f, 0.06430332f);
            } else if (BoostPulseHold.X <= 0.0f) {
                BoostPulse.RateSlide(0.0f, 1.5258708f);
            }
        }
    } else {
        cReplay* replay = getRiderReplay();
        if (!replay || !replay->isPlayback()) {
            if (first && second) {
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

// Any of the fifteen grabs of the rider.
int cBoarder::chooseRandomGrab()
{
    tRosterEntry* entry = Entry;
    int* row = kTrickInputs[entry->TrickSet][entry->BoardKind];
    return row[_AIrand() % 15];
}

// One of the first four of the rider's grabs.
int cBoarder::chooseBasicGrab()
{
    tRosterEntry* entry = Entry;
    int* row = kTrickInputs[entry->TrickSet][entry->BoardKind];
    return row[_AIrand() & 3];
}

// Works out the cell of the course's grid that he is in.
void cBoarder::updateGridCell()
{
    // ONLINE: a course needn't have a grid; its cells of 128 m here, which is only looked at for a change
    int column = static_cast<int>(floorf(Position.Vector.X / 12800.0f));
    int row = static_cast<int>(floorf(Position.Vector.Y / 12800.0f));
    GridCell = (row & 0x7FFF) << 16 | (column & 0xFFFF);
}

// Picks the hair's clip by how fast and which way he moves, every 18 ticks.
void cBoarder::updateHairAnim()
{
    if (!HairAnim || ControlState == CS_Void) {
        return;
    }
    if (gApplication.getGame()->AI->Tick % 18 != 0 || !tickFrame60()) {
        return;
    }
    float speed = Speed;
    if (speed < 138.88889f) {
        HairAnim->startIdle();
        return;
    }
    float forward = Velocity * copyYAxis(RiderMatrix);
    if (speed < 833.3333f) {
        if (forward < 0.0f) {
            HairAnim->startBackwardSlow();
        } else {
            HairAnim->startForwardSlow();
        }
        return;
    }
    float side = Velocity * copyXAxis(RiderMatrix);
    float up = Velocity * copyZAxis(RiderMatrix);
    float sideSize = fabsf(side);
    float upSize = fabsf(up);
    if (sideSize < upSize && upSize > 416.66666f) {
        if (up < 0.0f) {
            HairAnim->startFalling();
        } else {
            HairAnim->startRising();
        }
    } else if (upSize < sideSize && sideSize > 416.66666f) {
        if (side < 0.0f) {
            HairAnim->startSideNegative();
        } else {
            HairAnim->startSidePositive();
        }
    } else if (forward < 0.0f) {
        HairAnim->startBackwardFast();
    } else {
        HairAnim->startForwardFast();
    }
}

// The rider's mass: his weight by his collision ability, and more of it while he boosts.
float cBoarder::getMass()
{
    tRosterEntry* entry = Entry;
    float scale = entry->Weight * (entry->Stats[kAbility_Collision] * 2.1457789f * (1.0f / 255.0f) + 0.79599f);
    return BoostWarp * 7.4999957f * scale + scale;
}

// Makes the rider fall, and keeps the hit that did it.
void cBoarder::startWipeout(const tCollideInfo* frame)
{
    tCollideInfo* kept = &Handler->cWipeOutMotion::WipeOut;
    kept->Pos.copyQuad(frame->Pos);
    kept->Direct.copyQuad(frame->Direct);
    kept->Reflect.copyQuad(frame->Reflect);
    kept->Vel = frame->Vel;
    setControlState(CS_Wipeout);
    setMotionState(MS_Wipeout);
    gpBXAudio->SayRiderWipeout(this);
    gpBXAudio->SayPostWipeout(this);
}

// Whether he is past the line and has stood there long enough.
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

// Whether he is past the line and has shown how he took his place.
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

// He crosses the line: stops his time, and shows the finish to his player.
void cBoarder::doFinishEvent()
{
    if (gGameData.Roster.Mode == kGameModePracticeFreeride) {
        return; // ONLINE: they are put back at the start instead
    }
    if (FinishTime < 0) {
        gpBXAudio->CheerFinish(this);
        cGame* current = gApplication.getGame();
        int mode = getMode();
        FinishTime = static_cast<int>(current->AI->EventTimer * 100.0f);
        if ((mode == kGameModePracticeShowoff || mode == kGameModeCircuitShowoff) && FinishTime == 0) {
            getScoring()->ScoreIsZero = 1;
        }
        ASSERT(FinishTime >= 0);
        if (ViewIndex >= 0) {
            cGame* game = gApplication.getGame();
            if (game->LessonMan == 0) {
                cReplay* replay = game->Replay;
                if (!replay || !replay->isPlayback()) {
                    gApplication.getGame()->OverlayMan->showOverlay(kOverlayPopFinish, ViewIndex);
                }
            }
        }
    }
}

// Descriptive name: the part of v along n. Written in place the function drops to 99.3% (an address kept in a
// register);
static inline t4Vector along(const t4Vector& v, const t4Vector& n) { return v * n * n; }

// Descriptive: the speed a predictor expects at the landing. By reference: retail's order of the code after it is that
// of a pointer whose address was taken.
static inline const t4Vector& landVelocity(cAirPredictor* const& predictor) { return predictor->GuessLandVelocity; }

// Descriptive name: makes it no rotation. An inline of the original, inferred: retail makes the zeros and the address again
// after the call, as after an inline function.
static inline tquat& identityRotation(tquat& q)
{
    q.set(1.0f, 0.0f, 0.0f, 0.0f);
    return q;
}

// The turn still needed to come down the way the air predictor expects: its axis (a t4Vector, four floats) and its
// angle, 0 when there is no landing or the turn is more than the ground's steepness allows.
void cBoarder::getAirTurn(float* first, float* second)
{
    ASSERT(MotionState == MS_Air);
    bool usable = AirPredictor.getGuessLandSurface() != 6 && AirPredictor.getGuessLandSurface() != eST_Rock_Surface &&
        AirPredictor.getGuessLandSurface() != eST_Rock_WipeOut;
    if (!usable) {
        *second = 0.0f;
        return;
    }
    {
        cAirPredictor* predictor = &AirPredictor;
        const t4Vector& velocity = landVelocity(predictor);
        t4Vector up = !(predictor->GuessLandNormal + t4Vector(0.0f, 0.0f, predictor->GuessLandNormal.Vector.Z * 0.5f, 0.0f));
        tquat rotation;
        tquat other;
        identityRotation(rotation);
        rotation.prerotateto(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), up);
        t4Vector forward = rotation.xform(t4Vector(0.0f, 1.0f, 0.0f, 0.0f));
        other = rotation;
        t4Vector direction = !(velocity - up * (velocity * up));
        rotation.prerotateto(forward, direction);
        rotation = multiply(Rotation.invert(), rotation);
        rotation.getAngleAxis(*second, *ps2_ptr_cast<t4Vector*>(first));
        if (BoardKind != kBoard_Alpine) {
            float angle;
            t4Vector axis;
            t4Vector back = !(up * (velocity * up) - velocity);
            other.prerotateto(forward, back);
            other = multiply(Rotation.invert(), other);
            other.getAngleAxis(angle, axis);
            if (EA::Math::fAbs(minradian(angle)) < EA::Math::fAbs(minradian(*second))) {
                *second = angle;
                *ps2_ptr_cast<t4Vector*>(first) = axis;
            }
        }
        if (!(up.Vector.Z * 2.0943951f < EA::Math::fAbs(*second))) {
            return;
        }
    }
    *second = 0.0f;
}

// Points picked up on the course; only in the showoff modes.
void cBoarder::flagEventAddPoints(int points)
{
    switch (getMode()) {
    case kGameModePracticeShowoff:
    case kGameModeCircuitShowoff:
        flagEventBoostPowerUp(getScoring()->evAddPoints(points));
        break;
    }
}

// A trick multiplier picked up; only in the showoff modes, off the ground.
void cBoarder::flagEventTrickMultiplier(float value)
{
    if (getMode() == kGameModePracticeShowoff || getMode() == kGameModeCircuitShowoff) {
        if (MotionState == MS_Air || MotionState == MS_Railslide) {
            getScoring()->evCollectMultiplier(value);
        }
    }
    if (Driver == kDriver_Player) {
        gpBXAudio->PlayMultiplierSound(value);
    }
}

// He passes a checkpoint. In a showoff the first rider there adds its seconds to the clock.
void cBoarder::flagEventPathCheckpoint(int amount)
{
    if (getMode() == kGameModePracticeShowoff || getMode() == kGameModeCircuitShowoff) {
        return; // ONLINE: riders of other machines count as well, so the event says who was first (flagEventCheckpointTime)
    } else if (getMode() == kGameModePracticeRace || getMode() == kGameModeCircuitRace) {
        int points = getLead();
        getScoring()->evCheckpoint(0, points);
    }
}

void cBoarder::flagEventCheckpointTime(int amount)
{
    if (FinishTime >= 0) {
        debug_printf("Check Point past finish\n");
        return;
    }
    float value = amount;
    getScoring()->evCheckpoint(1, value);
    gApplication.getGame()->AI->EventTimer += value;
}

// Seconds picked up on the course; only in the showoff modes.
void cBoarder::flagEventTimeBonus(float value)
{
    if (getMode() == kGameModePracticeShowoff || getMode() == kGameModeCircuitShowoff) {
        getScoring()->addTimeBonus(value);
        gApplication.getGame()->AI->EventTimer += value;
    }
    gpBXAudio->PlayTimeBonusSound(value);
}

// Boosts the rider for at least this long.
void cBoarder::extendSpeedBoost(float value)
{
    SpeedBoostSec = value < SpeedBoostSec ? SpeedBoostSec : value;
}

// The same for the boost that a trick gives.
void cBoarder::extendTrickBoost(float value)
{
    TrickBoostSec = value < TrickBoostSec ? TrickBoostSec : value;
    HasTrickBoost = 1;
}

// Adds to the boost bar, only in the showoff modes.
void cBoarder::addShowoffBoost(float value)
{
    if (getMode() == kGameModePracticeShowoff || getMode() == kGameModeCircuitShowoff) {
        flagEventBoostPowerUp(value);
    }
}

// Counts a fall, and says whether the mode is the knockdown one.
void cBoarder::recordWipeout()
{
    if (getMode() == kGameModePracticeKnockdown && FinishTime >= 0) {
        return; // ONLINE: the results are up by then, and others may still be riding
    }
    getScoring()->evWipeout(getMode() == kGameModePracticeKnockdown);
}

// Counts another rider knocked down, in the knockdown mode.
void cBoarder::awardKnockdown(const cBoarder* of)
{
    if (getMode() == kGameModePracticeKnockdown && FinishTime < 0 && of->FinishTime < 0) { // ONLINE: as recordWipeout
        getScoring()->evFrag();
    }
}

float cBoarder::getStartGateKneeOffset()
{
    return 71.0f / (Entry->Scale / cRace::Now->Rules.Size) - 80.0f; // ONLINE: it is taken times their size again
}

float cBoarder::getStartGateHorizOffset()
{
    return Entry->Scale * 90.0f - 90.0f;
}

float cBoarder::getTotalPathDistance()
{
    return TotalPathDistance;
}

// The rider's time in hundredths of a second: his finish, or the clock now.
int cBoarder::getRaceTime()
{
    int value = FinishTime;
    if (value < 0) {
        value = EA::Math::floatToInt(gApplication.getGame()->AI->EventTimer * 100.0f);
    }
    return value > -1 ? value : 0;
}

// How far, in time, the leader is ahead of the next rider, or this rider behind the leader.
int cBoarder::getLead()
{
    int count = gApplication.getGame()->AI->NumberOfRidersAllocated;
    for (int i = 0; i < count; i++) {
        cBoarder* other = gApplication.getGame()->getRider(i);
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
            int own = getRaceTime();
            return static_cast<int>(rate * (otherRemaining - remaining)) + own - other->getRaceTime();
        }
    }
    return 0;
}

// His finish time, or what it will be if he goes on as he has.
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

void cBoarder::setControlState(int arg)
{
    Handler->_setControlState(arg);
}

void cBoarder::setMotionState(int arg)
{
    Handler->_setMotionState(arg);
}

void cBoarderHandler::update()
{
    // Retail calls the rider's own update directly, not through the vtable.
    cBoarder::update();
}

cBoarderHandler::~cBoarderHandler()
{
}

struct tAIUnknownMotion {
    /* 0x00 */ t4Vector Position;
    /* 0x10 */ t4Vector Velocity;
};

// Whether a rider can land on a surface type.
bool cBoarder::isLandableSurface(int type)
{
    return type != 6 && type != eST_Rock_Surface && type != eST_Rock_WipeOut;
}

// A value between two, by an ability of 0 to 255.
float cBoarder::mixByte(float from, float to, unsigned char amount)
{
    return from + amount * (to - from) * (1.0f / 255.0f);
}

// Empty.
void cBoarder::func_0010DB80()
{
}

void cBoarder::clearHighlights()
{
}

void cBoarder::endHighlight()
{
}

void cBoarder::setTrickScore(float)
{
}

void cBoarder::beginHighlight()
{
}

// The direction of a vector with half as much again of its height. Nothing calls it.
t4Vector cBoarder::getRaisedDirection(const t4Vector& vector)
{
    return !(vector + t4Vector(0.0f, 0.0f, vector.Vector.Z * 0.5f, 0.0f));
}

int cBoarder::getViewIndex()
{
    return ViewIndex;
}

void cBoarder::setViewIndex(int value)
{
    ViewIndex = value;
}

float cBoarder::getSkill()
{
    return 1.0f;
}

int cBoarder::getControlState()
{
    return ControlState;
}

int cBoarder::getMotionState()
{
    return MotionState;
}

int cBoarder::getBoardNumber()
{
    return BoardKind;
}

int cBoarder::getDriver()
{
    return Driver;
}

void cBoarder::getControlCmd(tControlCmd*)
{
}

void cBoarder::clearPrevGridCell()
{
    PrevGridCell = -1;
}

void cBoarder::savePrevGridCell()
{
    PrevGridCell = GridCell;
}

bool cBoarder::hasChangedGridCell()
{
    return PrevGridCell != GridCell;
}

int cBoarder::getFinishTime()
{
    return FinishTime;
}

bool cBoarder::isPastFinishLine()
{
    return FinishTime >= 0;
}

void cBoarder::clearFinishTime()
{
    FinishTime = 0;
}

cSequenceUpdate* cRiderAnimUsual::getTurnUpdate2()
{
    return 0;
}

cSequenceUpdate* cRiderAnimUsual::getTurnUpdate()
{
    return &UpdateTurn;
}

cSequenceUpdate* cRiderAnimAlpine::getTurnUpdate2()
{
    return &UpdateTurn2;
}

cSequenceUpdate* cRiderAnimAlpine::getTurnUpdate()
{
    return &UpdateTurn;
}

// The body's player (made as one of its two derived classes by initAnimation). All the rest of it is made of the
// constructors of its base and members.
cRiderAnim::cRiderAnim() {}

// Drops every sequence.
void cAnimPlayer::reset()
{
    List.ring()->removeAll();
    CurrentAnimID = kAID_None;
    FrameRateFactor = 1.0f;
    GraftingMask = ALL_JOINTS;
    IsFlipped = kFalse;
    HeadingOffset = 0.0f;
}

// Sets the value at once: it goes nowhere.
void tBoarderValue::setValue(float value)
{
    Y = 0.0f;
    Z = value;
    X = value;
}

} // namespace ssx::online::ssx1::ride
