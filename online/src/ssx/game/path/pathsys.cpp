// Copied from SSX (2000)'s decomp (path/pathsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include <vector>
#include "path/pathsys.h"

namespace ssx::online::ssx1::game {

// In this game loadPaths reads both kinds of path itself (SSX Tricky has loadTrackPaths and loadAIPaths), the path
// data is read in place (no pathREAD functions) and there is no static initialiser.

// Loads the path file: the two counts, the index of an event path, the indices of the eight start paths, then the
// event paths and the riders' paths.
void cPathSys::loadPaths(char* data) // ONLINE: checked by ../course_check.cpp
{
    Data = data;
    int value;
    value = *ps2_ptr_cast<int*>(data);
    data += 4;
    NumTrackPaths = value;
    value = *ps2_ptr_cast<int*>(data);
    data += 4;
    NumAIPaths = value;
    AIPaths = new cAIPath[NumAIPaths];
    TrackPaths = new cEventPath[NumTrackPaths];
    value = *ps2_ptr_cast<int*>(data);
    data += 4;
    MainPath = &TrackPaths[value];
    int i;
    for (i = 0; i < 8; i++) {
        value = *ps2_ptr_cast<int*>(data);
        data += 4;
        StartPaths[i] = &AIPaths[value];
    }
    for (i = 0; i < NumTrackPaths; i++) {
        data += TrackPaths[i].initPath(data);
    }
    for (i = 0; i < NumAIPaths; i++) {
        data += AIPaths[i].initPath(data);
    }
}

// Frees the paths.
void cPathSys::purgePaths()
{
    delete[] TrackPaths;
    delete[] AIPaths;
    TrackPaths = 0;
    AIPaths = 0;
    Data = 0;
}

cEventPath* cPathSys::getMainPath()
{
    return MainPath;
}

// The path a rider follows from one of the eight places at the start gate.
cAIPath* cPathSys::getStartPath(int index)
{
    return StartPaths[index];
}

// The paths nearest to a position, at most maxPaths: first those whose bounds hold it, then the others by their
// distance. Returns how many.
int cPathSys::getNearestAIPaths(const t4vect& position, cAIPath** paths, int maxPaths)
{
    if (NumAIPaths < maxPaths) {
        maxPaths = NumAIPaths;
    }
    static thread_local std::vector<float> distances; // ONLINE: as many as the course has
    distances.resize(static_cast<size_t>(NumAIPaths > 0 ? NumAIPaths : 1));
    int count = 0;
    int i;
    for (i = 0; i < NumAIPaths; i++) {
        distances[i] = AIPaths[i].getProximity(position);
        if (distances[i] == 0.0f) {
            distances[i] = 1e37f; // taken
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
        distances[nearest] = 1e37f;
        paths[count] = &AIPaths[nearest];
    }
    return count;
}

// As getNearestAIPaths, for the event paths.
int cPathSys::getNearestTrackPaths(const t4vect& position, cEventPath** paths, int maxPaths)
{
    if (NumTrackPaths < maxPaths) {
        maxPaths = NumTrackPaths;
    }
    static thread_local std::vector<float> distances; // ONLINE: as many as the course has
    distances.resize(static_cast<size_t>(NumTrackPaths > 0 ? NumTrackPaths : 1));
    int count = 0;
    int i;
    for (i = 0; i < NumTrackPaths; i++) {
        distances[i] = TrackPaths[i].getProximity(position);
        if (distances[i] == 0.0f) {
            distances[i] = 1e37f; // taken
            paths[count] = &TrackPaths[i];
            count++;
            if (count == maxPaths) {
                break;
            }
        }
    }
    for (; count < maxPaths; count++) {
        float nearestDistance = distances[0];
        int nearest = 0;
        for (i = 1; i < NumTrackPaths; i++) {
            if (distances[i] < nearestDistance) {
                nearestDistance = distances[i];
                nearest = i;
            }
        }
        distances[nearest] = 1e37f;
        paths[count] = &TrackPaths[nearest];
    }
    return count;
}

// The first event path that has a point at a distance from the end of the course, with that point; 0 if none has. A
// distance longer than the course is cut to its length.
cEventPath* cPathSys::findTrackPathAt(t4vect* position, float distance)
{
    float left = MainPath->BaseDistanceLeft;
    if (distance > left) {
        distance = left;
    }
    for (int i = 0; i < NumTrackPaths; i++) {
        left = TrackPaths[i].BaseDistanceLeft - distance;
        if (left < 0.0f || TrackPaths[i].getLength() < left) {
            continue;
        }
        *position = TrackPaths[i].getPathPos(left, 0);
        return &TrackPaths[i];
    }
    return 0;
}

// The loop never moves on from the first path: retail tests it NumTrackPaths times.
cEventPath* cPathSys::findTrackPathWithEvent(int type, int arg)
{
    cEventPath* path = TrackPaths;
    for (int i = 0; i < NumTrackPaths; i++) {
        if (path->findEvent(type, arg)) {
            return path;
        }
    }
    return 0;
}

// An event path's index, or -1.
int cPathSys::getTrackPathIndex(cEventPath* path)
{
    for (int i = 0; i < NumTrackPaths; i++) {
        if (path == &TrackPaths[i]) {
            return i;
        }
    }
    return -1;
}

// A riders' path's index, or -1.
int cPathSys::getTrackPathIndex(cAIPath* path)
{
    for (int i = 0; i < NumAIPaths; i++) {
        if (path == &AIPaths[i]) {
            return i;
        }
    }
    return -1;
}

} // namespace ssx::online::ssx1::game
