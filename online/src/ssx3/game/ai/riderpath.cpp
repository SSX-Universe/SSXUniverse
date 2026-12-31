// Copied from SSX 3 (the decomp's src/ai/riderpath.cpp).
#include "common.h"
#include "ai/rider.h"
#include "path/pathsys.h"
#include "outside.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

// How often (in AI ticks) a rider that has strayed from its path looks for a closer one (PSP name).
inline int kPathStraySearchDelay() { return 60; }

// How far ahead of the rider on its path the aim point is (PSP name).
static const float kPathAheadDist = 796.0f;

// Puts the rider on its default startpoint (when place is set) and finds where it is on the track and AI paths.
void cRider::initPath(bool place)
{
    tPathStartpoint* start = SSXApp->Paths->getStartpoint(kPATH_START_Default, AIIndex);
    if (place) {
        t4Vector dir(start->Dir, 0.0f);
        t4Vector pos(start->Pos, 1.0f);
        pos += dir * getStartGateHorizOffset();
        putAt(pos, dir, 0.0f, kAID_CruiseFwd);
    }
    AIPathIntersect->NodeID = -1;
    TrackPathIntersect->NodeID = -1;
    TrackPath = start->InitTrackPath;
    AIPath = start->InitAIPath;
    t4Vector point(0.0f, 0.0f, 0.0f, 1.0f);
    float dist;
    float param = TrackPath->intersectPath(Orientation.P, point, dist, *TrackPathIntersect, true);
    float base = TrackPath->BaseDistanceLeft;
    if (base < param) {
        param = 0.0f;
    }
    MinDistanceLeft = base - param;
    DistanceLeft = MinDistanceLeft;
    param = AIPath->intersectPath(Orientation.P, PathPos, PathDistXY, *AIPathIntersect, true);
    PrevPathParam = PathParam = param;
    IntersectPos = AIPath->getPathPos(param + kPathAheadDist, 0);
}

// Follows the track path: switches paths when the rider strays, nears the end or passes a fork, then flags the
// path events the rider has entered and the ones it has left.
void cRider::updateTrackPath()
{
    static tPathEventNode pathEventsPrev[12];
    float pathDistXY;
    float pathParam;
    t4Vector pathPos;
    int e;
    int p;

    MEM_copy(pathEventsPrev, PathEventsCur, NumPathEventsCur * sizeof(tPathEventNode));
    int numPathEventsPrev = NumPathEventsCur;
    checkTrackPathEvents(pathDistXY, pathParam, pathPos);
    if (MinDistanceLeft > 0.0f) {
        cTrackPath* lastPath = TrackPath;
        if (pathDistXY > 500.0f && tickFrame60() && SSXApp->getGame()->getAI()->getAITick() % kPathStraySearchDelay() == 0) {
            checkTrackPathSwitch(false);
        } else if (TrackPath->getLength() - 200.0f < pathParam) {
            checkTrackPathSwitch(true);
        } else if (TrackPath->isForkInPath(MinDistanceLeft, DistanceLeft)) {
            checkTrackPathSwitch(false);
        }
        if (TrackPath != lastPath) {
            TrackPathIntersect->NodeID = -1;
            checkTrackPathEvents(pathDistXY, pathParam, pathPos);
        }
    }
    for (e = 0; e < NumPathEventsCur; e++) {
        for (p = 0; p < numPathEventsPrev; p++) {
            if (PathEventsCur[e].Type == pathEventsPrev[p].Type && PathEventsCur[e].Arg == pathEventsPrev[p].Arg) {
                pathEventsPrev[p].Type = PE_Null;
                break;
            }
        }
        flagEventPathEvent(&PathEventsCur[e], p < numPathEventsPrev, true);
    }
    for (e = 0; e < numPathEventsPrev; e++) {
        if (pathEventsPrev[e].Type != 0) {
            flagEventPathEvent(&pathEventsPrev[e], true, false);
        }
    }
}

float cRider::calculateAheadDist(bool unknown)
{
    return !unknown ? 200.0f : 796.0f;
}

void cRider::setAimTarget(bool unknown)
{
    AimTargetPos = IntersectPos;
}

bool cRider::isPipeJump()
{
    return false;
}

// Follows the AI path: finds the rider on it, aims at a point further along, switches paths when the rider
// strays, nears the end or passes a fork, and works out the heading to the aim point.
void cRider::updateAIPath()
{
    PrevPathParam = PathParam;
    bool Use2D = !isPipeJump();
    if (Use2D) {
        PathParam = AIPath->intersectPath(Orientation.P, PathPos, PathDistXY, *AIPathIntersect, Use2D);
    } else {
        PathParam = AIPath->intersectPath(Orientation.P, PathPos, PathDistXY, false);
    }
    IntersectPos = AIPath->getPathPos(PathParam + calculateAheadDist(Use2D), 0);
    setAimTarget(Use2D);
    if (MinDistanceLeft > 0.0f) {
        if (PathDistXY > 500.0f && tickFrame60() && SSXApp->getGame()->getAI()->getAITick() % kPathStraySearchDelay() == 0) {
            checkAIPathSwitch(false);
        } else if (AIPath->getLength() - 200.0f < PathParam) {
            checkAIPathSwitch(true);
        } else if (AIPath->isForkInPath(PrevPathParam, PathParam)) {
            checkAIPathSwitch(false);
        }
    }
    PathHeading = EA::Math::fATan2(IntersectPos.y - PathPos.y, IntersectPos.x - PathPos.x);
}

