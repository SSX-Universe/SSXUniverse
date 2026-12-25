// Copied from SSX Tricky's decomp (path/pathsys.h): changed only to run in SSX Online (// ONLINE:).
#ifndef PATH_PATHSYS_H
#define PATH_PATHSYS_H

#include "path/aipath.h"
#include "path/eventpath.h"

namespace ssx::online::tricky::game {
// The course's paths (SSX 3's cPathSys, an older layout).
class cPathSys {
public:
    void loadPaths(char* file); // SSX 3 names
    void purgePaths();
    // Descriptive name: the first path that reaches a distance from the end of the course, with the position there.
    cEventPath* findTrackPathAt(t4vect* position, float distance);
    int getNearResetPaths(const t4vect& position, cAIPath** paths, int count);
    int getNearAIPaths(const t4vect& position, cAIPath** paths, int maxPaths, int resetOnly);
    int getNearTrackPaths(const t4vect& position, cEventPath** paths, int maxPaths);
    int loadTrackPaths(char* data); // SSX 3 names
    int loadAIPaths(char* data);
    // Descriptive name
    cEventPath* getMainPath();
    // Descriptive name: the path of a starting place, whose index the data gives.
    cAIPath* getStartPath(int index);
    // A path's index, or -1 (SSX 3 names): replay frames store the riders' paths by index.
    int getTrackPathIndex(cEventPath* path);
    int getAIPathIndex(cAIPath* path);
    // Descriptive name
    int getNumTrackPaths() const { return NumTrackPaths; }

    /* 0x00 */ int NumAIPaths;
    /* 0x04 */ cAIPath* AIPaths;
    /* 0x08 */ int NumTrackPaths;
    /* 0x0C */ cEventPath* TrackPaths;
    /* 0x10 */ cEventPath* MainPath; // descriptive name: the event path whose index the data gives
    /* 0x14 */ cAIPath* StartPaths[6]; // by an index in the data
    /* 0x2C */ char* Data;
};

// km/h to centimetres per second (SSX 3's name; its factor differs in the last bit, so the form is ours).
inline float kph2cps(float kph) { return kph * (1000.0f / 60.0f / 60.0f * 100.0f); }

// Copy a value out of path data (SSX 3 names).
void pathREAD_float(float* dest, const char* src);
void pathREAD_tInt32(int* dest, const char* src);
void pathREAD_t3Vector(t3Vector* dest, const char* src);

} // namespace ssx::online::tricky::game

#endif /* PATH_PATHSYS_H */
