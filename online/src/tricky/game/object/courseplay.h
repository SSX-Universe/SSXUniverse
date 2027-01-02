// What the copied nodes of SSX Tricky's course run in here, in place of the game around them (cAppMan, cGame, cBoarder and
// its overlap manager): one race's worth of nodes on one course, and what they need to know of the riders. This file and
// courseplay.cpp are SSX Online's own.
#ifndef OBJECT_COURSEPLAY_H
#define OBJECT_COURSEPLAY_H

#include "common.h"
#include "bx/bxobjnode.h"
#include "bx/bxutil.h"
#include "math/eamath.h"
#include "math/matrix3.h"
#include "object/instancerecord.h"
#include "object/objunknown346488.h"
#include "path/pathsys.h"

#include <vector>

namespace ssx::online::tricky::game {

class cControllerNode;
class cRailManNode;

// intersect/intersectinfo.h, without the ways to find a hit.
struct tCollideInfo {
    t4Vector Pos;
    t4Vector Direct; // the way it was moving
    t4Vector Reflect; // the normal of what was hit
    float Vel; // the speed: all of it or the part along the normal, which can be negative
};
struct tIntersectInfo {
    t4Vector Ipos;
    t4Vector Inorm;
    tInstanceRecord* Inst;
};


// What a node or a script did to a rider besides moving them: their own game decides what it makes of it.
struct tGift {
    enum tKind { kReset, kMoveTo, kPoints, kMultiplier, kBoost, kTime, kSpeedBoost, kTrickBoost, kShake, kUpright };
    tKind Kind;
    int Rider;
    float Amount;
    float Seconds;
    tInstanceRecord* Place;
};

// A rider as the nodes know them. What they do to Position and Velocity is given to who rides.
class cBoarder {
public:
    struct tBall {
        t4Vector Center;
        float Radius;
    };
    int AIIndex = 0;
    bool IsHere = false; // this machine moves them; nothing can be done to the others
    bool IsComputer = false;
    bool IsKnown = false;
    bool IsInAir = false;
    bool IsFallen = false; // MS_Wipeout
    bool IsGettingUp = false; // MS_WipeoutRecover
    bool IsCarried = false; // what pushes them now moves their body as they lie there, too (cWipeOutMotion::Body.setV)
    int Points = 0;
    int LapsLeft = 0; // 0 in the last one
    int TubeEnd = 0; // gTubeEnds: a tTubeEnd
    t4Vector Position;
    t4Vector Velocity;
    tBall Balls[9];
    t4Vector BoxMin;
    t4Vector BoxMax;

    void give(tGift::tKind kind, float amount, float seconds = 0.0f, tInstanceRecord* place = 0);
};

// A box that riders can be in. The game keeps lists of what touches what; here each node looks.
struct cBroadPhaseBox {
    t4Vector Min;
    t4Vector Max;
    void setBounds(const t3Vector* min, const t3Vector* max)
    {
        Min = t4Vector(*min, 1.0f);
        Max = t4Vector(*max, 1.0f);
    }
    bool touches(const cBoarder& rider) const;
};

// The spheres of a sphere tree (intersect/bxtree.h), as something that rolls has them.
class cBallTree {
public:
    // The first tree of an instance, or without one a ball as large as the instance.
    void load(tInstanceRecord* inst);
    void TransformAbs(const t4Matrix& matrix);
    void addOffset(const t4Vector& offset);
    // The deepest place where two trees meet; away points from the other one to this.
    bool IsTreeCollision(const cBallTree& other, t4Vector& away, t4Vector& ipos) const;
    // The same with a rider; away points from this to them.
    bool IsRiderTreeCollision(const cBoarder& rider, t4Vector& away, t4Vector& ipos) const;
    float GetRadius() const { return Radius; }
    const t3Vector& GetCenterOfMass() const { return CenterOfMass; }
    const t3Matrix& GetInvMomentOfInertia() const { return InvMomentOfInertia; }

