// Copied from SSX Tricky's decomp (object/railmannode.h): changed only to run in SSX Online (// ONLINE:), drawing left to pose, scroll, look and grid.
#ifndef OBJECT_RAILMANNODE_H
#define OBJECT_RAILMANNODE_H

#include "render/particle.h"
#include "bx/bxutil.h"
#include "object/counternode.h"
#include "object/courseplay.h"
#include "object/rigidbody.h"

namespace ssx::online::tricky::game {
// Descriptive names: how long a boost lasts. With any other type it goes on while a rider touches it.
enum tBoostType { kBoost_Stays = 0, kBoost_Timed = 1 };

enum { HIT_DELAY_TICKS = 30 };
enum tMeshAnimType { kMeshAnim_ReturnsOnLoseFocus = 1 };
enum tRailFlags { RAIL_ON = 0x1 }; // it can be ridden
enum { RAIL_START_SHIFT = 16, RAIL_START_FLAGS = 0xFFFF0000 };

struct tRailInfo {
    int Rail; // ONLINE: an int
    int IsOn;
};

struct tSplineRecord;
// Descriptive name: returns a rail, one of the course's splines, by its index.
tSplineRecord* getRail(cCourseRefMan* man, int id);

inline t4Vector operator-(const t4Vector& a) { return -1.0f * a; }

// What a roller node writes to the replay.
class cRollerNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ float KineticEnergy; // smoothed
    /* 0x0C */ float Mass;
    /* 0x10 */ float Elast;
    /* 0x14 */ float ViscousDrag;
    /* 0x18 */ float ContactElastic;
    /* 0x1C */ float ContactFriction;
    /* 0x20 */ float StopContactSpeed;
    /* 0x24 */ float Life; // seconds since it started to roll; it stops at 10
    /* 0x28 */ float HitFrequency; // goes up with each hit on the ground or on an instance, and dies away
    /* 0x30 */ t4Vector StateUnknown30; // always 0, and nothing reads it
    /* 0x40 */ t3Matrix InvBodyMOI;
    /* 0x70 */ t4Vector COMOffset; // the centre of mass, from the instance's origin
    /* 0x80 */ int IsIdle; // it lies still
};

// What a roller starts with to roll.
struct tMakeRollerData : tMakeNodeData {
    /* 0x0C */ float Mass;
    /* 0x10 */ float Elast;
    /* 0x14 */ int Unknown14; // nothing reads it; in this place SSX 3 has the friction
    /* 0x18 */ float VelocityX; // with no velocity the hit sets it off
    /* 0x1C */ float VelocityY;
    /* 0x20 */ float VelocityZ;
};

// An instance that rolls away when it is hit, as barrels and signs do.
class cRollerNode : public cControllerNode, public cRigidBody, private cRollerNodeState {
public:
    cRollerNode(const int bucket, tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* collide,
                const tIntersectInfo* end, tMakeRollerData* data);
    virtual ~cRollerNode();
    virtual void update();
    virtual int pose(t4Matrix* meshes);
    void expire(const bool runscript);
    virtual void loseFocus() { delete this; }
    cBallTree* getSphereTree() { return &SphTree; }
    float getMass() { return Mass; }
    float getElast() { return Elast; }
    virtual int isIdle() { return IsIdle; }
    virtual void goIdle() { IsIdle = 1; }
    virtual void wakeUp() { IsIdle = 0; }
    // Descriptive name: sends the object off with a velocity, spinning.
    void launch(t4Vector& velocity);
    // A rider hit it and sets it off.
    void Collision(const tCollideInfo* info, const tIntersectInfo* intersect);
    tPose getBodyPose();                      // where the instance is
    void updateMOI(); // turns the inverse inertia with the body
    void translateMe(const t4Vector& offset); // moves the body, its spheres and its box
    void collide();                       // the hits with the terrain and the instances
    // Descriptive name: bounces off another instance, and tells its node about the hit.
    void collideNode(cControllerNode* node);
    // Descriptive name: starts it rolling: takes its energy and runs the instance's script.
    void startRolling(cBoarder* rider); // 0 when no rider did it
    // Descriptive name: bounces off another roller node and sets that one off.
    void collideRoller(cRollerNode* other);

