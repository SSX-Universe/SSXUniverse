// Copied from SSX (2000)'s decomp (object/railmannode.h): changed only to run in SSX Online (// ONLINE:) and set out as SSX Tricky's here (../tricky/game), drawing left to pose, scroll, look and grid.
#ifndef OBJECT_RAILMANNODE_H
#define OBJECT_RAILMANNODE_H

#include "render/particle.h"
#include "bx/bxutil.h"
#include "object/counternode.h"
#include "object/courseplay.h"
#include "object/rigidbody.h"

namespace ssx::online::ssx1::game {
// Descriptive names: how long a boost lasts. With any other type it goes on while a rider touches it.
enum tBoostType { kBoost_Stays = 0, kBoost_Timed = 1 };

enum { HIT_DELAY_TICKS = 30 };
struct tSplineRecord;
// Descriptive name: returns a rail, one of the course's splines, by its index. ONLINE: 0 for one that isn't there.
tSplineRecord* getRail(int id);

// Descriptive name: of a rail's flags, that it can be ridden.
enum tRailFlags { RAIL_ON = 0x1 };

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
    /* 0x08 */ float Mass;
    /* 0x0C */ float Elast;
    /* 0x10 */ int Unknown14; // nothing reads it; in this place SSX 3 has the friction
    /* 0x14 */ float VelocityX; // with no velocity the hit sets it off
    /* 0x18 */ float VelocityY;
    /* 0x1C */ float VelocityZ;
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
    /* 0x08 */ float Life; // seconds
    /* 0x0C */ float Time; // seconds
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
    /* 0x08 */ tInstanceId Rail; // only its place counts
    /* 0x0C */ int Enable;
    /* 0x10 */ float Time; // seconds
};

// Switches a rail on or off, and gives it its own state back in the end.
class cRailNode : public cControllerNode, private cRailNodeState {
public:
    cRailNode(const int bucket, tInstanceRecord* inst, tMakeRailData* data);
    virtual ~cRailNode();
    void update();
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
    /* 0x08 */ short Type; // a tBoostType
    /* 0x0C */ float BoostTime; // seconds
    /* 0x10 */ float Drag;
    /* 0x14 */ float MaxSpeed; // in metres a second
    /* 0x18 */ float BoostX;
    /* 0x1C */ float BoostY;
    /* 0x20 */ float BoostZ;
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
    /* 0x08 */ float Drag;
    /* 0x0C */ float MaxSpeed; // in metres a second
    /* 0x10 */ float BoostX;
    /* 0x14 */ float BoostY;
    /* 0x18 */ float BoostZ;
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
    /* 0x24 */ float OtherBoostX;
    /* 0x28 */ float OtherBoostY;
    /* 0x2C */ float OtherBoostZ;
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

// What a Z boost node writes to the replay.
class cZBoostNodeState : public cReplayRecordHeader {
public:
    /* 0x10 */ t4Vector Boost; // the direction it pushes
    /* 0x20 */ float StateMaxSpeed;
    /* 0x24 */ float StateDrag;
    /* 0x28 */ char StateUnknown28[4]; // nothing uses it
    /* 0x2C */ float Height; // where it lifts the riders to
    /* 0x34 */ std::vector<char> IsLifted; // // whether each rider is being lifted
};

// What a script asks for to make a Z boost node.
struct tMakeZBoostData : tMakeNodeData {
    /* 0x08 */ float Drag;
    /* 0x0C */ float MaxSpeed; // in metres a second
    /* 0x10 */ float BoostX;
    /* 0x14 */ float BoostY;
    /* 0x18 */ float BoostZ;
    /* 0x1C */ float Height;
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
};

// What a script asks for to make a UV scroll node.
struct tMakeUVScrollData : tMakeNodeData {
    /* 0x08 */ int Type; // a tUVScrollType
    /* 0x0C */ float ScrollU;
    /* 0x10 */ float ScrollV;
    /* 0x14 */ float TimeOn;
    /* 0x18 */ float TimeOff;
    /* 0x1C */ float Life; // seconds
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
    /* 0x08 */ int StartId; // below zero for a random one; -2 to pick them all at random
    /* 0x0C */ int Dir;
    /* 0x10 */ float Speed; // textures a second
    /* 0x14 */ float Life; // seconds
};

// What a UV scroll and texture flip node writes to the replay.
class cUVScrollTexFlipNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ float StateFlipTime; // the next texture comes at 1
    /* 0x0C */ float StateFlipRate; // textures a tick
    /* 0x10 */ int StateFlipTexture;
    /* 0x14 */ int StateFlipRandom; // each texture is picked at random
};

