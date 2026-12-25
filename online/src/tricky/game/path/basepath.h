// Copied from SSX Tricky's decomp (path/basepath.h): changed only to run in SSX Online (// ONLINE:).
// Descriptive file name. A header of its own, so that one file only writes the inline functions.
#ifndef PATH_BASEPATH_H
#define PATH_BASEPATH_H

#include "common.h"
#include "math/vector.h"

namespace ssx::online::tricky::game {
// What happens at a point along a path. The type's name and most names are SSX 3's; the values are Tricky's own. The music
// sections, Checkpoint, LessonEvent, FinishCheer, the shortcuts, BigJump and SmallRiver are descriptive names. The numbers left
// out have no known meaning.
enum tPathEventType {
    PE_Null = 0,
    PE_MusicStart = 1, // descriptive name: the course's music starts
    PE_MusicSection1 = 2,
    PE_MusicInnerSection1 = 3,
    PE_MusicSection2 = 4,
    PE_MusicInnerSection2 = 5,
    PE_MusicSection3 = 6,
    PE_MusicInnerSection3 = 7,
    PE_FinishLine = 10,
    PE_Checkpoint = 12,
    PE_Lap = 13,
    PE_Tunnel = 14,
    PE_LessonEvent = 16, // tells the lesson that the rider is there
    PE_FinishCheer = 18,
    PE_ShortcutStart1 = 19, // the commentator announces a shortcut
    PE_ShortcutStart2 = 20,
    PE_ShortcutComplete = 21,
    PE_BigJump = 22,
    PE_SmallRiver = 23,
    PE_TrackAmbience = 24, // descriptive name: plays the ambience in the track's own sound bank
    PE_Jump = 25,
    PE_SpeedZone = 26,
    PE_Railslide = 27,
    PE_ResetZoneStart = 28,
    PE_DisableReset = 29,
    PE_ResetZoneEnd = 30,
    PE_Fork = 31,
    PE_Num = 32
};

// An event on a path. Size 0x10.
struct tPathEventNode {
    /* 0x0 */ tPathEventType Type;
    /* 0x4 */ int Arg;
    /* 0x8 */ float ParamStart;
    /* 0xC */ float ParamEnd;
};

// ONLINE: from ai/boarderstate.h
// Where a search along a path ended (cPath::intersectPath). Size 0x20.
struct tPathIntersectInfo {
    /* 0x00 */ t4vect Pos;
    /* 0x10 */ float Param;
    /* 0x14 */ int NodeID; // the segment, -1 to search the whole path
};

// A path through the track: a start point and segments that follow each other, with events along it. Size 0x38 with the
// vtable pointer.
class cPath {
public:
    // One segment of the path: its direction and length. Size 0x10.
    struct tPathNode {
        /* 0x00 */ t3Vector Dir;
        /* 0x0C */ float Len;
    };

    // SSX 3 names. Order matters for the match.
    t4Vector getStart() const { return t4Vector(Start, 1.0f); }
    tPathEventNode* getAllEvents() { return Events; }
    int getNumEvents() const { return NumEvents; }

    // Collects the events between two distances along the path into the global list, from index; returns how many.
    // Tricky's takes extra arguments (the list, and a mask of the types of the events that begin in the range or go on
    // after it) and has one fork type.
    virtual int getEventsInRange(float start, float end, tPathEventNode*** list, int* typeMask, int index);
    // Whether a fork event lies between two distances along the path.
    virtual bool isForkInPath(float start, float end);
    virtual void populateDataWithDefaults() {} // called before the data is read
    virtual void populateData(char* data, int type, int size) {} // reads one extra block of the data

    /* 0x00 */ int NumEvents;
    /* 0x04 */ tPathEventNode* Events;
    /* 0x08 */ int NumNodes;
    /* 0x0C */ t3Vector Start;
    /* 0x18 */ tPathNode* Nodes;
    /* 0x1C */ t3Vector MinBound;
    /* 0x28 */ t3Vector MaxBound;

    // Reads the path from its data; returns the bytes used (SSX 3 name).
    int initPath(char* data);
    void populateNode(char* data, tPathNode* node); // SSX 3 names
    void populateEvent(char* data, tPathEventNode* node);
    // The position at a distance along the path (SSX 3 name; the flag is cleared past the end).
    t4Vector getPathPos(float distance, bool* onPath) const;

    // The distance along the path of the point nearest to a position, which is stored with its distance from it.
    // The rider's version starts at the segment of the last call.
    float intersectPath(const t4vect& position, t4vect* nearest, float* distance);
    float intersectPath(const t4vect& position, t4vect* nearest, float* distance, tPathIntersectInfo* last);
    t4Vector getPathHeading(float distance); // the direction there
    // Descriptive names: the path's first event of a type, with an argument or with any; 0 for none.
    tPathEventNode* findEvent(int type, int arg);
    tPathEventNode* findEvent(int type);
    // How far position is from the path's bounds along the worst axis, 0 inside them (SSX 3 name).
    float getProximity(const t4vect& position) const;
    // The sum of the segments' lengths.
    float getLength() const;

    // Whether the path's bounds reach into a box (compared in x and y only).
    bool isPathInBox(const t3Vector& boxMin, const t3Vector& boxMax) const;
};

} // namespace ssx::online::tricky::game

#endif /* PATH_BASEPATH_H */