    /* 0x150 */ cBallTree SphTree; // its collision spheres
    /* 0x2A0 */ t4Vector BoxMin; // the box around them
    /* 0x2B0 */ t4Vector BoxMax;
};

// What a timer node writes to the replay.
class cTimerNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Life; // ticks until it expires
    /* 0x0C */ int Time; // ticks until the script runs
};

// What a script asks for to make a timer node.
struct tMakeTimerData : tMakeNodeData {
    /* 0x0C */ float Life; // seconds
    /* 0x10 */ float Time; // seconds
};

// Runs the instance's script when a time is up.
class cTimerNode : public cControllerNode, private cTimerNodeState {
public:
    virtual ~cTimerNode() {}
    cTimerNode(const int bucket, tInstanceRecord* inst, tMakeTimerData* data);
    void update();
    void loseFocus();
    void expire(const bool runscript);
    void signal(int signal, float arg);
};

// What a rail node writes to the replay.
class cRailNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int StateRail; // the id of the rail it switches (-1 for none)
    /* 0x0C */ int StateTime; // timer ticks until it expires
    /* 0x10 */ bool StateEnable; // whether it switches the rail on or off
};

// What a script asks for to make a rail node.
struct tMakeRailData : tMakeNodeData {
    /* 0x0C */ short Rail;
    /* 0x10 */ int Enable;
    /* 0x14 */ float Time; // seconds
};

// Switches a rail on or off, and gives it its own state back in the end.
class cRailNode : public cControllerNode, private cRailNodeState {
public:
    cRailNode(const int bucket, tInstanceRecord* inst, tMakeRailData* data);
    virtual ~cRailNode();
    void update();
    virtual int pose(t4Matrix* meshes) { return -1; } // ONLINE: nothing draws it
    void loseFocus();
    void expire(const bool runscript);
    void signal(int signal, float arg);
    // Descriptive name: turns the rail on.
    void enableRail();
    // Descriptive name: turns the rail off.
    void disableRail();
};

// What a boost node writes to the replay.
class cBoostNodeState : public cReplayRecordHeader {
public:
    /* 0x10 */ t4Vector Boost; // the direction it pushes
    /* 0x20 */ float MaxSpeed; // no faster than this along the push
    /* 0x24 */ float Drag; // how fast it gets a rider there
    /* 0x28 */ int BoostTime; // ticks
    /* 0x2C */ int Time; // the ticks left of it
    /* 0x30 */ int Type; // a tBoostType
};

// What a script asks for to make a boost node.
struct tMakeBoostData : tMakeNodeData {
    /* 0x0C */ short Type; // a tBoostType
    /* 0x10 */ float BoostTime; // seconds
    /* 0x14 */ float Drag;
    /* 0x18 */ float MaxSpeed; // in metres a second
    /* 0x1C */ float BoostX;
    /* 0x20 */ float BoostY;
    /* 0x24 */ float BoostZ;
};

// Pushes the riders who touch the instance.
class cBoostNode : public cControllerNode, public cBoostNodeState {
public:
    cBoostNode(const int bucket, const int type, tInstanceRecord* inst, tMakeBoostData* data);
    ~cBoostNode();
    void signal(int signal, float arg);
    virtual void applyBoost(cBoarder* rider);
    virtual void boostStart() {}
    virtual void boostEnd() {}
    virtual void update();

    /* 0x70 */ cBroadPhaseBox OverlapBox;
};