// What a script asks for to make one that scrolls and flips.
struct tMakeUVScrollTexFlipData : tMakeUVScrollData {
    /* 0x20 */ int StartId; // below zero for a random one; -2 to pick them all at random
    /* 0x24 */ float FlipSpeed; // textures a second
};

// Scrolls and flips the textures of an instance.
class cUVScrollTexFlipNode : private cUVScrollTexFlipNodeState, public cUVScrollNode {
public:
    virtual ~cUVScrollTexFlipNode() {}
    virtual void update();
    virtual int picture() const { return TexFlip.TexIndex; } // ONLINE:
    virtual bool scrollsOnlyFlips() const { return true; } // ONLINE: FlipMeshes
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
    /* 0x08 */ float Time; // seconds
    /* 0x0C */ float Strength; // in km/h of the hits it takes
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
    /* 0x08 */ float Time;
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
    /* 0x08 */ int Type;
    /* 0x0C */ float Drag; // how much of gravity pulls the meshes down
    /* 0x10 */ float Life; // seconds
    /* 0x14 */ float VelX;
    /* 0x18 */ float VelY;
    /* 0x1C */ float VelZ;
    /* 0x20 */ float DisperseX;
    /* 0x24 */ float DisperseY;
    /* 0x28 */ float DisperseZ;
    /* 0x2C */ float VelScale;
};
// Throws the meshes of an instance about, as pieces of something broken.
class cMeshAnimNode : public cControllerNode, private cMeshAnimNodeState {
public:
    cMeshAnimNode(const int bucket, tInstanceRecord* inst, tMakeMeshAnimData* data, const tCollideInfo* collide);
    virtual ~cMeshAnimNode() {}
    virtual void update();
    virtual int pose(t4Matrix* meshes);
    void loseFocus();
    void expire(const bool runscript);
    void init();

    /* 0x038 */ tquat Qrot[4]; // the rotations the meshes share
    /* 0x080 */ t4Vector Axis[4];
    /* 0x0C0 */ float Angle[4]; // how far each turns a tick, in radians
    /* 0x0D0 */ t4Vector Disperse;
    /* 0x0E0 */ t4Vector InitVel;
    // ONLINE: as many as there are meshes
    /* 0x0F0 */ std::vector<t4Vector> Pos; // how far each mesh has moved
    /* 0x2F0 */ std::vector<t4Vector> Center; // the middle of each mesh's box, which it turns about
    /* 0x4F0 */ std::vector<t4Vector> Vel; // per tick
    /* 0x6F0 */ std::vector<int> Rotation; // which of the rotations each has
    /* 0x770 */ int Type; // nothing reads it
    /* 0x6C8 */ float Drag;
    /* 0x6CC */ int MeshActive; // whether the meshes still move and draw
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
    /* 0x08 */ short Unknown0C; // only copied into the node
    /* 0x0C */ int PointsNeeded;
    /* 0x10 */ float Time; // seconds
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
enum { GRID_COLUMNS = 8, GRID_POINTS = 16, GRID_VERTICES = GRID_POINTS * 2 }; // half a wave, along an edge, both edges
// Descriptive name: how many ticks the wave takes from one fence to the next.
enum { FENCE_WAVE_TICKS = 4 };
// Descriptive names: what of a fence bends; only its top row for the others.
enum tFenceType { kFence_BothRows = 1 };

// What a texture flip node writes to the replay.
class cTexFlipNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int Life; // ticks until it expires
    /* 0x0C */ float Time; // the next texture comes at 1
    /* 0x10 */ float Speed; // textures a tick
    /* 0x14 */ int TexIndex;
    /* 0x18 */ int Dir; // 0 for forwards
    /* 0x1C */ int IsRandom; // each texture is picked at random
};