// Picks the track path nearest to where the rider is heading (any but the current one when mustSwitch is set).
void cRider::checkTrackPathSwitch(bool mustSwitch)
{
    cTrackPath* pathOpt[3];
    t4Vector aPos;
    float aDist;
    float bScore = 1e37f;
    cTrackPath* bPath = TrackPath;
    t4Vector futurePos;
    float speed = ~Velocity;
    if (speed == 0.0f) {
        futurePos = Orientation.P;
    } else {
        futurePos = Orientation.P + (calculateAheadDist(true) / speed) * Velocity;
    }
    int numOpt = SSXApp->Paths->getNearTrackPaths(futurePos, pathOpt, 3);
    for (int i = 0; i < numOpt; i++) {
        if (!mustSwitch || pathOpt[i] != TrackPath) {
            float aParam = pathOpt[i]->intersectPath(futurePos, aPos, aDist, true);
            if (pathOpt[i] == TrackPath) {
                float curParam = TrackPath->BaseDistanceLeft - DistanceLeft;
                if (EA::Math::fAbs(curParam - aParam) > kPathAheadDist * 2.0f) {
                    TrackPathIntersect->NodeID = -1;
                }
            }
            t4Vector del = futurePos - pathOpt[i]->getPathPos(aParam + kPathAheadDist, 0);
            t4Vector curDel = Orientation.P - aPos;
            float aScore = curDel * curDel + del * del;
            if (aScore < bScore) {
                bPath = pathOpt[i];
                bScore = aScore;
            }
        }
    }
    TrackPath = bPath;
}

// Picks a better AI path near where the rider is heading: the one a computer rider scores highest, or the
// nearest for anyone else (any but the current one when mustSwitch is set).
void cRider::checkAIPathSwitch(bool mustSwitch)
{
    cAIPath* pathOpt[6];
    t4Vector aPos;
    float aDist;
    float bScore = 1e37f;
    cAIPath* bPath = 0;
    float bAIScore = -1.0f;
    t4Vector futurePos;
    float speed = ~Velocity;
    if (speed == 0.0f) {
        futurePos = Orientation.P;
    } else {
        futurePos = Orientation.P + (kPathAheadDist / speed) * Velocity;
    }
    int numOpt = SSXApp->Paths->getNearAIPaths(futurePos, pathOpt, 6, false);
    for (int i = 0; i < numOpt; i++) {
        if (pathOpt[i] != AIPath || !mustSwitch) {
            float aParam = pathOpt[i]->intersectPath(futurePos, aPos, aDist, true);
            float aLen = pathOpt[i]->getLength();
            if (!(aLen - 200.0f < aParam)) {
                t4Vector del = futurePos - pathOpt[i]->getPathPos(aParam + kPathAheadDist, 0);
                t4Vector curDel = Orientation.P - aPos;
                float aScore = curDel * curDel + del * del;
                if (isComputer() == true) {
                    aScore = scorePath(pathOpt[i]);
                    if (bAIScore < aScore) {
                        bPath = pathOpt[i];
                        bAIScore = aScore;
                        if (bPath == AIPath) {
                            bPath = 0;
                        }
                    }
                } else if (aScore < bScore) {
                    bPath = pathOpt[i];
                    bScore = aScore;
                    if (bPath == AIPath) {
                        bPath = 0;
                    }
                }
            }
        }
    }
    if (bPath) {
        AIPath = bPath;
        AIPathIntersect->NodeID = -1;
        PathParam = AIPath->intersectPath(Orientation.P, PathPos, PathDistXY, *AIPathIntersect, true);
        IntersectPos = AIPath->getPathPos(PathParam + kPathAheadDist, 0);
        PrevPathParam = PathParam;
    }
}

// Moves the rider onto the nearest reset path and puts its path position and aim point at reset positions.
void cRider::switchToResetPath()
{
    cAIPath* pathOpt[6];
    t4Vector aPos;
    float aDist;
    float bScore = 1e37f;
    cAIPath* bPath = 0;
    int numOpt = SSXApp->Paths->getNearResetPaths(Orientation.P, pathOpt, 6);
    for (int i = 0; i < numOpt; i++) {
        float aParam = pathOpt[i]->intersectPath(Orientation.P, aPos, aDist, true);
        float aLen = pathOpt[i]->getLength();
        if (isHuman() || !(aLen - 200.0f < aParam)) {
            float ResetParam = aParam + kPathAheadDist;
            t4Vector del = Orientation.P - pathOpt[i]->getResetPos(ResetParam);
            t4Vector curDel = Orientation.P - aPos;
            float aScore = curDel * curDel + del * del;
            if (aScore < bScore) {
                bPath = pathOpt[i];
                bScore = aScore;
                if (bPath == AIPath) {
                    bPath = 0;
                }
            }
        }
    }
    if (AIPath) {
        if (bPath) {
            AIPath = bPath;
        }
        AIPathIntersect->NodeID = -1;
        PathParam = AIPath->intersectPath(Orientation.P, PathPos, PathDistXY, *AIPathIntersect, true);
        PathPos = AIPath->getResetPos(PathParam);
        float ResetParam = PathParam + kPathAheadDist;
        IntersectPos = AIPath->getResetPos(ResetParam);
        PrevPathParam = PathParam;
    }
}