// What a lap boost node writes to the replay.
class cLapBoostNodeState : public cReplayRecordHeader {
public:
    /* 0x10 */ t4Vector Boost; // the direction it pushes
    /* 0x20 */ float StateMaxSpeed;
    /* 0x24 */ float StateDrag;
    /* 0x28 */ std::vector<int> LapsLeft; // ONLINE: as many as there are riders; // for each rider; -1 once the last lap's boost is over
    /* 0x34 */ std::vector<int> IsBoosted; // whether each rider was pulled to the middle
};

// What a script asks for to make a lap boost node.
struct tMakeLapBoostData : tMakeNodeData {
    /* 0x0C */ float Drag;
    /* 0x10 */ float MaxSpeed; // in metres a second
    /* 0x14 */ float BoostX;
    /* 0x18 */ float BoostY;
    /* 0x1C */ float BoostZ;
};

// Carries the riders over the lap line.
class cLapBoostNode : public cControllerNode, private cLapBoostNodeState {
public:
    cLapBoostNode(const int bucket, tInstanceRecord* inst, tMakeLapBoostData* data);
    ~cLapBoostNode();
    void expire(const bool runscript);
    virtual void loseFocus();
    virtual void update();

    /* 0x70 */ cBroadPhaseBox OverlapBox;
};

// What a random boost node writes to the replay.
class cRandomBoostNodeState : public cReplayRecordHeader {
public:
    /* 0x10 */ t4Vector OtherBoost; // the push lies between this one and Boost
    /* 0x20 */ std::vector<t4Vector> Directions; // the one picked for each rider
    /* 0x80 */ std::vector<char> IsTouching; // whether each rider is in the node
};

// What a script asks for to make a random boost node.
struct tMakeRandomBoostData : tMakeBoostData {
    /* 0x28 */ float OtherBoostX;
    /* 0x2C */ float OtherBoostY;
    /* 0x30 */ float OtherBoostZ;
};

// A boost in a random direction, another one for each rider.
class cRandomBoostNode : public cBoostNode, private cRandomBoostNodeState {
public:
    virtual ~cRandomBoostNode() {}
    cRandomBoostNode(const int bucket, tInstanceRecord* inst, tMakeRandomBoostData* data);
    virtual void boostStart();
    virtual void boostEnd();
    virtual void applyBoost(cBoarder* rider);
};

// Descriptive names: how a rider entered the tube of a lap boost node.
enum tTubeEnd {
    kTubeEnd_Low = 0,
    kTubeEnd_HighBehind = 1, // more than 10 m above its floor, behind its middle
    kTubeEnd_HighInFront = 2,
};

// What a tube-end boost node writes to the replay.
class cTubeEndBoostNodeState : public cReplayRecordHeader {
public:
    /* 0x10 */ t4Vector EndBoosts[3]; // the push for each tTubeEnd
    /* 0x40 */ std::vector<t4Vector> Directions; // ONLINE: as many as there are riders; // each rider's
    /* 0xA0 */ float EndSpeeds[3];
    /* 0xAC */ std::vector<char> IsTouching; // // whether each rider is in the node
};

// What a script asks for to make a tube-end boost node.
struct tMakeTubeEndBoostData : tMakeBoostData {
    /* 0x28 */ float EndBoosts[3][3]; // X, Y and Z for each tTubeEnd
    /* 0x4C */ float EndSpeeds[3]; // in metres a second
};

// The boost out of the tube, by how the rider entered it.
class cTubeEndBoostNode : public cBoostNode, private cTubeEndBoostNodeState {
public:
    virtual ~cTubeEndBoostNode() {}
    cTubeEndBoostNode(const int bucket, tInstanceRecord* inst, tMakeTubeEndBoostData* data);
    virtual void boostStart();
    virtual void boostEnd();
    virtual void applyBoost(cBoarder* rider);
};

// What a Z boost node writes to the replay.
class cZBoostNodeState : public cReplayRecordHeader {
public:
    /* 0x10 */ t4Vector Boost; // the direction it pushes
    /* 0x20 */ float StateMaxSpeed;
    /* 0x24 */ float StateDrag;
    /* 0x28 */ char StateUnknown28[4]; // nothing uses it
    /* 0x2C */ float Height; // where it lifts the riders to
    /* 0x30 */ float Tolerance; // from this far below on they are put at the height
    /* 0x34 */ std::vector<char> IsLifted; // // whether each rider is being lifted
};

