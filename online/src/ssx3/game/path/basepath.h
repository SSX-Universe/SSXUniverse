// Copied from SSX 3 (the decomp's src/path/basepath.h).
#ifndef PATH_BASEPATH_H
#define PATH_BASEPATH_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

// What happens at a point along a path (PSP values).
enum tPathEventType {
    PE_Null = 0,
    PE_FinishLine = 1,
    PE_Lap = 2,
    PE_Start = 3,
    PE_Shortcut = 4,
    PE_ShortcutOut = 5,
    PE_NearlyDone = 6,
    PE_OutOfGate = 7,
    PE_Tunnel = 8,
    PE_HalfWayPoint = 9,
    PE_End = 10,
    PE_Chapter = 11,
    PE_ResetZoneStart = 12,
    PE_DisableReset = 13,
    PE_ResetZoneEnd = 14,
    PE_Railslide = 15,
    PE_Jump = 16,
    PE_SpeedZone = 17,
    PE_UserFork = 18,
    PE_BoardPress = 19,
    PE_Fork = 20,
    PE_Num = 21,
};

// An event on a path. Size 0x10.
struct tPathEventNode {
    /* 0x0 */ tPathEventType Type;
    /* 0x4 */ int Arg;
    /* 0x8 */ float ParamStart;
    /* 0xC */ float ParamEnd;
};

// The ID each event type has in the path data.
extern int kEventTypeToUID[PE_Num];

// A path through the track. Only the members used by decompiled code are declared.
class cPath {
public:
    // PSP name and signature.
    float intersectPath(const t4Vector& pos, t4Vector& point, float& dist, bool unknown) const;
    float intersectPath(const t4Vector& pos, t4Vector& point, float& dist, struct tPathIntersectInfo& info,
                        bool unknown) const;
    // One segment of the path: its direction and length. Size 0x10.
    struct tPathNode {
        /* 0x00 */ t3Vector Dir;
        /* 0x0C */ float Len;
    };

    // Reads the path from its data; returns the bytes used.
    int initPath(char* data);
    void populateNode(char* data, tPathNode* node);
    void populateEvent(char* data, tPathEventNode* node);

    // cAIPath's vtable (0x00481478) has four slots; their functions aren't named yet.
    // Collects the events between two distances along the path; returns how many.
    virtual int getEventsInRange(float start, float end, tPathEventNode* events, int maxEvents);
    // Whether a fork event lies between two distances along the path.
    virtual bool isForkInPath(float start, float end);
    virtual void populateDataWithDefaults(); // called before the data is read
    virtual void populateData(char* data, int type, int size); // reads one extra block of the data

    // The direction of travel at a distance along the path.
    t4Vector getPathHeading(float distance);

    // The position at a distance along the path (the PSP's second argument is a flag it may set).
    t4Vector getPathPos(float distance, bool* flag) const;

    t4Vector getStart() const;

    // The sum of the segments' lengths.
    float getLength() const;

    // How far position is from the path's bounds along the worst axis, 0 inside them.
    float getProximity(const t4Vector& position) const;

    // Whether the path's bounds reach into a box (compared in x and y only).
    bool isPathInBox(const t3Vector& boxMin, const t3Vector& boxMax) const;

    tPathEventNode* getAllEvents();
    int getNumEvents() const;

    /* 0x00 */ int NumEvents;
    /* 0x04 */ tPathEventNode* Events;
    /* 0x08 */ int NumNodes;
    /* 0x0C */ t3Vector Start;
    /* 0x18 */ tPathNode* Nodes;
    /* 0x1C */ t3Vector MinBound;
    /* 0x28 */ t3Vector MaxBound;
    /* 0x34 */ // vtable pointer
};

// A 16-byte record found by its first word, or its first two (the two findKeyedRecord overloads in basepath.cpp). The real name isn't
// known.
struct tKeyedRecord {
    /* 0x0 */ int Key0;
    /* 0x4 */ int Key1;
    /* 0x8 */ int Unknown08;
    /* 0xC */ int Unknown0C;
};

// A count, then the records (the real name isn't known).
struct tKeyedRecordList {
    /* 0x0 */ int Count;
    /* 0x4 */ tKeyedRecord* Records;
};

} // namespace ssx::online::ssx3::game

#endif /* PATH_BASEPATH_H */
