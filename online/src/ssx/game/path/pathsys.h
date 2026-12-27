// Copied from SSX (2000)'s decomp (path/pathsys.h): changed only to run in SSX Online (// ONLINE:).
// Started from the SSX Tricky decomp's src/path/pathsys.h (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24)
// and rewritten for this game (SSX 2000): cPath, cEventPath and cAIPath are checked against path/basepath's
// functions. Names are Tricky's (which has them from SSX 3) unless marked.
#ifndef PATH_PATHSYS_H
#define PATH_PATHSYS_H

#include "common.h"
#include "math/vector.h"

namespace ssx::online::ssx1::game {

// What happens at a point along a path (SSX 3 name). This game's values are not Tricky's: the fork type is 0x13 here
// (0x1F in Tricky), and the types cAIPath::getResetPos looks at are 14 and 15 (0x19, 0x1C and 0x1E in Tricky).
// The kinds of event on a path. The names are SSX Tricky's and SSX 3's (PE_); the numbers are this game's, from what the
// code does with each.
enum tPathEventType {
    PE_Null = 0,
    // The nine places where the music changes: cBoarder::flagEventPathEvent sends the song the event of the number less one.
    PE_Music0 = 1,
    PE_Music1 = 2,
    PE_Music2 = 3,
    PE_Music3 = 4,
    PE_Music4 = 5,
    PE_Music5 = 6,
    PE_Music6 = 7,
    PE_Music7 = 8,
    PE_Music8 = 9,
    PE_FinishLine = 10,
    PE_StandingRemark = 11, // the commentator says how the rider is placed; descriptive name
    PE_Checkpoint = 12,
    PE_Lap = 13, // where a lap ends
    PE_Jump = 14, // the computer riders get ready to jump; a fallen rider is put back past it
    PE_ResetZone = 15, // its argument says which end a fallen rider is put at (0: the end, otherwise the start; 0x45: none)
    PE_SpeedZone = 16, // its argument is the speed the computer riders want
    PE_Railslide = 18, // a rail for the computer riders
    PE_Fork = 19,
    PE_Tunnel = 20, // no snow falls
    PE_LessonEvent = 22 // tells the lesson that the rider is there
};

// An event on a path. Size 0x10.
struct tPathEventNode {
    /* 0x0 */ tPathEventType Type;
    /* 0x4 */ int Arg;
    /* 0x8 */ float ParamStart;
    /* 0xC */ float ParamEnd;
};

// Where a search along a path ended (cPath::intersectPath), unnamed; Tricky's tPathIntersectInfo in ai/boarderstate.h, to
// which it moves when that file is split. Only the members the path code uses.
struct tPathIntersectInfo {
    /* 0x00 */ t4Vector Pos; // where the segment starts
    /* 0x10 */ float Param;
    /* 0x14 */ int NodeID; // the segment, -1 to search the whole path
};

// A path through the track. Size 0x38 with the vtable pointer (it sits after the members, GCC 2.x layout). The path's
// data is used where it was loaded: Nodes and Events point into it (Tricky copies each node and event).
class cPath {
public:
    // One segment of the path: its direction and length. Size 0x10.
    struct tPathNode {
        /* 0x00 */ t3Vector Dir;
        /* 0x0C */ float Len;
    };

    /* 0x00 */ int NumEvents;
    /* 0x04 */ tPathEventNode* Events;
    /* 0x08 */ int NumNodes;
    /* 0x0C */ t3Vector Start;
    /* 0x18 */ tPathNode* Nodes;
    /* 0x1C */ t3Vector MinBound;
    /* 0x28 */ t3Vector MaxBound;
    /* 0x34 */ // vtable pointer

    // The vtable has these two only (Tricky's has populateDataWithDefaults and populateData as well).
    // Collects the events between two distances along the path into the global list, from index; returns how many.
    virtual int getEventsInRange(float l, float h, tPathEventNode*** list, int* typeMask, int index);
    // Whether a fork event lies between two distances along the path.
    virtual bool isForkInPath(float l, float h);

    // Reads the path from its data; returns the bytes used (SSX 3 name).
    int initPath(char* data);
    // The position at a distance along the path (SSX 3 name; the flag is cleared past the end).
    t4Vector getPathPos(float distance, bool* onPath) const;

