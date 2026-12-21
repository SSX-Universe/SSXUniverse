// Copied from SSX 3 (the decomp's src/path/pathsys.cpp).
#include "common.h"
#include <vector>
#include "path/basepath.h"
#include "path/pathsys.h"
#include "outside.h"
#include "bx/bxutil.h"
#include "vector.h"
#include "eamath.h"
#include "main/sectionman.h"
#include "argb.h"
#include "worldpainter/worldpainterlayer.h"

namespace ssx::online::ssx3::game {

int kPathStartToUID[kPATH_START_Num] = { -1, 0, 1 };

float cPath::getProximity(const t4Vector& position) const
{
    float dx = 0.0f;
    float dy = 0.0f;
    float dz = 0.0f;
    if (position.x < MinBound.x) {
        dx = MinBound.x - position.x;
    } else if (position.x > MaxBound.x) {
        dx = position.x - MaxBound.x;
    }
    if (position.y < MinBound.y) {
        dy = MinBound.y - position.y;
    } else if (position.y > MaxBound.y) {
        dy = position.y - MaxBound.y;
    }
    if (position.z < MinBound.z) {
        dz = MinBound.z - position.z;
    } else if (position.z > MaxBound.z) {
        dz = position.z - MaxBound.z;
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

int cPath::getEventsInRange(float start, float end, tPathEventNode* events, int maxEvents)
{
    if (end < start) {
        return 0;
    }
    int count = 0;
    for (int i = 0; i < NumEvents; i++) {
        if (!(end < Events[i].ParamStart) && !(Events[i].ParamEnd < start)) {
            events[count++] = Events[i];
            if (count == maxEvents) {
                break;
            }
        }
    }
    return count;
}

// Walks the segments until the distance falls inside one. Past the end it returns the last point, and clears
// the flag.
t4Vector cPath::getPathPos(float distance, bool* flag) const
{
    t4Vector pos(Start, 1.0f);
    if (flag) {
        *flag = true;
    }
    for (int i = 0;; i++) {
        const tPathNode* node = &Nodes[i];
        if (i == NumNodes) {
            if (flag) {
                *flag = false;
            }
            return pos;
        }
        float len = node->Len;
        if (distance < len) {
            return pos + t4Vector(node->Dir, 0.0f) * distance;
        }
        distance -= len;
        pos += t4Vector(node->Dir, 0.0f) * len;
    }
}

float cPath::getLength() const
{
    float length = 0.0f;
    for (int i = 0; i < NumNodes; i++) {
        length += Nodes[i].Len;
    }
    return length;
}

bool cPath::isForkInPath(float start, float end)
{
    for (int i = 0; i < NumEvents; i++) {
        if (!(end < Events[i].ParamStart) && !(Events[i].ParamEnd < start)) {
            if (Events[i].Type == PE_Fork || Events[i].Type == PE_UserFork) {
                return true;
            }
        }
    }
    return false;
}

bool cPath::isPathInBox(const t3Vector& boxMin, const t3Vector& boxMax) const
{
    if (boxMax.x < MinBound.x) {
        return false;
    }
    if (boxMax.y < MinBound.y) {
        return false;
    }
    if (boxMin.x > MaxBound.x) {
        return false;
    }
    if (boxMin.y > MaxBound.y) {
        return false;
    }
    return true;
}

cTrackPath* cPathSys::getTrackPath(int index)
{
    return &TrackPaths[index];
}

cAIPath* cPathSys::getAIPath(int index)
{
    return &AIPaths[index];
}

int cPathSys::getNearResetPaths(const t4Vector& position, cAIPath** paths, int maxPaths) const
{
    return getNearAIPaths(position, paths, maxPaths, true);
}

// Fills paths with up to maxPaths AI paths: first those position is within, then the nearest others.
// With resetOnly, paths that aren't reset paths are left out of the first pass and ranked as taken.
int cPathSys::getNearAIPaths(const t4Vector& position, cAIPath** paths, int maxPaths, bool resetOnly) const
{
    if (NumAIPaths < maxPaths) {
        maxPaths = NumAIPaths;
    }
    std::vector<float> distances(NumAIPaths); // ONLINE: as many as there are
    int count = 0;
    int i;

    for (i = 0; i < NumAIPaths; i++) {
        distances[i] = AIPaths[i].getProximity(position);
        if (resetOnly && !AIPaths[i].IsResetPath) {
            distances[i] = 1.0e37f; // taken
        }
        if (distances[i] == 0.0f) {
            distances[i] = 1.0e37f;
            paths[count] = &AIPaths[i];
            count++;
            if (count == maxPaths) {
                break;
            }
        }
    }

    for (; count < maxPaths; count++) {
        float nearestDistance = distances[0];
        int nearest = 0;
        for (i = 1; i < NumAIPaths; i++) {
            if (distances[i] < nearestDistance) {
                nearestDistance = distances[i];
                nearest = i;
            }
        }
        distances[nearest] = 1.0e37f;
        paths[count] = &AIPaths[nearest];
    }
    return count;
}

int cPathSys::getNearTrackPaths(const t4Vector& position, cTrackPath** paths, int maxPaths) const
{
    int numWanted = maxPaths;
    if (NumTrackPaths < maxPaths) {
        numWanted = NumTrackPaths;
    }
    std::vector<float> distances(NumTrackPaths); // ONLINE: as many as there are
    int count = 0;
    int i;

    for (i = 0; i < NumTrackPaths; i++) {
        distances[i] = TrackPaths[i].getProximity(position);
        if (distances[i] == 0.0f) {
            distances[i] = 1.0e37f; // taken
            paths[count] = &TrackPaths[i];
            count++;
            if (count == numWanted) {
                break;
            }
        }
    }

    for (; count < numWanted; count++) {
        float nearestDistance = distances[0];
        int nearest = 0;
        for (i = 1; i < NumTrackPaths; i++) {
            if (distances[i] < nearestDistance) {
                nearestDistance = distances[i];
                nearest = i;
            }
        }
        distances[nearest] = 1.0e37f;
        paths[count] = &TrackPaths[nearest];
    }
    return count;
}

// Returns the index of a track path, or -1 if it isn't one of them.
int cPathSys::getTrackPathIndex(const cTrackPath* path) const
{
    if (path) {
        for (int i = 0; i < NumTrackPaths; i++) {
            if (&TrackPaths[i] == path) {
                return i;
            }
        }
    }
    return -1;
}

// Returns the index of an AI path, or -1 if it isn't one of them.
int cPathSys::getAIPathIndex(const cAIPath* path) const
{
    if (path) {
        for (int i = 0; i < NumAIPaths; i++) {
            if (&AIPaths[i] == path) {
                return i;
            }
        }
    }
    return -1;
}

bool cPathSys::isStartpoint(tPathStartType type, int arg) const
{
    for (int i = 0; i < NumStartpoints; i++)
    {
        if (Startpoints[i].Type == type && Startpoints[i].Arg == arg)
        {
            return true;
        }
    }
    return false;
}

// Falls back to the first start point when there's no exact one.
tPathStartpoint* cPathSys::getStartpoint(tPathStartType type, int arg) const
{
    for (int i = 0; i < NumStartpoints; i++)
    {
        if (Startpoints[i].Type == type && Startpoints[i].Arg == arg)
        {
            return &Startpoints[i];
        }
    }
    if (NumStartpoints > 0)
    {
        return Startpoints;
    }
    return 0;
}

tPathStartpoint* cPathSys::getStartpointByIndex(int index)
{
    if (NumStartpoints <= 0 || index >= NumStartpoints || index < 0) {
        return 0;
    }
    return &Startpoints[index];
}

int cPathSys::getNearestSessionPoint(t3Vector& position) const
{
    float nearest = 10000000.0f;
    int sessionPoint = -1;
    for (int i = 0; i < NumStartpoints; i++) {
        if (Startpoints[i].Type == kPATH_START_Session && Startpoints[i].Arg != 0) {
            cBEMissionInterface* mission =
                static_cast<cBEMissionInterface*>(cBE::getBE()->getInterface(kInt_Mission));
            if (mission->isSessionPoint(Startpoints[i].Arg,
                    SSXApp->getGame()->getSectionMan()->mBELocationID)) {
                t3Vector difference = Startpoints[i].Pos - position;
                float distance = EA::Math::fSqrt(difference.x * difference.x + difference.y * difference.y
                    + difference.z * difference.z);
                if (distance < nearest) {
                    nearest = distance;
                    sessionPoint = Startpoints[i].Arg;
                }
            }
        }
    }
    return sessionPoint;
}

void pathREAD_t3Vector(t3Vector* dest, const char* src)
{
    if ((const char*)dest != src)
    {
        MEM_copy(dest, src, sizeof(t3Vector));
    }
}

void pathREAD_tInt32(int* dest, const char* src)
{
    if ((const char*)dest != src)
    {
        MEM_copy(dest, src, sizeof(int));
    }
}

void pathREAD_float(float* dest, const char* src)
{
    if ((const char*)dest != src)
    {
        MEM_copy(dest, src, sizeof(float));
    }
}

t4Vector cPath::getStart() const
{
    t4Vector pos;
    pos.x = Start.x;
    pos.y = Start.y;
    pos.z = Start.z;
    pos.w = 1.0f;
    return pos;
}

tPathEventNode* cPath::getAllEvents()
{
    return Events;
}

int cPath::getNumEvents() const
{
    return NumEvents;
}

void cPath::populateDataWithDefaults() {}

void cPath::populateData(char* data, int type, int size) {}

int cAIPath::getPathAttributes() const
{
    return PathAttributes;
}

int cAIPath::getIsResetPath() const
{
    return IsResetPath;
}

float cTrackPath::getBaseDistanceLeft() const
{
    return BaseDistanceLeft;
}

} // namespace ssx::online::ssx3::game