// What a script asks for to make a Z boost node.
struct tMakeZBoostData : tMakeNodeData {
    /* 0x0C */ float Drag;
    /* 0x10 */ float MaxSpeed; // in metres a second
    /* 0x14 */ float BoostX;
    /* 0x18 */ float BoostY;
    /* 0x1C */ float BoostZ;
    /* 0x20 */ float Height;
    /* 0x24 */ float Tolerance;
};

// Lifts the riders who touch the instance to a height.
class cZBoostNode : public cControllerNode, private cZBoostNodeState {
public:
    cZBoostNode(const int bucket, tInstanceRecord* inst, tMakeZBoostData* data);
    ~cZBoostNode();
    virtual void update();

    /* 0x70 */ cBroadPhaseBox OverlapBox;
};

// What a UV scroll node writes to the replay.
class cUVScrollNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Type; // a tUVScrollType
    /* 0x0C */ int Life; // ticks until it expires
    /* 0x10 */ t2Vector UV; // how far it has scrolled
    /* 0x18 */ float Time; // seconds since it last started or stopped
    /* 0x1C */ bool On; // whether it is scrolling
    /* 0x20 */ int ScriptDelay; // ticks until a hit starts the script again
};

// What a script asks for to make a UV scroll node.
struct tMakeUVScrollData : tMakeNodeData {
    /* 0x0C */ int Type; // a tUVScrollType
    /* 0x10 */ float ScrollU;
    /* 0x14 */ float ScrollV;
    /* 0x18 */ float TimeOn;
    /* 0x1C */ float TimeOff;
    /* 0x20 */ float Life; // seconds
};

// Descriptive names: how a texture scrolls.
enum tUVScrollType {
    kUVScroll_Smooth = 1, // back and forth, speeding up and slowing down
    kUVScroll_BackAndForth = 2, // it turns round each time; any other type goes on the same way
};

// Scrolls the textures of an instance.
class cUVScrollNode : public cControllerNode, private cUVScrollNodeState {
public:
    cUVScrollNode(const int bucket, const int type, tInstanceRecord* inst, tMakeUVScrollData* data);
    virtual ~cUVScrollNode() {}
    virtual void onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    virtual void update();
    // Descriptive name: takes the scroll speeds and times from the script data.
    void readScrollData();
    virtual bool scroll(t2Vector* uv) const; // ONLINE: render. Each instance scrolls by itself, though they share models
    void signal(int signal, float arg);

    /* 0x50 */ tMakeUVScrollData* ScrollData;
    /* 0x54 */ t2Vector UVScroll; // the speed
    /* 0x5C */ float TimeOn; // seconds
    /* 0x60 */ float TimeOff;
};

// Descriptive names: when the next texture comes.
enum tTexFlipType {
    kTexFlip_Even = 0, // after the same time each
    kTexFlip_Wait = 1, // after a random time; goes on as a flicker
    kTexFlip_Flicker = 2, // after six frames; goes on as a wait
};

// Flips through the textures of an instance.
// ONLINE: only which one it is at: the engine has a flipbook for it.
class cTexFlip {
public:
    cTexFlip();
    void init(tInstanceRecord* inst, int texIndex);
    int getNumTextures() const { return NumTexFlipMaterials; }
    // Descriptive name: picks the texture to show, a random one for a negative index.
    void setTexIndex(int index);

    int TexIndex;
    int NumTexFlipMaterials; // how many textures the flip has
};

// What a script asks for to make a texture flip node.
struct tMakeTexFlipData : tMakeNodeData {
    /* 0x0C */ int StartId; // below zero for a random one; -2 to pick them all at random
    /* 0x10 */ int Dir;
    /* 0x14 */ float Speed; // textures a second
    /* 0x18 */ float Life; // seconds
    /* 0x1C */ int Type; // a tTexFlipType
};

