// Copied from SSX (2000)'s decomp (path/basepath.cpp): changed only to run in SSX Online (// ONLINE:); without the lists of events in a range.
#include <algorithm>

#include "common.h"
#include "path/pathsys.h"
#include "math/eamath.h"

namespace ssx::online::ssx1::game {

// In this game the file holds cPath and both classes derived from it; SSX Tricky has cAIPath in path/aipath and
// cEventPath in a third file. There is no static initialiser and no populateNode or populateEvent: the nodes and
// events stay in the loaded data.

// Copies a vector out of path data (SSX 3's name; a real function in Tricky's path/pathsys, in line here). The three
// floats go through plain float pointers: with t3Vector's members on either side the compiler keeps the loads and
// stores in another order.
inline void pathREAD_t3Vector(t3Vector* dest, const char* src)
{
    const float* f = ps2_ptr_cast<const float*>(src);
    float* d = ps2_ptr_cast<float*>(dest);
    d[0] = f[0];
    d[1] = f[1];
    d[2] = f[2];
}

// The data starts with the counts, the start point and bounds; the nodes and the events follow.
int cPath::initPath(char* data)
{
    char* start = data;
    // No instruction is left of this assertion, but without it the arguments stay in $a0 and $a1.
    int value;
    value = *ps2_ptr_cast<int*>(data);
    data += 4;
    NumNodes = value;
    value = *ps2_ptr_cast<int*>(data);
    data += 4;
    int nodeBytes = NumNodes * sizeof(tPathNode);
    int eventBytes = value * sizeof(tPathEventNode);
    NumEvents = value;
    pathREAD_t3Vector(&Start, data);
    data += sizeof(t3Vector);
    pathREAD_t3Vector(&MinBound, data);
    data += sizeof(t3Vector);
    pathREAD_t3Vector(&MaxBound, data);
    data += sizeof(t3Vector);
    Nodes = ps2_ptr_cast<tPathNode*>(data);
    data += nodeBytes;
    Events = ps2_ptr_cast<tPathEventNode*>(data);
    data += eventBytes;
    return data - start;
}

// SSX 3's intersectPath, always measured in x and y only.
float cPath::intersectPath(const t4vect& position, t4vect* nearest, float* distance)
{
    t4Vector cur(Start, 1.0f);
    float bestDistSq = 1e37f;
    float param = 0.0f;
    float distSq = 0.0f;
    float total = 0.0f;
    for (int i = 0; i < NumNodes; i++) {
        t4Vector dir(Nodes[i].Dir, 0.0f);
        float len = Nodes[i].Len;
        t4Vector diff = static_cast<const t4Vector&>(position) - cur;
        float along = diff.Vector.X * dir.Vector.X + diff.Vector.Y * dir.Vector.Y;
        float t = bracket(0.0f, along, len);
        t4Vector point = cur + t * dir;
        diff = static_cast<const t4Vector&>(position) - point;
        float sq = diff.Vector.X * diff.Vector.X + diff.Vector.Y * diff.Vector.Y;
        if (sq < bestDistSq) {
            bestDistSq = sq;
            distSq = sq;
            param = total + t;
            *nearest = point;
        }
        total += len;
        cur += len * dir;
    }
    *distance = EA::Math::fSqrt(distSq);
    return param;
}

// As intersectPath, but resumes from the last result when it holds a segment, and stores the segment the nearest
// point is on back into it. A resumed search stops at the first segment whose nearest point is inside it, or once
// it is more than 3000 units past where it started.
float cPath::intersectPath(const t4vect& position, t4vect* nearest, float* distance, tPathIntersectInfo* last)
{
    float bestDistSq = 1e37f;
    float param = 0.0f;
    float distSq = 0.0f;
    bool resume = last->NodeID >= 0;
    t4Vector cur;
    float total;
    float limit;
    int i;
    if (resume) {
        total = last->Param;
        i = last->NodeID;
        cur = last->Pos;
        limit = total + 3000.0f;
    } else {
        i = 0;
        total = 0.0f;
        limit = 1e37f;
        cur = t4Vector(Start, 1.0f);
    }
    for (; i < NumNodes; i++) {
        t4Vector dir(Nodes[i].Dir, 0.0f);
        float len = Nodes[i].Len;
        t4Vector diff = static_cast<const t4Vector&>(position) - cur;
        float along = diff.Vector.X * dir.Vector.X + diff.Vector.Y * dir.Vector.Y;
        float t = bracket(0.0f, along, len);
        t4Vector point = cur + t * dir;
        diff = static_cast<const t4Vector&>(position) - point;
        float sq = diff.Vector.X * diff.Vector.X + diff.Vector.Y * diff.Vector.Y;
        if (sq < bestDistSq) {
            bestDistSq = sq;
            distSq = sq;
            param = total + t;
            *nearest = point;
            last->Pos = cur;
            last->Param = total;
            last->NodeID = i;
            if (resume && t == along) {
                break;
            }
        }
        if (total > limit) {
            break;
        }
        total += len;
        cur += len * dir;
    }
    *distance = EA::Math::fSqrt(distSq);
    return param;
}

// The direction of the segment that holds the distance (SSX 3's getPathHeading).
t4Vector cPath::getPathHeading(float distance)
{
    for (int i = 0;; i++) {
        tPathNode* node = &Nodes[i];
        if (i == NumNodes - 1 || distance <= node->Len) {
            return t4Vector(node->Dir, 0.0f);
        }
        distance -= node->Len;
    }
}

// The first event of a type with an argument, or 0.
tPathEventNode* cPath::findEvent(int type, int arg)
{
    tPathEventNode* event = Events;
    for (int i = 0; i < NumEvents; i++, event++) {
        if (event->Type == type && event->Arg == arg) {
            return event;
        }
    }
    return 0;
}

// The first event of a type, or 0.
tPathEventNode* cPath::findEvent(int type)
{
    tPathEventNode* event = Events;
    for (int i = 0; i < NumEvents; i++, event++) {
        if (event->Type == type) {
            return event;
        }
    }
    return 0;
}

// How far a position is outside the path's bounds, seen from above; 0 inside them. Tricky's measures z as well.
float cPath::getProximity(const t4vect& position) const
{
    float dx = 0.0f;
    float dy = 0.0f;
    if (position.Vector.X < MinBound.Vector.X) {
        dx = MinBound.Vector.X - position.Vector.X;
    } else if (position.Vector.X > MaxBound.Vector.X) {
        dx = position.Vector.X - MaxBound.Vector.X;
    }
    if (position.Vector.Y < MinBound.Vector.Y) {
        dy = MinBound.Vector.Y - position.Vector.Y;
    } else if (position.Vector.Y > MaxBound.Vector.Y) {
        dy = position.Vector.Y - MaxBound.Vector.Y;
    }
    // ONLINE: SSX 3's peaks lie on top of each other, so what is far above or below isn't near. None of the game's own courses is.
    const float dz = std::max(MinBound.Vector.Z - position.Vector.Z, position.Vector.Z - MaxBound.Vector.Z);
    if (dz > 10000.0f) {
        dy = std::max(dy, dz);
    }
    if (dx > dy) {
        return dx;
    }
    return dy;
}

// The position at a distance along the path. Past the end it is the end, and onPath is cleared.
t4Vector cPath::getPathPos(float distance, bool* onPath) const
{
    t4Vector pos(Start, 1.0f);
    if (onPath) {
        *onPath = true;
    }
    for (int i = 0;; i++) {
        const tPathNode* node = &Nodes[i];
        if (i == NumNodes) {
            if (onPath) {
                *onPath = false;
            }
            return pos;
        }
        float len = node->Len;
        if (distance < len) {
            return pos + distance * t4Vector(node->Dir, 0.0f);
        }
        distance -= len;
        pos += len * t4Vector(node->Dir, 0.0f);
    }
}

float cPath::getLength() const
{
    float len = 0.0f;
    for (int i = 0; i < NumNodes; i++) {
        len += Nodes[i].Len;
    }
    return len;
}

// The events getEventsInRange() found (SSX Tricky's D_00337EF0). ONLINE: each thread's own.
enum { MAX_EVENTS_IN_RANGE = 50 };
static thread_local tPathEventNode* gEventsInRange[MAX_EVENTS_IN_RANGE];

// The path's events between l and h, from index on in the list that all calls share.
int cPath::getEventsInRange(float l, float h, tPathEventNode*** list, int* typeMask, int index)
{
    *list = gEventsInRange; // ONLINE: also when there is nothing
    if (h < l) {
        return 0;
    }
    int n = 0;
    for (int i = 0; i < NumEvents; i++) {
        if (h < Events[i].ParamStart || Events[i].ParamEnd < l) {
            continue;
        }
        if (index + n >= MAX_EVENTS_IN_RANGE) { // ONLINE
            break;
        }
        if (l < Events[i].ParamStart || h < Events[i].ParamEnd) {
            *typeMask |= 1 << Events[i].Type;
        }
        gEventsInRange[index + n++] = &Events[i];
    }
    return n;
}

int cEventPath::getEventsInRange(float l, float h, tPathEventNode*** list, int* typeMask, int index)
{
    return cPath::getEventsInRange(BaseDistanceLeft - l, BaseDistanceLeft - h, list, typeMask, index);
}

// Whether a fork touches the range l to h.
bool cPath::isForkInPath(float l, float h)
{
    for (int i = 0; i < NumEvents; i++) {
        if (!(h < Events[i].ParamStart) && !(Events[i].ParamEnd < l)) {
            if (Events[i].Type == PE_Fork) {
                return true;
            }
        }
    }
    return false;
}

// Whether the path's bounds and the box overlap, seen from above.
bool cPath::isPathInBox(const t3Vector& boxMin, const t3Vector& boxMax) const
{
    if (boxMax.Vector.X < MinBound.Vector.X) {
        return false;
    }
    if (boxMax.Vector.Y < MinBound.Vector.Y) {
        return false;
    }
    if (boxMin.Vector.X > MaxBound.Vector.X) {
        return false;
    }
    if (boxMin.Vector.Y > MaxBound.Vector.Y) {
        return false;
    }
    return true;
}

// A negative distance stands for that end of the path.
bool cEventPath::isForkInPath(float l, float h)
{
    float low;
    float high;
    if (l < 0.0f) {
        low = 0.0f;
    } else {
        low = BaseDistanceLeft - l;
    }
    if (h < 0.0f) {
        high = getLength();
    } else {
        high = BaseDistanceLeft - h;
    }
    return cPath::isForkInPath(low, high);
}

// The data has the distance left at the path's start in front of the path; returns the bytes used.
int cEventPath::initPath(char* data)
{
    char* start = data;
    memcpy(&BaseDistanceLeft, data, 4);
    data += 4;
    data += cPath::initPath(data);
    return data - start;
}

// The data has the attributes in front of the path; returns the bytes used.
int cAIPath::initPath(char* data)
{
    char* start = data;
    int value;
    memcpy(&value, data, 4);
    data += 4;
    PathAttributes = value;
    data += cPath::initPath(data);
    return data - start;
}

// Where a rider who falls at dist is put back: past a jump that covers dist, or out of a reset zone around it, at the
// zone's end when its argument is 0 and at its start otherwise.
t4Vector cAIPath::getResetPos(float& dist) const
{
    for (int i = 0; i < NumEvents; i++) {
        if (dist < Events[i].ParamStart || Events[i].ParamEnd < dist) {
            continue;
        }
        if (Events[i].Type == PE_Jump) {
            dist = Events[i].ParamEnd < dist ? dist : Events[i].ParamEnd;
        } else if (Events[i].Type == PE_ResetZone) {
            if (Events[i].Arg == 0) {
                dist = Events[i].ParamEnd < dist ? dist : Events[i].ParamEnd;
            } else {
                dist = dist < Events[i].ParamStart ? dist : Events[i].ParamStart;
            }
        }
    }
    return getPathPos(dist, 0);
}

// Whether a fallen rider may be put back at dist: not in a reset zone whose argument is 0x45.
bool cAIPath::canResetAt(float dist)
{
    for (int i = 0; i < NumEvents; i++) {
        if (dist < Events[i].ParamStart || Events[i].ParamEnd < dist) {
            continue;
        }
        if (Events[i].Type == PE_ResetZone && Events[i].Arg == 0x45) {
            return false;
        }
    }
    return true;
}

float cEventPath::getBaseDistanceLeft() const
{
    return BaseDistanceLeft;
}

int cPath::getNumEvents() const
{
    return NumEvents;
}

tPathEventNode* cPath::getAllEvents()
{
    return Events;
}

t4Vector cPath::getStart() const
{
    return t4Vector(Start, 1.0f);
}

} // namespace ssx::online::ssx1::game
