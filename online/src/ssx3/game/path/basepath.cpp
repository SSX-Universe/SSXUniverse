// Copied from SSX 3 (the decomp's src/path/basepath.cpp).
#include "common.h"
#include "eamath.h"
#include "path/basepath.h"
#include "path/pathsys.h"

namespace ssx::online::ssx3::game {

int kEventTypeToUID[PE_Num] = {
    -1, 0, 1, 10, 11, 12, 13,
    14, 15, 16, 17, 18, 100, 101,
    102, 103, 110, 111, 112, 113, 300
};

// The data starts with a list of extra blocks (type, size, contents), then the counts, the start point and
// bounds, and the nodes and events.
int cPath::initPath(char* data)
{
    char* start = data;
    populateDataWithDefaults();
    int numBlocks;
    pathREAD_tInt32(&numBlocks, data);
    data += 4;
    for (int i = 0; i < numBlocks; i++) {
        int type;
        int size;
        pathREAD_tInt32(&type, data);
        data += 4;
        pathREAD_tInt32(&size, data);
        data += 4;
        populateData(data, type, size);
        data += size;
    }
    int value;
    pathREAD_tInt32(&value, data);
    data += 4;
    NumNodes = value;
    pathREAD_tInt32(&value, data);
    data += 4;
    NumEvents = value;
    pathREAD_t3Vector(&Start, data);
    data += sizeof(t3Vector);
    pathREAD_t3Vector(&MinBound, data);
    data += sizeof(t3Vector);
    pathREAD_t3Vector(&MaxBound, data);
    data += sizeof(t3Vector);
    Nodes = reinterpret_cast<tPathNode*>(data);
    for (int i = 0; i < NumNodes; i++) {
        populateNode(data, &Nodes[i]);
        data += sizeof(tPathNode);
    }
    Events = reinterpret_cast<tPathEventNode*>(data);
    for (int i = 0; i < NumEvents; i++) {
        populateEvent(data, &Events[i]);
        data += sizeof(tPathEventNode);
    }
    return data - start;
}

void cPath::populateNode(char* data, tPathNode* node)
{
    pathREAD_t3Vector(&node->Dir, data);
    pathREAD_float(&node->Len, data + 0xC);
}

// Reads an event: its type's ID, argument, and the stretch of the path it covers.
void cPath::populateEvent(char* data, tPathEventNode* node)
{
    int uid;
    pathREAD_tInt32(&uid, data);
    data += 4;
    node->Type = PE_Null;
    for (int i = 0; i < PE_Num; i++) {
        if (kEventTypeToUID[i] == uid) {
            node->Type = static_cast<tPathEventType>(i);
            break;
        }
    }
    pathREAD_tInt32(&node->Arg, data);
    data += 4;
    pathREAD_float(&node->ParamStart, data);
    data += 4;
    pathREAD_float(&node->ParamEnd, data);
}

// The distance along the path of the point on it nearest pos. point gets that point and dist its distance from pos
// in x and y. With xyOnly set the search measures in x and y only.
float cPath::intersectPath(const t4Vector& pos, t4Vector& point, float& dist, bool xyOnly) const
{
    t4Vector cur(Start, 1.0f);
    float bestDistSq = 1e37f;
    float param = 0.0f;
    float distSq = 0.0f;
    float total = 0.0f;
    for (int i = 0; i < NumNodes; i++) {
        t4Vector dir(Nodes[i].Dir, 0.0f);
        float len = Nodes[i].Len;
        t4Vector diff = pos - cur;
        float along;
        if (xyOnly) {
            along = diff.x * dir.x + diff.y * dir.y;
        } else {
            along = diff * dir;
        }
        float t = bracket(0.0f, along, len);
        t4Vector nearest = cur + dir * t;
        diff = pos - nearest;
        float sq;
        if (xyOnly) {
            sq = diff.x * diff.x + diff.y * diff.y;
        } else {
            sq = diff * diff;
        }
        if (sq < bestDistSq) {
            bestDistSq = sq;
            if (xyOnly) {
                distSq = sq;
            } else {
                distSq = diff.x * diff.x + diff.y * diff.y;
            }
            param = total + t;
            point = nearest;
        }
        cur += dir * len;
        total += len;
    }
    dist = EA::Math::fSqrt(distSq);
    return param;
}

// As the other intersectPath, but resumes from info (the last result) when it holds a node, and stores the
// segment the nearest point is on back into it. A resumed search stops at the first segment whose nearest point
// is inside it, or once it is more than 3000 units past where it started.
float cPath::intersectPath(const t4Vector& pos, t4Vector& point, float& dist, tPathIntersectInfo& info,
                           bool xyOnly) const
{
    float bestDistSq = 1e37f;
    float param = 0.0f;
    float distSq = 0.0f;
    bool resume = info.NodeID >= 0;
    t4Vector cur;
    float total;
    float limit;
    int i;
    if (resume) {
        total = info.Param;
        i = info.NodeID;
        cur = info.Pos;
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
        t4Vector diff = pos - cur;
        float along;
        if (xyOnly) {
            along = diff.x * dir.x + diff.y * dir.y;
        } else {
            along = diff * dir;
        }
        float t = bracket(0.0f, along, len);
        t4Vector nearest = cur + dir * t;
        diff = pos - nearest;
        float sq;
        if (xyOnly) {
            sq = diff.x * diff.x + diff.y * diff.y;
        } else {
            sq = diff * diff;
        }
        if (sq < bestDistSq) {
            bestDistSq = sq;
            if (xyOnly) {
                distSq = sq;
            } else {
                distSq = diff.x * diff.x + diff.y * diff.y;
            }
            param = total + t;
            point = nearest;
            info.Pos = cur;
            info.Param = total;
            info.NodeID = i;
            if (resume && t == along) {
                break;
            }
        }
        if (total > limit) {
            break;
        }
        cur += dir * len;
        total += len;
    }
    dist = EA::Math::fSqrt(distSq);
    return param;
}

// The direction of the segment that holds the distance (the last one past the end).
t4Vector cPath::getPathHeading(float distance)
{
    t4Vector heading;
    for (int i = 0;; i++) {
        tPathNode* node = &Nodes[i];
        if (i == NumNodes - 1 || distance <= node->Len) {
            heading.x = node->Dir.x;
            heading.y = node->Dir.y;
            heading.z = node->Dir.z;
            heading.w = 0.0f;
            return heading;
        }
        distance -= node->Len;
    }
    return heading;
}

// Finds the entry whose first two words equal key0 and key1 (see the one-key overload below), or 0. Descriptive name.
tKeyedRecord* findKeyedRecord(tKeyedRecordList* list, int key0, int key1)
{
    tKeyedRecord* e = list->Records;
    for (int i = 0; i < list->Count; i++, e++) {
        if (e->Key0 == key0 && e->Key1 == key1)
            return e;
    }
    return 0;
}

// Finds the entry whose first word equals key (a list of 16-byte entries: count, then the array), or 0.
// Descriptive name.
tKeyedRecord* findKeyedRecord(tKeyedRecordList* list, int key)
{
    tKeyedRecord* e = list->Records;
    for (int i = 0; i < list->Count; i++, e++) {
        if (e->Key0 == key)
            return e;
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