// What a UV scroll and texture flip node writes to the replay.
class cUVScrollTexFlipNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int FlipType; // a tTexFlipType
    /* 0x0C */ int FlipDir; // 0 for forwards
    /* 0x10 */ int TexIndex;
    /* 0x14 */ float FlipTime; // the next texture comes at 1
    /* 0x18 */ float FlipSpeed; // textures a tick
    /* 0x1C */ float BaseFlipSpeed; // the speed the script asked for
    /* 0x20 */ int IsRandom; // each texture is picked at random
};

// What a script asks for to make one that scrolls and flips.
struct tMakeUVScrollTexFlipData : tMakeUVScrollData {
    /* 0x24 */ int StartId; // below zero for a random one; -2 to pick them all at random
    /* 0x28 */ float FlipSpeed; // textures a second
    /* 0x2C */ int FlipType;
    /* 0x30 */ int FlipDir;
};

// Scrolls and flips the textures of an instance.
class cUVScrollTexFlipNode : private cUVScrollTexFlipNodeState, public cUVScrollNode {
public:
    virtual ~cUVScrollTexFlipNode() {}
    virtual void update();
    virtual int picture() const { return TexFlip.TexIndex; } // ONLINE:
    void signal(int signal, float arg);
    cUVScrollTexFlipNode(const int bucket, tInstanceRecord* inst, tMakeUVScrollTexFlipData* data);

    cTexFlip TexFlip;
};

// What a cracked node writes to the replay.
class cCrackedNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Life; // ticks until it expires
    /* 0x0C */ int HitDelay; // ticks until the next hit counts
    /* 0x10 */ float Strength; // it breaks at 0
};

// What a script asks for to make a cracked node.
struct tMakeCrackedData : tMakeNodeData {
    /* 0x0C */ float Time; // seconds
    /* 0x10 */ float Strength; // in km/h of the hits it takes
};

// Cracked ice that breaks when the riders have hit it hard enough.
class cCrackedNode : public cControllerNode, private cCrackedNodeState {
public:
    cCrackedNode(const int bucket, tInstanceRecord* inst, tMakeCrackedData* data, const tCollideInfo* collide);
    virtual ~cCrackedNode() {}
    virtual void update();
    virtual int pose(t4Matrix* meshes);
    virtual void onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    // Descriptive name: wears the ice out by the force of a hit.
    void applyHit(const tCollideInfo* collide);
    void signal(int signal, float arg);
    void expire(const bool runscript);
    void loseFocus();
    virtual int picture() const { return TexFlip.TexIndex; } // ONLINE:

    cTexFlip TexFlip;
};

// What a script asks for to make a debounce node.
struct tMakeDebounceData : tMakeNodeData {
    /* 0x0C */ float Time;
};

// Keeps an instance from being hit again for a while.
class cDebounceNode : public cControllerNode {
public:
    virtual ~cDebounceNode() {}
    cDebounceNode(const int bucket, tInstanceRecord* inst, const tMakeDebounceData* data);
    void update();
    void loseFocus();
    void expire(const bool runscript);

    /* 0x2C */ int Life; // timer ticks left; expires at 0
};

// What a mesh animation node writes to the replay.
class cMeshAnimNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int StateLife; // ticks left
};

// What a script asks for to throw an instance's meshes about.
struct tMakeMeshAnimData : tMakeNodeData {
    /* 0x0C */ int Type;
    /* 0x10 */ float Drag; // how much of gravity pulls the meshes down
    /* 0x14 */ float Life; // seconds
    /* 0x18 */ float VelX;
    /* 0x1C */ float VelY;
    /* 0x20 */ float VelZ;
    /* 0x24 */ float DisperseX;
    /* 0x28 */ float DisperseY;
    /* 0x2C */ float DisperseZ;
    /* 0x30 */ float VelScale;
};
// Throws the meshes of an instance about, as pieces of something broken.
class cMeshAnimNode : public cControllerNode, private cMeshAnimNodeState {
public:
    cMeshAnimNode(const int bucket, tInstanceRecord* inst, tMakeMeshAnimData* data, const tCollideInfo* collide,
                  cControllerNode* parent);
    virtual ~cMeshAnimNode();
    virtual void update();
    virtual int pose(t4Matrix* meshes);
    void loseFocus();
    void init();