// Flips through the textures of an instance.
class cTexFlipNode : public cControllerNode, private cTexFlipNodeState {
public:
    virtual ~cTexFlipNode() {}
    cTexFlipNode(const int bucket, tInstanceRecord* inst, tMakeTexFlipData* data);
    virtual void update();
    virtual int picture() const { return TexFlip.TexIndex; } // ONLINE:
    void signal(int signal, float arg);

    cTexFlip TexFlip;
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

// ONLINE: from tFenceMesh::init (object/objnodes.cpp): an instance whose model is one patch with four corners.
struct tFenceSheet {
    t4Vector Top[GRID_POINTS]; // the edge that always moves
    t4Vector Base[GRID_POINTS];
    t4Vector Normal;
    bool init(tInstanceRecord* inst); // false for any other model
    int grid(const tInstanceRecord* inst, const t4Vector* offsets, bool bothRows, t4Vector* verts) const;
};

// What a script asks for to make a fence node.
struct tMakeFenceData : tMakeNodeData {
    /* 0x08 */ int Type;
    /* 0x0C */ float Flexibility;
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
    void updateGrid(t4Vector* offsets) const;
    virtual int pose(t4Matrix* meshes) { return GridMesh ? -1 : 0; } // ONLINE:
    virtual int grid(t4Vector* verts) const; // ONLINE: render
    virtual void onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end);
    void setForce(float force);

    /* 0x48 */ int Type; // a tFenceType
    /* 0x4C */ float Flexibility;
    /* 0x50 */ tMakeFenceData* FenceData;
    /* 0x54 */ bool GridMesh; // ONLINE: whether it has one
    tFenceSheet Sheet; // ONLINE: what of the mesh the node needs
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

// What a script asks for to make a flag.
struct tMakeFlagData : tMakeNodeData {
    /* 0x08 */ int Type;
    /* 0x0C */ float WaveSpeed; // waves per second; -1 for a random value
    /* 0x10 */ float WaveHeight; // the wave's height; -1 for a random value
    /* 0x14 */ float Time; // in seconds
};

// What a flag node writes to the replay.
class cFlagNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ float StateHeight; // the wave's height
    /* 0x0C */ float Phase; // of the wave: goes up by PhaseStep every update and wraps at 1
    /* 0x10 */ int Life; // ticks until it expires
};

// Waves a flag.
class cFlagNode : public cControllerNode, private cFlagNodeState {
public:
    virtual ~cFlagNode() {}
    cFlagNode(const int bucket, tInstanceRecord* inst, tMakeFlagData* data);
    void update();
    // Descriptive name: reads the wave from the script data and builds the flag's grid.
    void setupFlag();
    virtual int pose(t4Matrix* meshes) { return GridMesh ? -1 : 0; } // ONLINE:
    virtual int grid(t4Vector* verts) const; // ONLINE: render

    /* 0x38 */ int Type; // from the script data: 0 when the first column is the fixed one
    /* 0x3C */ float PhaseStep; // added to the phase each tick
    /* 0x48 */ tMakeFlagData* FlagData;
    /* 0x4C */ bool GridMesh; // ONLINE: whether it has one
    tFenceSheet Sheet; // ONLINE
};

