// Copied from SSX Tricky's decomp (path/pathsys.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "path/pathsys.h"

#include <vector>

namespace ssx::online::tricky::game {
// Descriptive names: how many paths can be compared.
enum { MAX_AI_PATHS = 200, MAX_TRACK_PATHS = 50 };

// Descriptive name: the distance of a path that can't be chosen any more.
static const float kTaken = 1e37f;

// Descriptive names: the blocks of a path file.
enum tPathFileBlock {
    kPathFileBlock_AIPaths = 0,
    kPathFileBlock_TrackPaths = 1,
};

// Loads the path file: a version, then blocks of a type, a size and the contents.
// ONLINE: from the file as it is in memory, unpacked and checked, which stays the caller's.
void cPathSys::loadPaths(char* file)
{
    NumAIPaths = 0;
    NumTrackPaths = 0;
    char* data = file;
    Data = data;
    int value;
    pathREAD_tInt32(&value, data);
    data += sizeof(int);
    pathREAD_tInt32(&value, data);
    data += sizeof(int);
    int numBlocks = value;
    for (int i = 0; i < numBlocks; i++) {
        pathREAD_tInt32(&value, data);
        data += sizeof(int);
        int type = value;
        pathREAD_tInt32(&value, data);
        data += sizeof(int);
        int size = value;
        if (type == kPathFileBlock_AIPaths) {
            loadAIPaths(data);
        }
        if (type == kPathFileBlock_TrackPaths) {
            loadTrackPaths(data);
        }
        data += size;
    }
}

void cPathSys::purgePaths()
{
    delete[] AIPaths;
    AIPaths = 0;
    delete[] TrackPaths;
    TrackPaths = 0;
    Data = 0;
}

cEventPath* cPathSys::getMainPath()
{
    return MainPath;
}

cAIPath* cPathSys::getStartPath(int index)
{
    return StartPaths[index];
}

int cPathSys::getNearResetPaths(const t4vect& position, cAIPath** paths, int count)
{
    return getNearAIPaths(position, paths, count, true);
}

// Fills paths with up to maxPaths AI paths: first those position is within, then the nearest others. With
// resetOnly, paths that aren't reset paths are left out of the first pass and ranked as taken (SSX 3's
// getNearAIPaths).
int cPathSys::getNearAIPaths(const t4vect& position, cAIPath** paths, int maxPaths, int resetOnly)
{
    if (NumAIPaths < maxPaths) {
        maxPaths = NumAIPaths;
    }
    std::vector<float> distances(static_cast<size_t>(NumAIPaths)); // ONLINE: another game's course can have more than MAX_AI_PATHS
    int count = 0;
    int i;
    for (i = 0; i < NumAIPaths; i++) {
        distances[i] = AIPaths[i].getProximity(position);
        if (resetOnly && !AIPaths[i].IsResetPath) {
            distances[i] = kTaken;
        }
        if (distances[i] == 0.0f) {
            distances[i] = kTaken;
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
        distances[nearest] = kTaken;
        paths[count] = &AIPaths[nearest];
    }
    return count;
}

// The event paths' version of getNearAIPaths (SSX 3's getNearTrackPaths).
int cPathSys::getNearTrackPaths(const t4vect& position, cEventPath** paths, int maxPaths)
{
    int wanted = maxPaths;
    if (NumTrackPaths < maxPaths) {
        wanted = NumTrackPaths;
    }
    std::vector<float> distances(static_cast<size_t>(NumTrackPaths)); // ONLINE
    int count = 0;
    int i;
    for (i = 0; i < NumTrackPaths; i++) {
        distances[i] = TrackPaths[i].getProximity(position);
        if (distances[i] == 0.0f) {
            distances[i] = kTaken;
            paths[count] = &TrackPaths[i];
            count++;
            if (count == wanted) {
                break;
            }
        }
    }
    for (; count < wanted; count++) {
        float nearestDistance = distances[0];
        int nearest = 0;
        for (i = 1; i < NumTrackPaths; i++) {
            if (distances[i] < nearestDistance) {
                nearestDistance = distances[i];
                nearest = i;
            }
        }
        distances[nearest] = kTaken;
        paths[count] = &TrackPaths[nearest];
    }
    return count;
}

// The first event path that reaches a distance from the end of the course, with its position there, or 0.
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

// Reads the event paths, a count and then each path; returns the bytes used.
int cPathSys::loadTrackPaths(char* data)
{
    char* start = data;
    int value;
    pathREAD_tInt32(&value, data);
    data += sizeof(int);
    NumTrackPaths = value;
    TrackPaths = new cEventPath[value];
    pathREAD_tInt32(&value, data);
    data += sizeof(int);
    MainPath = &TrackPaths[value];
    for (int i = 0; i < NumTrackPaths; i++) {
        data += TrackPaths[i].initPath(data);
    }
    return data - start;
}

// Reads the riders' paths: a count, the paths the starts use, then each path; returns the bytes used.
int cPathSys::loadAIPaths(char* data)
{
    char* start = data;
    int value;
    pathREAD_tInt32(&value, data);
    data += sizeof(int);
    NumAIPaths = value;
    pathREAD_tInt32(&value, data);
    data += sizeof(int);
    int starts = value;
    AIPaths = new cAIPath[NumAIPaths];
    for (int i = 0; i < starts; i++) {
        pathREAD_tInt32(&value, data);
        data += sizeof(int);
        StartPaths[i] = &AIPaths[value];
    }
    for (int i = 0; i < NumAIPaths; i++) {
        data += AIPaths[i].initPath(data);
    }
    return data - start;
}

int cPathSys::getTrackPathIndex(cEventPath* path)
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

int cPathSys::getAIPathIndex(cAIPath* path)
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

void pathREAD_t3Vector(t3Vector* dest, const char* src)
{
    if (ps2_ptr_cast<const char*>(dest) != src) {
        memcpy(dest, src, sizeof(t3Vector));
    }
}

void pathREAD_tInt32(int* dest, const char* src)
{
    if (ps2_ptr_cast<const char*>(dest) != src) {
        memcpy(dest, src, sizeof(int));
    }
}

void pathREAD_float(float* dest, const char* src)
{
    if (ps2_ptr_cast<const char*>(dest) != src) {
        memcpy(dest, src, sizeof(float));
    }
}

// Descriptive names: colours that the file makes and doesn't use.
static const t3Vector PathSysMagenta = t3Vector(1.0f, 0.0f, 1.0f);
static const t3Vector PathSysPurple = t3Vector(0.5f, 0.0f, 0.5f);
static const t3Vector PathSysBlue = t3Vector(0.0f, 0.0f, 1.0f);
static const t3Vector PathSysDarkBlue = t3Vector(0.0f, 0.0f, 0.5f);

} // namespace ssx::online::tricky::game