    /* 0x038 */ tquat Qrot[MAX_MODEL_MESHES]; // the rotation of each mesh
    /* 0x1C0 */ t4Vector Axis[MAX_MODEL_MESHES]; // what it spins about
    /* 0x340 */ float Angle[MAX_MODEL_MESHES]; // how far it spins each tick, in radians
    /* 0x3A0 */ t4Vector Disperse;
    /* 0x3B0 */ t4Vector InitVel;
    /* 0x3C0 */ t4Vector Pos[MAX_MODEL_MESHES];
    /* 0x540 */ t4Vector Vel[MAX_MODEL_MESHES]; // per tick
    /* 0x6C0 */ t4Matrix* LightPlace; // where its light is taken, if not at the instance; always 0
    /* 0x6C4 */ int Type; // a tMeshAnimType
    /* 0x6C8 */ float Drag;
    /* 0x6CC */ int MeshActive; // whether the meshes still move and draw
    /* 0x6D0 */ int WasInView; // set once it has been in view; always drawn from then on
};

// What a trick trigger node writes to the replay.
class cTrickTriggerNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int StateUnknown08; // from the script's data; nothing reads it
    /* 0x0C */ int PointsNeeded;
    /* 0x10 */ int StartPoints; // what the rider had when the node was made
    /* 0x14 */ int RiderIndex;
    /* 0x18 */ int StateUnknown18; // nothing uses it
    /* 0x1C */ int Life; // ticks until it expires once the script ran
};

// What a script asks for to make a trick trigger node.
struct tMakeTrickTriggerData : tMakeNodeData {
    /* 0x0C */ short Unknown0C; // only copied into the node
    /* 0x10 */ int PointsNeeded;
    /* 0x14 */ float Time; // seconds
};

// Runs the instance's script when a rider lands inside it with enough points.
class cTrickTriggerNode : public cControllerNode, public cTrickTriggerNodeState {
public:
    cTrickTriggerNode(const int bucket, tInstanceRecord* inst, tMakeTrickTriggerData* data, cBoarder* rider);
    ~cTrickTriggerNode();
    virtual void update();

    /* 0x4C */ cBoarder* Rider; // 0 once the script ran
    /* 0x50 */ cBroadPhaseBox OverlapBox;
};

// Descriptive names: the size of the grids that fences and flags are drawn as.
enum { GRID_COLUMNS = 8, GRID_ROWS = 2, GRID_VERTICES = GRID_COLUMNS * GRID_ROWS };
// Descriptive name: how many ticks the wave takes from one fence to the next.
enum { FENCE_WAVE_TICKS = 4 };
// Descriptive names: what of a fence bends; only its top row for the others.
enum tFenceType { kFence_BothRows = 1 };

// What a texture flip node writes to the replay.
class cTexFlipNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Type; // a tTexFlipType
    /* 0x0C */ int Life; // ticks until it expires
    /* 0x10 */ float Time; // the next texture comes at 1
    /* 0x14 */ float Speed; // textures a tick
    /* 0x18 */ float BaseSpeed; // the speed the script asked for
    /* 0x1C */ int TexIndex;
    /* 0x20 */ int Dir; // 0 for forwards
    /* 0x24 */ int ScriptDelay; // ticks until a hit starts the script again
    /* 0x28 */ int IsRandom; // each texture is picked at random
};

