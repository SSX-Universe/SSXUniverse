// Copied from SSX Tricky's decomp (object/splinepathnode.h; the path itself is one of the course's cables, drawn by the engine): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_SPLINEPATHNODE_H
#define OBJECT_SPLINEPATHNODE_H

#include "object/counternode.h"
#include "object/courseplay.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::game {


// Descriptive names: what happens at the end of the path.
enum tSplinePathEnd {
    kSplinePathEnd_Done = 0,
    kSplinePathEnd_Restart = 1, // anything but the other three
    kSplinePathEnd_TurnBack = 2,
    kSplinePathEnd_Stop = 3,
};

// Descriptive names: which angles follow the path.
enum tSplinePathTurn {
    kSplinePathTurn_Both = 0,
    kSplinePathTurn_Heading = 1,
    kSplinePathTurn_Pitch = 2,
    kSplinePathTurn_None = 3,
};

class cSplineSegment;

// Descriptive name: a place on one of the course's spline paths. The first three members go to the replay.
class cSplineCursor {
public:
    cSplineCursor() { Segment = 0; }
    ~cSplineCursor() {}
    void init(int index);
    // Descriptive name: Goes forward to the segment that holds the distance.
    cSplineSegment* findSegmentForward(float distance);
    // Descriptive name: Goes back to the segment that holds the distance.
    cSplineSegment* findSegmentBackward(float distance);
    void getPos(t4vect* position, t4vect* direction, float distance);
    float calcLength(); // the length of the whole path
    float getLength() const { return Length; }
    int getIndex() const { return Index; }

    /* 0x00 */ int StateSize;
    /* 0x04 */ int StateMarker;
    /* 0x08 */ int Index;
    /* 0x0C */ cSplineSegment* Segment; // the one last used
    /* 0x10 */ float Length;
};

// Where a copy of the model is on the path (the allocation is called "SplinePathModelPoses"). Size 0x20.
struct tSplinePathPose {
    /* 0x00 */ t4Vector Position;
    /* 0x10 */ t3Vector Rotation;
};

// What a spline path node writes to the replay. Size 0x3C.
class cSplinePathNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int NumPoses;
    /* 0x0C */ int EndMode; // a tSplinePathEnd
    /* 0x10 */ int TurnMode; // a tSplinePathTurn
    /* 0x18 */ int IsDone; // set at the end of the path with kSplinePathEnd_Done
    /* 0x1C */ float HeadingOffset; // in radians
    /* 0x20 */ float Spacing; // the distance between two copies
    /* 0x24 */ float Speed; // a tick
    /* 0x28 */ float Distance; // of the first copy from the start of the path
};

// Descriptive name: what a script gives to start one.
struct tSplinePathData : tMakeNodeData {
    /* 0x0C */ int Path; // the path's index
    /* 0x10 */ int EndMode; // a tSplinePathEnd
    /* 0x14 */ int TurnMode; // a tSplinePathTurn
    /* 0x18 */ int NumPoses;
    /* 0x1C */ float Speed; // in metres a second
    /* 0x20 */ float HeadingOffset; // in radians
    /* 0x24 */ int ShowPath;
    /* 0x28 */ float PathAlpha; // the colour the path is drawn in
    /* 0x2C */ float PathRed;
    /* 0x30 */ float PathGreen;
    /* 0x34 */ float PathBlue;
};

// Moves an instance, or copies of its model, along a spline path. Size 0xA0.
class cSplinePathNode : public cBxSortObjNode, private cSplinePathNodeState {
public:
    cSplinePathNode(int bucket, tInstanceRecord* inst, const tSplinePathData* data);
    virtual ~cSplinePathNode();
    static bool canMake(const tSplinePathData* data); // ONLINE: whether there is such a path, and a number of copies that makes sense
    virtual void update();
    // ONLINE: render: where the meshes of each copy are, one copy after another.
    void pose(std::vector<t4Matrix>* meshes) const;
    const tInstanceRecord* instance() const { return Instance; }
    int getNumPoses() const { return NumPoses; }
    // Descriptive name: puts every copy at its place on the path.
    void updatePoses(t4Vector* direction);
    // Descriptive name: puts one copy at a distance along the path.
    void updatePose(int index, t4Vector* direction, float distance);
    // Descriptive name: sets the speed so that the object keeps ahead of the leading player.
    void updateSpeed(t4Vector* direction);
    // Descriptive name: Sets the speed along the path.
    void setSpeed(float speed) { Speed = speed / 60.0f; } // in units a second

    /* 0x64 */ cSplineCursor Path;
    /* 0x78 */ tInstanceRecord* Instance;
    /* 0x7C */ std::vector<tSplinePathPose> Poses; // NumPoses of them
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_SPLINEPATHNODE_H */