// ONLINE: a place on the way down, as how far it is from the finish.
static float leftFrom(const cPathSys& paths, const t4Vector& place)
{
    float least = 1e37f;
    float left = 0.0f;
    for (int i = 0; i < paths.NumTrackPaths; i++) {
        t4Vector on;
        float away;
        const float along = paths.TrackPaths[i].intersectPath(place, on, away, true);
        const t4Vector to = place - on;
        if (to * to < least) {
            least = to * to;
            left = paths.TrackPaths[i].BaseDistanceLeft - along;
        }
    }
    return left;
}

// ONLINE: after switchToResetPath, for whom the game puts back by itself. If it only just had, they are put further down than
// that time, along the reset paths: a little, so that nobody gets down faster by it than by riding.
void cRider::putFurtherOn()
{
    const float kSoonSec = 5.0f;
    const float kFurther = 1000.0f;
    const float kStep = 100.0f;
    const float kNearFinish = 2000.0f;
    const int kMostSteps = 1000;
    const cPathSys& paths = *SSXApp->Paths;
    float left = leftFrom(paths, PathPos);
    if (SincePutBackSec < kSoonSec && AIPath) {
        const float goal = ps2_min(left, PutBackLeft) - kFurther;
        cAIPath* path = AIPath;
        float param = PathParam;
        // Not where whoever is put back is put elsewhere: those have nothing to stand on.
        const auto fits = [&] {
            for (int i = 0; i < path->NumEvents; i++) {
                const tPathEventNode& event = path->Events[i];
                const bool moves = event.Type == PE_Jump || event.Type == PE_ResetZoneStart || event.Type == PE_ResetZoneEnd;
                if (moves && !(param < event.ParamStart) && !(event.ParamEnd < param)) {
                    return false;
                }
            }
            return true;
        };
        for (int step = 0; step < kMostSteps && goal > kNearFinish; step++) {
            param += kStep;
            if (param >= path->getLength()) {
                // On to the nearest one that goes on from there.
                const t4Vector end = path->getPathPos(path->getLength(), 0);
                cAIPath* next = 0;
                float least = 1e37f;
                for (int i = 0; i < paths.NumAIPaths; i++) {
                    cAIPath& other = paths.AIPaths[i];
                    t4Vector on;
                    float away;
                    if (&other == path || !other.IsResetPath) {
                        continue;
                    }
                    const float along = other.intersectPath(end, on, away, true);
                    const t4Vector to = end - on;
                    if (to * to < least && along + kFurther < other.getLength()) {
                        least = to * to;
                        next = &other;
                        param = along;
                    }
                }
                if (!next) {
                    break;
                }
                path = next;
            }
            const t4Vector place = path->getPathPos(param, 0);
            const float there = leftFrom(paths, place);
            if (there <= goal && fits()) {
                AIPath = path;
                AIPathIntersect->NodeID = -1;
                PathParam = param;
                PathPos = place;
                float ahead = param + kPathAheadDist;
                IntersectPos = AIPath->getResetPos(ahead);
                PrevPathParam = PathParam;
                left = there;
                break;
            }
        }
    }
    PutBackLeft = left;
    SincePutBackSec = 0.0f;
}

void cRider::checkTrackPathEvents(float& dist, float& param, t4Vector& point)
{
    int i;
    tPathCheckpoint* checkpoint;
    cPathSys* paths;

    param = TrackPath->intersectPath(Orientation.P, point, dist, *TrackPathIntersect, true);
    DistanceLeft = TrackPath->BaseDistanceLeft - param;
    if (DistanceLeft < MinDistanceLeft) {
        // Flag each checkpoint passed since the last check; the list ends at a zero distance.
        paths = SSXApp->Paths;
        for (i = 0; i < 6; i++) {
            checkpoint = &paths->CheckpointList[i];
            if (checkpoint->DistanceLeft == 0.0f || checkpoint->DistanceLeft < DistanceLeft) {
                break;
            }
            if (checkpoint->DistanceLeft < MinDistanceLeft) {
                flagEventPathCheckpoint(checkpoint);
            }
        }
        NumPathEventsCur = TrackPath->getEventsInRange(MinDistanceLeft, DistanceLeft, PathEventsCur, 12);
        MinDistanceLeft = DistanceLeft;
    } else {
        NumPathEventsCur = TrackPath->getEventsInRange(MinDistanceLeft, MinDistanceLeft, PathEventsCur, 12);
    }
}

float cRider::getDistanceLeft() const
{
    return DistanceLeft;
}

float cRider::getTotalPathDistance() const
{
    return TotalPathDistance;
}

} // namespace ssx::online::ssx3::game