// Flips through the textures of an instance.
class cTexFlipNode : public cControllerNode, private cTexFlipNodeState {
public:
    virtual ~cTexFlipNode() {}
    virtual void onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    cTexFlipNode(const int bucket, tInstanceRecord* inst, tMakeTexFlipData* data);
    virtual void update();
    virtual int pose(t4Matrix* meshes) { return IsShown ? 0 : -1; } // ONLINE:
    virtual int picture() const { return TexFlip.TexIndex; } // ONLINE:
    void signal(int signal, float arg);

    cTexFlip TexFlip;
    bool IsShown;
};

// What a fence node writes to the replay.
class cFenceNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ float Force;
    /* 0x0C */ float ForceMax;
    /* 0x10 */ float ForceStep;
    /* 0x14 */ int NextPropTime; // timer ticks until the wave reaches the next fence
    /* 0x18 */ int PrevPropTime;
};

// What a script asks for to make a fence node.
struct tMakeFenceData : tMakeNodeData {
    /* 0x0C */ int Type;
    /* 0x10 */ float Flexibility;
};

// Bends a fence that something hit; the wave goes on through the fences next to it.
class cFenceNode : public cControllerNode, private cFenceNodeState {
public:
    virtual ~cFenceNode() {}
    cFenceNode(const int bucket, tInstanceRecord* inst, tMakeFenceData* data, const tCollideInfo* collide);
    cFenceNode(const int bucket, tInstanceRecord* inst, tMakeFenceData* data, bool next, float force);
    void setupFence();
    void update();
    void makeNeighbour(tInstanceRecord* pInst, bool bNext);
    void neighbourCollide(bool bNext, float force);
    void updateGrid();
    virtual int pose(t4Matrix* meshes) { return GridMesh ? -1 : 0; } // ONLINE:
    virtual int grid(t4Vector* verts) const; // ONLINE: render
    virtual void onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    void setForce(float force);

    /* 0x48 */ int Type; // a tFenceType
    /* 0x4C */ float Flexibility;
    /* 0x50 */ tMakeFenceData* FenceData;
    /* 0x54 */ bool GridMesh; // ONLINE: whether it has one, which is Bent
    /* 0x58 */ t3Vector Verts[GRID_VERTICES]; // the grid's vertices
    t3Vector Bent[GRID_VERTICES]; // ONLINE: where they are now
    /* 0x198 */ t3Vector GridNormal; // the grid's normal
    /* 0x1A4 */ t3Vector DrawScale; // the scale it is drawn with
    /* 0x1B0 */ tInstanceRecord* NextInstance;
    /* 0x1B4 */ tInstanceRecord* PrevInstance;
};

// What a script asks for to make particles.
struct tMakeParticleData : tMakeNodeData, tParticleData {
};

// Particles that belong to an instance and not to its script.
class cEmitterNode : public cBxTypeObjNode {
public:
    cEmitterNode(const int bucket, tInstanceRecord* inst, tMakeParticleData* data);
    virtual void update();

    tInstanceRecord* Instance;
    tNodeEffect Effect;
};

// Particles as the node of an instance.
class cParticleNode : public cControllerNode {
public:
    cParticleNode(const int bucket, tInstanceRecord* inst, tMakeParticleData* data);
    void update();
    void signal(int signal, float arg);

    tNodeEffect Effect;
};

// Particles where a rider hit an instance.
class cCollideEmitterNode : public cBxTypeObjNode {
public:
    cCollideEmitterNode(const int bucket, tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* collide,
                        tMakeParticleData* data);
    virtual ~cCollideEmitterNode();
    virtual void update();

    tInstanceRecord* Instance;
    int RiderIndex;
    tNodeEffect Effect;
};
bool canAddEmitter(cBoarder* rider);

// What a script asks for to make a flag.
struct tMakeFlagData : tMakeNodeData {
    /* 0x0C */ int Type;
    /* 0x10 */ float WaveSpeed; // waves per second; -60 for a random value
    /* 0x14 */ float WaveHeight; // the wave's height; -1 for a random value
    /* 0x18 */ float Time; // in seconds
};

