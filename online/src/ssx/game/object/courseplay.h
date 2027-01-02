// What the copied nodes of SSX (2000)'s course run in here, in place of the game around them (cAppMan, cGame, cBoarder and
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
#include "world/coursedata.h"

#include <vector>

namespace ssx::online::ssx1::game {

class cControllerNode;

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
    enum tKind { kReset, kPoints, kMultiplier, kBoost, kTime, kSpeedBoost, kTrickBoost, kUpright };
    tKind Kind;
    int Rider;
    float Amount;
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
    t4Vector Position;
    t4Vector Velocity;
    tBall Balls[9];
    t4Vector BoxMin;
    t4Vector BoxMax;

    void give(tGift::tKind kind, float amount);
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
    // The four corners of an instance that can bend, in the numbers its model has them in: the two of the edge that
    // moves, then the other's; and its normal (tFenceMesh::init). False for one that isn't such a patch.
    virtual bool quadOf(tInstanceRecord* inst, t3Vector* corners, t3Vector* normal) { return false; }
    // What an instance does can be heard: a sound of its own, or one that a script names.
    virtual void collisionSound(cBoarder* rider, tInstanceRecord* inst) {}
    virtual void worldSound(tInstanceRecord* inst, int sound) {}
};

class cCoursePlay {
public:
    // Puts the course's instances back as they start.
    // `awake`: of each thing, whether its part of the course is in use; `rails`: how many splines there are.
    cCoursePlay(cCourseData* course, size_t scriptBytes, const std::vector<tInstanceRecord*>& things, const std::vector<bool>& awake, int rails, cCourseGround* ground);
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
    int indexOf(const tInstanceRecord* inst) const { return inst->Number; }
    tInstanceRecord* getInstance(int index) const { return index >= 0 && index < static_cast<int>(Instances.size()) ? Instances[static_cast<size_t>(index)] : 0; }
    // The command at an offset of a script, 0 where the file has no whole one: nothing has checked the commands before.
    struct tScriptArgCommand* getCommand(const struct tScriptData* script, int offset) const;
    // A command can only be run while this says so: a damaged file must not keep the game busy for good.
    bool mayRun();

    cCourseData* Course;
    cCourseGround* Ground;
    std::vector<tInstanceRecord*> Instances;
    int NumRails;
    int Ticks = 0;
    std::vector<cControllerNode*> ActiveNodes; // of each instance
    cBucketMan Buckets;
    std::vector<cBoarder> Riders;
    std::vector<tGift> Gifts;
    int Deep = 0; // scripts running inside each other
    int Commands = 0; // run in this step
    // Before this game's own countdown would begin, when the event's game has a longer one: what counts how long something is
    // to be left alone, such as the wall behind a start gate that puts riders back, doesn't count yet.
    bool IsEarly = false;
    bool OnlyGives = false; // a script does nothing but what it gives its rider: the thing stays there for the others (Life::Collect)
    std::vector<void*> Graves; // the memory of deleted nodes, kept to the end of the step

private:
    void freeGraves();
    void resetRails();
    size_t ScriptBytes;
};

inline cControllerNode*& activeNode(tInstanceRecord* inst)
{
    return cCoursePlay::Playing->ActiveNodes[static_cast<size_t>(cCoursePlay::Playing->indexOf(inst))];
}

#define gCourseData (*cCoursePlay::Playing->Course)
#define gBucketMan (cCoursePlay::Playing->Buckets)

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_COURSEPLAY_H */