// What a script asks for to add a kind of spectator.
struct tMakeCrowdBoxData : tMakeNodeData {
    /* 0x08 */ float Depth; // the distance between the rows, in metres
    /* 0x0C */ int Type; // a tCrowdType
    /* 0x10 */ float Chance; // of 1000, cumulative over the kinds of a type
    /* 0x14 */ tInstanceId Frames[9]; // the instance whose model is drawn for each frame of the animation
};

// Descriptive names: how many spectators a model has.
enum tCrowdType { kCrowd_Double = 1, kCrowd_Single = 2 }; // any other type is four

// Descriptive name: one spectator, or the first of those that a model has together.
struct tCrowdBlock {
    /* 0x00 */ short Kind; // which of the row's kinds
    /* 0x02 */ short Frame; // of its animation; a new kind is picked when it is back at 0
    /* 0x04 */ short Texture[2]; // the picture of each of its two meshes
    /* 0x10 */ t4Vector Position;
};

struct tCrowdRow {
    /* 0x00 */ short Width; // how many blocks a model covers: 1, 2 or 4
    /* 0x02 */ short NumModels; // 4 / Width
    /* 0x04 */ short NumKinds;
    /* 0x06 */ short Visible;
    /* 0x10 */ tCrowdBlock Blocks[4];
    /* 0x90 */ tMakeCrowdBoxData** Kinds;
};

class cCrowdBoxNodeState : public cReplayRecordHeader {
public:
    /* 0x08 */ int StateNumSingles; // how many kinds of each type it was given
    /* 0x0C */ int StateNumDoubles;
    /* 0x10 */ int StateNumQuads;
    /* 0x14 */ int StateActive; // set by signal 1
    /* 0x1C */ int StateDetail; // 0 (near) to 5: which type each row is drawn with
    /* 0x20 */ float StateDepth;
};

// A block of spectators: three rows of four.
class cCrowdBoxNode : public cControllerNode, private cCrowdBoxNodeState {
public:
    // ONLINE: a model of it, as render draws it: the instance it is of, where, and what each mesh shows of its flip.
    struct tShown {
        const tInstanceRecord* Model;
        t4Matrix Transform;
        short Pictures[8];
        int NumPictures;
    };
    virtual ~cCrowdBoxNode() {}
    virtual void update();
    cCrowdBoxNode(const int bucket, tInstanceRecord* inst, tMakeCrowdBoxData* data);
    void initState(); // empties it
    void animate(); // the next frame of every block
    virtual void addScriptData(tMakeNodeData* data); // adds a kind of spectator (a tMakeCrowdBoxData)
    void layOut(); // sets it up from the instance once the kinds are in
    int pickKind(tCrowdRow* row); // picks a kind at random
    void chooseRowTypes(int detail); // gives each row its type
    void setupSingleRow(int row); // a row of singles
    void setupDoubleRow(int row); // a row of doubles
    void setupQuadRow(int row); // a row of quads
    void signal(int signal, float arg);
    virtual int look() const { return kLook_Crowd; }
    virtual int pose(t4Matrix* meshes) { return -1; }
    void show(std::vector<tShown>* out) const; // ONLINE: render
    void lookFrom(float distance); // ONLINE: render: further away it has fewer and wider models

    /* 0x050 */ t4Matrix Transform; // the instance's, turned to face the other way
    /* 0x110 */ tCrowdRow Rows[3];
    /* 0x2F0 */ tMakeCrowdBoxData* Singles[4];
    /* 0x300 */ tMakeCrowdBoxData* Doubles[4];
    /* 0x310 */ tMakeCrowdBoxData* Quads[4];
    /* 0x320 */ t4Vector Origin;
    /* 0x330 */ t4Vector Across; // from one block to the next
    /* 0x340 */ t4Vector Back; // from one row to the next
    cRandom Chance; // ONLINE: its own, as how many numbers it takes depends on who is near
};

} // namespace ssx::online::ssx1::game

#endif /* OBJECT_RAILMANNODE_H */