// What a flag node writes to the replay.
class cFlagNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Life; // ticks until it expires
};

// Waves a flag.
class cFlagNode : public cControllerNode, private cFlagNodeState {
public:
    virtual ~cFlagNode() {}
    cFlagNode(const int bucket, tInstanceRecord* inst, tMakeFlagData* data);
    void update();
    // Descriptive name: reads the wave from the script data and builds the flag's grid.
    void setupFlag();
    // Descriptive name: bends the flag's grid into a wave that grows towards the free end.
    void updateGrid(t3Vector* verts) const; // ONLINE: into verts, for grid
    virtual int pose(t4Matrix* meshes) { return GridMesh ? -1 : 0; } // ONLINE:
    virtual int grid(t4Vector* verts) const; // ONLINE: render

    /* 0x38 */ int Type; // from the script data: 0 when the first column is the fixed one
    /* 0x3C */ float PhaseStep; // added to the phase each tick
    /* 0x40 */ float WaveHeight;
    /* 0x44 */ float Phase; // the wave's, 0 to 1
    /* 0x48 */ tMakeFlagData* FlagData;
    /* 0x4C */ bool GridMesh; // ONLINE: whether it has one
    /* 0x50 */ t3Vector GridVertices[GRID_VERTICES]; // at rest
    /* 0x190 */ t3Vector DrawScale; // the scale it is drawn with
};

// What a script asks for to make a crowd box.
struct tMakeCrowdBoxData : tMakeNodeData {
    /* 0x0C */ int Unknown0C; // nothing reads it
    /* 0x10 */ int NumRows;
    /* 0x14 */ int NumColumns;
};

enum {
    NUM_CROWD_TEXTURES = 16,
    NUM_CROWD_ANIMS = 4,
    NUM_CROWD_ANIM_FRAMES = 16,
    MAX_CROWD_BLOCKS = 16, // people in one box
    MAX_CROWD_EXCITEMENT = 7,
};

// A block of spectators, who get more excited when a player near them makes the crowd louder.
// ONLINE: only which picture each of them shows: cCrowdBoxNode's, with random numbers of its own.
class cCrowdBox {
public:
    cCrowdBox(unsigned int seed, int excitement);
    // Descriptive name: goes on to the next pictures, 12 times a second.
    void updateMaterials();

    int Excitement;
    int AnimFrames[MAX_CROWD_BLOCKS];
    int Anims[MAX_CROWD_BLOCKS];
    int Materials[MAX_CROWD_BLOCKS]; // of data/textures/crowd.ssh

private:
    cRandom Random;
};

// A block of spectators.
// ONLINE: which pictures they show is worked out before (cCrowdBox), as nothing hears how loud the crowd is.
class cCrowdBoxNode : public cControllerNode {
public:
    virtual ~cCrowdBoxNode() {}
    cCrowdBoxNode(const int bucket, tInstanceRecord* inst, tMakeCrowdBoxData* data);
    virtual int look() const { return kLook_Crowd; }
    virtual int picture() const { return -1; }
};

// Plays the course's movie on an instance, a video screen.
// ONLINE: the engine has a flipbook of it (courseMovie names it), which turns by the course's time.
class cMovieNode : public cControllerNode {
public:
    cMovieNode(const int bucket, tInstanceRecord* inst, tMakeNodeData* data); // data is unused, but it is passed
    virtual int look() const { return kLook_Movie; }
    virtual int picture() const { return -1; }
};

// Keeps which rails are on, for the replay.
class cRailManNode : public cBxSortObjNode {
public:
    cRailManNode(const int bucket);
    virtual ~cRailManNode();
    // Descriptive name: turns a rail on or off, as its record says.
    void applyRailState(int index);
    static void addRail(int id, int enable);

    std::vector<tRailInfo> RailInfo; // ONLINE: as many as are switched
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_RAILMANNODE_H */