    std::vector<cBoarder::tBall> Local;
    std::vector<cBoarder::tBall> Balls;
    t4Vector LocalCenter;
    t4Vector transCenter;
    float Radius = 0.0f;
    t3Vector CenterOfMass;
    t3Matrix InvMomentOfInertia;
};

// What the nodes ask of the course they are on: the engine's own ground.
class cCourseGround {
public:
    virtual ~cCourseGround() {}
    // How deep a rider is in an instance, 0 for not at all.
    virtual float riderIn(const cBoarder& rider, tInstanceRecord* inst, tIntersectInfo* info) = 0;
    // How deep something that rolls is in the terrain, or in what stands on it.
    virtual float ballsInTerrain(const cBallTree& tree, tIntersectInfo* info) = 0;
    virtual float ballsInThings(const cBallTree& tree, tIntersectInfo* info) = 0;
    // The corners of an instance that can bend, which is a quad (GetMeshQuad), and their normal.
    virtual bool quadOf(tInstanceRecord* inst, t3Vector* verts, t3Vector* normal) { return false; }
    // What an instance does can be heard: a sound of its own, or one that a script names.
    virtual void collisionSound(cBoarder* rider, tInstanceRecord* inst) {}
    virtual void worldSound(tInstanceRecord* inst, int sound) {}
};

class cCoursePlay {
public:
    // Puts the course's instances back as they start.
    cCoursePlay(cCourseData* course, size_t scriptBytes, cCourseGround* ground);
    ~cCoursePlay();
    cCoursePlay(const cCoursePlay&) = delete;
    cCoursePlay& operator=(const cCoursePlay&) = delete;

    // The one whose nodes run on this thread now: the copied code finds it here. Set by tEnter only.
    static thread_local cCoursePlay* Playing;
    struct tEnter {
        explicit tEnter(cCoursePlay& play) : Before(Playing) { Playing = &play; }
        ~tEnter() { Playing = Before; }
        cCoursePlay* Before;
    };

    // Whether a node was deleted in this step, such as by the script it has just run.
    bool isGone(const void* node) const;

    // One step, a 60th of a second.
    void update();
    int indexOf(const tInstanceRecord* inst) const { return static_cast<int>(inst - Instances); }
    tInstanceRecord* getInstance(int index) const { return index >= 0 && index < NumInstances ? Instances + index : 0; }
    // The command at an offset of a script, 0 where the file has no whole one: nothing has checked the commands before.
    struct tScriptArgCommand* getCommand(const struct tScriptData* script, int offset) const;
    int& numCollideEmitters(int rider)
    {
        if (static_cast<size_t>(rider) >= CollideEmitters.size()) {
            CollideEmitters.resize(static_cast<size_t>(rider) + 1);
        }
        return CollideEmitters[static_cast<size_t>(rider)];
    }
    // A command can only be run while this says so: a damaged file must not keep the game busy for good.
    bool mayRun();

    cCourseData* Course;
    cCourseGround* Ground;
    tInstanceRecord* Instances;
    int NumInstances;
    std::vector<cControllerNode*> ActiveNodes; // of each instance
    cBucketMan Buckets;
    std::vector<cBoarder> Riders;
    std::vector<tGift> Gifts;
    cRailManNode* RailMan = 0; // cRailManNode::ActiveNode
    int Deep = 0; // scripts running inside each other
    int Commands = 0; // run in this step
    // Before this game's own countdown would begin, when the event's game has a longer one: what counts how long something is
    // to be left alone, such as the wall behind a start gate that puts riders back, doesn't count yet.
    bool IsEarly = false;
    bool OnlyGives = false; // a script does nothing but what it gives its rider: the thing stays there for the others (Life::Collect)
    std::vector<int> CollideEmitters; // gNumCollideEmitters: of each rider
    std::vector<void*> Graves; // the memory of deleted nodes, kept to the end of the step

private:
    void freeGraves();
    size_t ScriptBytes;
};

inline cControllerNode*& activeNode(tInstanceRecord* inst)
{
    return cCoursePlay::Playing->ActiveNodes[static_cast<size_t>(cCoursePlay::Playing->indexOf(inst))];
}

#define gCourseData (*cCoursePlay::Playing->Course)
#define gBucketMan (cCoursePlay::Playing->Buckets)

} // namespace ssx::online::tricky::game

#endif /* OBJECT_COURSEPLAY_H */