    // The distance along the path of the point nearest to a position, which is stored with its distance from it.
    // The rider's version starts at the segment of the last call.
    float intersectPath(const t4vect& position, t4vect* nearest, float* distance);
    float intersectPath(const t4vect& position, t4vect* nearest, float* distance, tPathIntersectInfo* last);
    t4Vector getPathHeading(float distance); // the direction there
    tPathEventNode* findEvent(int type, int arg); // its first event of a type with an argument
    tPathEventNode* findEvent(int type); // its first event of a type
    // How far position is from the path's bounds along the worse of x and y, 0 inside them (SSX 3 name).
    float getProximity(const t4vect& position) const;
    int getNumEvents() const; // SSX 3 names
    tPathEventNode* getAllEvents();
    t4Vector getStart() const;
    // The sum of the segments' lengths.
    float getLength() const;

    // Whether the path's bounds reach into a box (compared in x and y only).
    bool isPathInBox(const t3Vector& boxMin, const t3Vector& boxMax) const;
};

// An AI rider's path. Size 0x3C. It overrides nothing in this game.
class cAIPath : public cPath {
public:
    int initPath(char* data); // descriptive name: reads PathAttributes, then the path
    t4Vector getResetPos(float& dist) const; // SSX 3 name
    bool canResetAt(float dist); // false inside a reset zone with argument 0x45 (SSX 3's isResetPermitted)

    /* 0x38 */ int PathAttributes; // the first word of its data (Tricky's PathAttributes or IsResetPath?)
};

// Event paths measure positions from the other end of the course. Size 0x3C.
class cEventPath : public cPath {
public:
    virtual int getEventsInRange(float l, float h, tPathEventNode*** list, int* typeMask, int index);
    virtual bool isForkInPath(float l, float h);

    int initPath(char* data); // descriptive name: reads BaseDistanceLeft, then the path
    float getBaseDistanceLeft() const; // SSX 3's cTrackPath has it

    /* 0x38 */ float BaseDistanceLeft; // the distance left to the end of the course at the path's start
};

// The course's paths (SSX 3's cPathSys, an older layout). Size 0x38. The two kinds are the other way round from
// Tricky's, and there are eight start paths (six in Tricky).
class cPathSys {
public:
    void loadPaths(char* data); // SSX 3 names; ONLINE: from the file's contents, which it keeps no longer than the caller does
    void purgePaths();
    // Replay frames identify the rider's event and AI paths by index.
    cEventPath* getMainPath();
    cAIPath* getStartPath(int index);
    // Fills paths with up to maxPaths paths: first those position is within, then the nearest others (SSX 3's
    // getNearAIPaths and getNearTrackPaths).
    int getNearestAIPaths(const t4vect& position, cAIPath** paths, int maxPaths);
    int getNearestTrackPaths(const t4vect& position, cEventPath** paths, int maxPaths);
    // The first event path that reaches a distance from the end of the course, with its position there, or 0.
    cEventPath* findTrackPathAt(t4vect* position, float distance);
    // Looks for an event path with an event of a type with an argument.
    cEventPath* findTrackPathWithEvent(int type, int arg);
    // The index of a path, or -1 (SSX 3's getTrackPathIndex and getAIPathIndex).
    int getTrackPathIndex(cEventPath* path);
    cEventPath* getTrackPath(int index)
    {
        return &TrackPaths[index];
    }
    cAIPath* getAIPath(int index)
    {
        return &AIPaths[index];
    }
    int getTrackPathIndex(cAIPath* path);

    /* 0x00 */ int NumTrackPaths;
    /* 0x04 */ cEventPath* TrackPaths;
    /* 0x08 */ int NumAIPaths;
    /* 0x0C */ cAIPath* AIPaths;
    /* 0x10 */ cEventPath* MainPath; // one of the event paths, by an index in the data; descriptive name
    /* 0x14 */ cAIPath* StartPaths[8]; // by an index in the data
    /* 0x34 */ char* Data;
};

} // namespace ssx::online::ssx1::game

#endif /* PATH_PATHSYS_H */
