// Copied from SSX Tricky's decomp (path/basepath.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "path/pathsys.h"
#include "math/eamath.h"

namespace ssx::online::tricky::game {
// Descriptive names: the events that getEventsInRange found, and how many there is room for.
enum { MAX_EVENTS_IN_RANGE = 50 };
extern tPathEventNode* gEventsInRange[MAX_EVENTS_IN_RANGE];
extern int kEventTypeToUID[PE_Num]; // the ID of each event type in the path data (SSX 3's kEventTypeToUID)

// The data starts with a list of extra blocks (type, size, contents), then the counts, the start point and
// bounds, and the nodes and events.
int cPath::initPath(char* data)
{
    char* start = data;
    populateDataWithDefaults();
    int numBlocks;
    pathREAD_tInt32(&numBlocks, data);
    data += sizeof(int);
    for (int i = 0; i < numBlocks; i++) {
        int type;
        int size;
        pathREAD_tInt32(&type, data);
        data += sizeof(int);
        pathREAD_tInt32(&size, data);
        data += sizeof(int);
        populateData(data, type, size);
        data += size;
    }
    int count;
    pathREAD_tInt32(&count, data);
    data += sizeof(int);
    NumNodes = count;
    pathREAD_tInt32(&count, data);
    data += sizeof(int);
    NumEvents = count;
    pathREAD_t3Vector(&Start, data);
    data += sizeof(t3Vector);
    pathREAD_t3Vector(&MinBound, data);
    data += sizeof(t3Vector);
    pathREAD_t3Vector(&MaxBound, data);
    data += sizeof(t3Vector);
    Nodes = ps2_ptr_cast<tPathNode*>(data);
    for (int i = 0; i < NumNodes; i++) {
        populateNode(data, &Nodes[i]);
        data += sizeof(tPathNode);
    }
    Events = ps2_ptr_cast<tPathEventNode*>(data);
    for (int i = 0; i < NumEvents; i++) {
        populateEvent(data, &Events[i]);
        data += sizeof(tPathEventNode);
    }
    return data - start;
}

void cPath::populateNode(char* data, tPathNode* node)
{
    pathREAD_t3Vector(&node->Dir, data);
    pathREAD_float(&node->Len, data + sizeof(t3Vector));
}

// Reads an event: its type's ID, argument, and the stretch of the path it covers.
void cPath::populateEvent(char* data, tPathEventNode* node)
{
    int uid;
    pathREAD_tInt32(&uid, data);
    data += sizeof(int);
    node->Type = PE_Null;
    for (int i = 0; i < PE_Num; i++) {
        if (kEventTypeToUID[i] == uid) {
            node->Type = static_cast<tPathEventType>(i);
            break;
        }
    }
    pathREAD_tInt32(&node->Arg, data);
    data += sizeof(int);
    pathREAD_float(&node->ParamStart, data);
    data += sizeof(float);
    pathREAD_float(&node->ParamEnd, data);
}

// SSX 3's intersectPath, always measured in x and y only.
float cPath::intersectPath(const t4vect& position, t4vect* nearest, float* distance)
{
    t4Vector cur(Start, 1.0f);
    float bestDistSq = 1e37f; // more than any distance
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
// it is more than 30 m past where it started.
float cPath::intersectPath(const t4vect& position, t4vect* nearest, float* distance, tPathIntersectInfo* last)
{
    float bestDistSq = 1e37f; // more than any distance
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
        cur = static_cast<const t4Vector&>(last->Pos);
        limit = total + 3000.0f; // 30 m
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

float cPath::getProximity(const t4vect& position) const
{
    float dx = 0.0f;
    float dy = 0.0f;
    float dz = 0.0f;
    if (position.Vector.X < MinBound.Vector.X) {
        dx = MinBound.Vector.X - position.Vector.X;
    } else if (position.Vector.X > MaxBound.Vector.X) {
        dx = position.Vector.X - MaxBound.Vector.X;
    }
    const t3Vector& lo = MinBound; // a second name for MinBound, for the match
    if (position.Vector.Y < lo.Vector.Y) {
        dy = lo.Vector.Y - position.Vector.Y;
    } else if (position.Vector.Y > MaxBound.Vector.Y) {
        dy = position.Vector.Y - MaxBound.Vector.Y;
    }
    if (position.Vector.Z < lo.Vector.Z) {
        dz = lo.Vector.Z - position.Vector.Z;
    } else if (position.Vector.Z > MaxBound.Vector.Z) {
        dz = position.Vector.Z - MaxBound.Vector.Z;
    }
    if (dx > dy) {
        if (dx < dz) {
            return dz;
        }
        return dx;
    }
    if (dy < dz) {
        return dz;
    }
    return dy;
}

int cPath::getEventsInRange(float start, float end, tPathEventNode*** list, int* typeMask, int index)
{
    if (end < start) {
        return 0;
    }
    *list = &gEventsInRange[index];
    int count = 0;
    for (int i = 0; i < NumEvents; i++) {
        if (end < Events[i].ParamStart || Events[i].ParamEnd < start) {
            continue;
        }
        if (start < Events[i].ParamStart || end < Events[i].ParamEnd) {
            *typeMask |= 1 << Events[i].Type;
        }
        (*list)[count++] = &Events[i];
    }
    *list = gEventsInRange;
    return count;
}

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

bool cPath::isForkInPath(float start, float end)
{
    for (int i = 0; i < NumEvents; i++) {
        if (!(end < Events[i].ParamStart) && !(Events[i].ParamEnd < start)) {
            if (Events[i].Type == PE_Fork) {
                return true;
            }
        }
    }
    return false;
}

bool cPath::isPathInBox(const t3Vector& boxMin, const t3Vector& boxMax) const
{
    const t3Vector& lo = MinBound;
    if (boxMax.Vector.X < lo.Vector.X) {
        return false;
    }
    if (boxMax.Vector.Y < lo.Vector.Y) {
        return false;
    }
    const t3Vector& hi = MaxBound;
    if (hi.Vector.X < boxMin.Vector.X) {
        return false;
    }
    if (boxMin.Vector.Y > hi.Vector.Y) {
        return false;
    }
    return true;
}

// Descriptive names: colours that the file makes and doesn't use.
static const t3Vector BasePathMagenta = t3Vector(1.0f, 0.0f, 1.0f);
static const t3Vector BasePathPurple = t3Vector(0.5f, 0.0f, 0.5f);
static const t3Vector BasePathBlue = t3Vector(0.0f, 0.0f, 1.0f);
static const t3Vector BasePathDarkBlue = t3Vector(0.0f, 0.0f, 0.5f);

// The data stands after the functions, so that the file's start function is named after a function.
// The ID of each event type in the path data (SSX 3's kEventTypeToUID).
int kEventTypeToUID[PE_Num] = {
    -1, 0, 1, 2, 3, 4, 5, 6,
    7, 8, 9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22,
    23, 100, 101, 102, 103, 104, 105, 300
};
tPathEventNode* gEventsInRange[MAX_EVENTS_IN_RANGE] = { 0 };

} // namespace ssx::online::tricky::game
