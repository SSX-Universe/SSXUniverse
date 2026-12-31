// Copied from SSX (2000)'s decomp (object/railmannode.cpp): changed only to run in SSX Online (// ONLINE:) and set out as SSX Tricky's here (../tricky/game), drawing left to pose, scroll, look and grid.
#include <algorithm>
#include <iterator>
#include "common.h"
#include "object/railmannode.h"
#include "object/animobject.h"
#include "object/spline3d.h"
#include "object/scriptnode.h"
#include "bx/bxutil.h"
#include "math/eamath.h"
#include "ps2/tick.h"

namespace ssx::online::ssx1::game {
// ONLINE: an instance's matrix without its size, for a body that only turns and moves.
static t4Matrix turnOf(const t4Matrix& matrix)
{
    t4Matrix turn = matrix;
    t4Vector x = matrix.Rows[0], y = matrix.Rows[1];
    x.Vector.W = y.Vector.W = 0.0f;
    if (!(~x > 1e-5f)) {
        x = t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
    }
    x = !x;
    y = y - x * (x * y);
    if (!(~y > 1e-5f)) {
        y = fabsf(x.Vector.Z) < 0.9f ? t4Vector(0.0f, 0.0f, 1.0f, 0.0f) : t4Vector(0.0f, 1.0f, 0.0f, 0.0f);
        y = y - x * (x * y);
    }
    y = !y;
    turn.Rows[0] = x;
    turn.Rows[1] = y;
    turn.Rows[2] = x % y;
    turn.Rows[2].Vector.W = 0.0f;
    return turn;
}

// ONLINE: of a matrix that only turns and moves.
static t4Matrix inverseOf(const t4Matrix& matrix)
{
    t4Matrix inverse = t4Matrix::Identity;
    const t4Vector& x = matrix.Rows[0];
    const t4Vector& y = matrix.Rows[1];
    const t4Vector& z = matrix.Rows[2];
    const t4Vector& p = matrix.Rows[3];
    inverse.Rows[0] = t4Vector(x.Vector.X, y.Vector.X, z.Vector.X, 0.0f);
    inverse.Rows[1] = t4Vector(x.Vector.Y, y.Vector.Y, z.Vector.Y, 0.0f);
    inverse.Rows[2] = t4Vector(x.Vector.Z, y.Vector.Z, z.Vector.Z, 0.0f);
    t4Vector at(p.Vector.X, p.Vector.Y, p.Vector.Z, 0.0f);
    t4Vector right(x.Vector.X, x.Vector.Y, x.Vector.Z, 0.0f), front(y.Vector.X, y.Vector.Y, y.Vector.Z, 0.0f), up(z.Vector.X, z.Vector.Y, z.Vector.Z, 0.0f);
    inverse.Rows[3] = t4Vector(-(at * right), -(at * front), -(at * up), 1.0f);
    return inverse;
}

// Where each mesh of an instance is while nothing animates it (cGraphicsMan::RenderModel).
void stillPose(const tInstanceRecord* inst, const t4Matrix& transform, t4Matrix* meshes)
{
    const tMdrModelFile* model = getModel(inst);
    for (int i = 0; i < model->NumMeshes; i++) {
        meshes[i] = transform;
    }
}

void placeUpright(const t4Vector& position, const t3Vector& rotation, t4Matrix* out)
{
    *out = t4Matrix::Identity;
    out->rotate(t4Vector(0.0f, 0.0f, 1.0f, 0.0f), rotation.Vector.Z);
    out->rotate(t4Vector(0.0f, 1.0f, 0.0f, 0.0f), rotation.Vector.Y);
    out->rotate(t4Vector(1.0f, 0.0f, 0.0f, 0.0f), rotation.Vector.X);
    t4Matrix upright(1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    *out *= upright;
    out->Rows[3] = position;
}

static float boostPush(float speed, float drag, const t4Vector& boost)
{
    return speed * drag * (1.0f / 60.0f);
}

// Turns an instance into a loose roller: takes a copy of its collision tree, sets up the rigid body about the tree's
// centre of mass, and sends it off with the velocity asked for or, without one, with the rider's hit.
cRollerNode::cRollerNode(const int bucket, tInstanceRecord* inst, cBoarder* rider, const tCollideInfo* collide,
                         const tIntersectInfo* end, tMakeRollerData* data)
    : cControllerNode(bucket, ATYPE_ROLLER, inst)
{
    int hasVelocity = 0;
    Life = 0.0f;
    IsIdle = 0;
    // ONLINE: the hit has the first tree of the instance as well.
    hasVelocity = !(data->VelocityX == 0.0f && data->VelocityY == 0.0f && data->VelocityZ == 0.0f);
    SphTree.load(inst);
    Mass = data->Mass > 1.0f ? data->Mass : 1.0f;
    Elast = data->Elast;
    setM(Mass);
    COMOffset = t4Vector(SphTree.GetCenterOfMass(), 0.0f);
    InvBodyMOI = SphTree.GetInvMomentOfInertia();
    InvBodyMOI *= 0.075f;
    tPose pose(turnOf(Instance->m_fmTransform));
    pose.P += pose.Q.xform(COMOffset);
    setPose(pose);
    updateMOI();
    updateImplicit();
    ContactElastic = 0.0f;
    ViscousDrag = 0.0f;
    ContactFriction = 0.5f;
    StopContactSpeed = 277.77777f;
    BoxMin = SphTree.transCenter
                 - t4Vector(SphTree.GetRadius(), SphTree.GetRadius(), SphTree.GetRadius(), 0.0f);
    BoxMax = SphTree.transCenter
                 + t4Vector(SphTree.GetRadius(), SphTree.GetRadius(), SphTree.GetRadius(), 0.0f);
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_CAN_BE_HIT) | INST_HIT_BY_NODE;
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    if (hasVelocity) {
        t4Vector velocity(data->VelocityX, data->VelocityY, data->VelocityZ, 0.0f);
        launch(velocity);
    } else {
        Collision(collide, end);
    }
}

// Sends it off with a velocity, spinning against it.
void cRollerNode::launch(t4Vector& velocity)
{
    HitFrequency = 0.0f;
    StateUnknown30 = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    setV(velocity);
    velocity = velocity * -1.0f;
    velocity = !velocity;
    setW(velocity * 10.0f);
    KineticEnergy = getKineticEnergy();
}

// Knocks it away: half the hit's velocity and an upward kick, spinning about the
// reflected direction.
void cRollerNode::Collision(const tCollideInfo* info, const tIntersectInfo* intersect)
{
    HitFrequency = 0.0f;
    StateUnknown30 = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    setV(info->Vel * info->Direct / 2.0f + t4Vector(0.0f, 0.0f, 600.0f, 0.0f));
    setW(info->Reflect * 10.0f);
    KineticEnergy = getKineticEnergy();
}

cRollerNode::~cRollerNode()
{
    Instance->m_iFlags &= INST_START_FLAGS | INST_GROUP_ACTIVE;
    Instance->m_iFlags = Instance->m_iFlags | (Instance->m_iFlags >> INST_START_SHIFT) | INST_DRAWN_BY_COURSE;
}

// The inverse moment of inertia in world space: the body's, turned by its rotation.
void cRollerNode::updateMOI()
{
    t4Matrix rotation4;
    Pose.Q.matrix(rotation4);
    t3Matrix rotation;
    t3Matrix transposed;
    rotation = transposed = as3Matrix(rotation4);
    transposed.transpose();
    setInvMOI(rotation * InvBodyMOI * transposed);
}

// The pose of the instance: the body's, moved back by the offset of its centre.
tPose cRollerNode::getBodyPose()
{
    tPose pose = Pose;
    pose.P += -Pose.Q.xform(COMOffset);
    return pose;
}

void cRollerNode::expire(const bool runscript)
{
    if (runscript && runExpireScript()) {
        return;
    }
    goIdle();
}

// It tumbles under gravity and drag until its smoothed energy runs low or it has rolled for ten seconds; then it stops and
// expires. The drag grows with the time and with the hits.
void cRollerNode::update()
{
    if (isIdle()) {
        return;
    }
    KineticEnergy = KineticEnergy * tickKeep(0.95f) + getKineticEnergy() * tickPart(0.05f) / getM();
    Life += TICK_DT;
    if (KineticEnergy < 10000.0f || Life >= 10.0f) {
        Life = 0.0f;
        setP(t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
        setL(t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
        expire(true);
        return;
    }
    HitFrequency *= tickKeep(5.0f / 6.0f);
    float hits = bracket(0.0f, HitFrequency * 10.0f, 2.0f);
    float drag = Life * 2.0f * hits + hits;
    t4Vector force = t4Vector(0.0f, 0.0f, -980.0f / getInvM(), 0.0f) - drag * Momentum;
    t4Vector torque = t4Vector(0.0f, 0.0f, 0.0f, 0.0f) - drag * AngMomentum;
    stepMotion(TICK_DT, force, torque);
    updateMOI();
    updateImplicit();
    SphTree.TransformAbs(getBodyPose().toMatrix());
    // ONLINE: nothing may get lost.
    if (!(~Vel < 1e5f) || !(~Pose.P < 1e8f)) {
        delete this;
        return;
    }
    BoxMin = SphTree.transCenter
                 - t4Vector(SphTree.GetRadius(), SphTree.GetRadius(), SphTree.GetRadius(), 0.0f);
    BoxMax = SphTree.transCenter
                 + t4Vector(SphTree.GetRadius(), SphTree.GetRadius(), SphTree.GetRadius(), 0.0f);
    collide();
}

void cRollerNode::translateMe(const t4Vector& offset)
{
    move(offset);
    SphTree.addOffset(offset);
    BoxMin += offset;
    BoxMax += offset;
}

// Descriptive name: how far to move out of something: the overlap, at least 2, along the normal.
static inline t4Vector pushOffset(float overlap, const t4Vector& normal)
{
    return (overlap < 2.0f ? 2.0f : overlap) * normal;
}

// Pushes the node out of the terrain and then out of the instances it overlaps, damps it and bounces it off them.
void cRollerNode::collide()
{
    tIntersectInfo hit;
    float overlap = cCoursePlay::Playing->Ground->ballsInTerrain(SphTree, &hit);
    if (overlap > 0.0f) {
        t4Vector offset = pushOffset(overlap, hit.Inorm);
        translateMe(offset);
        setL(tickKeep(29.0f / 30.0f) * getL());
        setV(tickKeep(29.0f / 30.0f) * getV());
        if (pointVelocity(hit.Ipos) * hit.Inorm < 0.0f) {
            float speed = ~Vel;
            float elastic = ContactElastic;
            float friction = ContactFriction;
            if (speed < StopContactSpeed) {
                elastic = 0.0f;
            }
            rigidImpact(elastic, friction, hit.Ipos, hit.Inorm);
            HitFrequency += TICK_DT;
            // After five seconds the next hit on the ground ends it.
            if (Life > 5.0f) {
                Life = 10.0f;
            }
        }
    }
    // The same for the instances, except that a slow node bounces off them too and that Life stays.
    {
        tIntersectInfo hit;
        float overlap = cCoursePlay::Playing->Ground->ballsInThings(SphTree, &hit);
        if (overlap > 0.0f) {
            t4Vector offset = pushOffset(overlap, hit.Inorm);
            translateMe(offset);
            setL(tickKeep(29.0f / 30.0f) * getL());
            setV(tickKeep(29.0f / 30.0f) * getV());
            if (pointVelocity(hit.Ipos) * hit.Inorm < 0.0f) {
                rigidImpact(ContactElastic, ContactFriction, hit.Ipos, hit.Inorm);
                HitFrequency += TICK_DT;
            }
        }
    }
}

// Starts it rolling: takes its energy, runs the instance's script (or sets the body going without one) and has
// the hit heard if a rider did it.
void cRollerNode::startRolling(cBoarder* rider)
{
    if (isIdle()) {
        Life = 0.0f;
        HitFrequency = 0.0f;
        KineticEnergy = Vel * Momentum + AngVel * AngMomentum;
        int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnCollide);
        if (script != -1) {
            cScriptNode::run(kBucket_Objects, script, Instance, 0, 0, 0);
        } else {
            wakeUp();
        }
        if (rider) {
            cCoursePlay::Playing->Ground->collisionSound(rider, Instance);
        }
    }
}

// Bounces off another roller node with half of both nodes' elasticity, and sets the other one off.
void cRollerNode::collideRoller(cRollerNode* other)
{
    t4Vector away;
    t4Vector point;
    if (SphTree.IsTreeCollision(other->SphTree, away, point)) {
        t4Vector normal = !away;
        t4Vector velocity = pointVelocity(point);
        t4Vector otherVelocity = other->pointVelocity(point);
        float normalSpeed = (velocity - otherVelocity) * normal;
        if (normalSpeed < 0.0f) {
            t4Vector arm = point - Pose.P;
            t4Vector otherArm = point - other->Pose.P;
            float elastic = (ContactElastic + other->ContactElastic) * 0.5f;
            float turn = normal * ((getInvMOI() * (arm % normal)) % arm);
            float otherTurn = normal * ((other->getInvMOI() * (otherArm % normal)) % otherArm);
            t4Vector force = -(elastic + 1.0f) * normalSpeed / (getInvM() + other->getInvM() + turn + otherTurn) * normal;
            applyImpulse(arm, force);
            other->applyImpulse(otherArm, -1.0f * force);
            other->startRolling(0);
        }
    }
}

int cRollerNode::pose(t4Matrix* meshes)
{
    // ONLINE: from render: the instance's own matrix, moved and turned as the body is since it lay still.
    t4Matrix now = getBodyPose().toMatrix();
    t4Matrix size = inverseOf(turnOf(Instance->m_fmTransform)) * Instance->m_fmTransform;
    stillPose(Instance, now * size, meshes);
    return 1;
}

cDebounceNode::cDebounceNode(const int bucket, tInstanceRecord* inst, const tMakeDebounceData* data)
    : cControllerNode(bucket, ATYPE_DEBOUNCE, inst)
{
    Life = EA::Math::floatToInt(data->Time * 60.0f);
}

// Expires the node once its time has run out.
void cDebounceNode::update()
{
    if (cCoursePlay::Playing->IsEarly) return; // ONLINE
    if (tickFrame60() && Life > 0 && --Life == 0) {
        expire(true);
    }
}

void cDebounceNode::loseFocus()
{
    if (Life >= 0) {
        delete this;
    }
}

void cDebounceNode::expire(const bool runscript)
{
    if (runscript && runExpireScript()) {
        return;
    }
    if (Life >= 0) {
        delete this;
    }
}

cTimerNode::cTimerNode(const int bucket, tInstanceRecord* inst, tMakeTimerData* data)
    : cControllerNode(bucket, ATYPE_TIMER, inst)
{
    Life = EA::Math::floatToInt(data->Life * 60.0f);
    Time = EA::Math::floatToInt(data->Time * 60.0f);
}

// Runs the instance's script when the time is up, and expires. A node with a life below zero can't expire: it runs the script
// each tick from then on, until a signal sets the time again.
void cTimerNode::update()
{
    if (!tickFrame60()) { // PORT: its times are in 60ths of a second
        return;
    }
    Time--;
    if (Time <= 0) {
        int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnTrigger);
        if (script != -1) {
            cScriptNode::run(kBucket_Objects, script, Instance, 0, 0, 0);
            if (cCoursePlay::Playing->isGone(this)) { // ONLINE
                return;
            }
        }
        expire(false);
        if (Life >= 0) { // ONLINE: it is gone
            return;
        }
    }
    if (Life > 0) {
        if (--Life == 0) {
            expire(true);
        }
    }
}

void cTimerNode::loseFocus()
{
    if (Life >= 0) {
        delete this;
    }
}

void cTimerNode::expire(const bool runscript)
{
    if (runscript && runExpireScript()) {
        return;
    }
    if (Life >= 0) {
        delete this;
    }
}

void cTimerNode::signal(int signal, float arg)
{
    if (signal == kTimerSignal_SetTime) {
        Time = EA::Math::floatToInt(arg * 60.0f);
    } else {
        cControllerNode::signal(signal, arg);
    }
}

tSplineRecord* getRail(int id)
{
    return id >= 0 && id < cCoursePlay::Playing->NumRails ? getRailResource(&gCourseData, id) : 0;
}

cRailNode::cRailNode(const int bucket, tInstanceRecord* inst, tMakeRailData* data) : cControllerNode(bucket, ATYPE_RAIL, inst)
{
    StateRail = data->Rail.Index;
    StateTime = EA::Math::floatToInt(data->Time * 60.0f);
    StateEnable = data->Enable != 0;
    if (StateEnable) {
        enableRail();
    } else {
        disableRail();
    }
}

cRailNode::~cRailNode()
{
    Instance->m_iFlags &= INST_START_FLAGS | INST_GROUP_ACTIVE;
    Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
    Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
    tSplineRecord* rail = getRail(StateRail);
    if (rail) {
        rail->Flags = rail->SavedFlags;
    }
}

// Expires the node once its time has run out.
void cRailNode::update()
{
    if (tickFrame60() && StateTime > 0 && --StateTime == 0) {
        expire(true);
    }
}

void cRailNode::loseFocus()
{
    if (StateTime >= 0) {
        delete this;
    }
}

void cRailNode::expire(const bool runscript)
{
    if (runscript && runExpireScript()) {
        return;
    }
    if (StateTime >= 0) {
        delete this;
    }
}

void cRailNode::signal(int signal, float arg)
{
    if (signal == kRailSignal_Off) {
        disableRail();
    } else if (signal == kRailSignal_On) {
        enableRail();
    } else {
        cControllerNode::signal(signal, arg);
    }
}

void cRailNode::enableRail()
{
    if (getRail(StateRail)) {
        getRail(StateRail)->Flags |= RAIL_ON;
    }
}

void cRailNode::disableRail()
{
    if (getRail(StateRail)) {
        getRail(StateRail)->Flags &= ~RAIL_ON;
    }
}

cBoostNode::cBoostNode(const int bucket, const int type, tInstanceRecord* inst, tMakeBoostData* data)
    : cControllerNode(bucket, type, inst)
{
    Type = data->Type;
    BoostTime = EA::Math::floatToInt(data->BoostTime * 60.0f);
    Time = Type == kBoost_Timed ? BoostTime : 0;
    Boost = t4Vector(data->BoostX, data->BoostY, data->BoostZ, 0.0f);
    MaxSpeed = data->MaxSpeed * 100.0f;
    Drag = data->Drag;
    OverlapBox.setBounds(&Instance->m_fvMin, &Instance->m_fvMax);
}

cBoostNode::~cBoostNode()
{
}

// Boosts the riders who touch it. Unless it stays, it expires when its time has run out and no rider is touching it. One
// without a time of its own rests for BoostTime when it gets kBoostSignal_Restart.
void cBoostNode::update()
{
    bool alive;
    switch (Type) {
    case kBoost_Stays:
        alive = true;
        break;
    default:
        alive = false;
        break;
    }
    if (Time > 0) {
        if ((Time -= tickFrame60()) > 0) {
            alive = true;
        }
    }
    boostStart();
    if (Type == kBoost_Timed || Time <= 0) {
        for (cBoarder& other : cCoursePlay::Playing->Riders) {
            cBoarder* rider = &other;
            tIntersectInfo hit;
            if (OverlapBox.touches(other) && intersectInstance(rider, &hit) > 0.0f) {
                alive = true;
                applyBoost(rider);
            }
        }
    }
    boostEnd();
    if (!alive) {
        expire(true);
    }
}

// Pushes a rider until it moves at the node's top speed along the push.
void cBoostNode::applyBoost(cBoarder* rider)
{
    t4Vector& velocity = rider->Velocity;
    float speed = MaxSpeed - velocity * Boost;
    if (speed > 0.0f) {
        t4Vector push = Boost * boostPush(speed, Drag, Boost);
        velocity += push;
    }
}

void cBoostNode::signal(int signal, float arg)
{
    if (signal == kBoostSignal_Restart) {
        Time = BoostTime;
    } else {
        cControllerNode::signal(signal, arg);
    }
}

cLapBoostNode::cLapBoostNode(const int bucket, tInstanceRecord* inst, tMakeLapBoostData* data)
    : cControllerNode(bucket, ATYPE_LAPBOOST, inst)
{
    Boost = t4Vector(data->BoostX, data->BoostY, data->BoostZ, 0.0f);
    StateMaxSpeed = data->MaxSpeed * 100.0f;
    StateDrag = data->Drag;
    for (const cBoarder& rider : cCoursePlay::Playing->Riders) {
        LapsLeft.push_back(rider.LapsLeft);
        IsBoosted.push_back(0);
    }
    OverlapBox.setBounds(&Instance->m_fvMin, &Instance->m_fvMax);
}

cLapBoostNode::~cLapBoostNode()
{
}

// Carries the riders that touch it over the lap line: moves each one a little towards its middle once, slows them down on
// the ground plane and pushes them along.
void cLapBoostNode::update()
{
    std::vector<int> touched(LapsLeft.size()); // by the riders' indices
    for (cBoarder& each : cCoursePlay::Playing->Riders) {
        if (!OverlapBox.touches(each)) {
            continue;
        }
        cBoarder* rider = &each;
        touched[rider->AIIndex] = 1;
        if (LapsLeft[rider->AIIndex] >= rider->LapsLeft) {
            LapsLeft[rider->AIIndex]--;
        }
        if (LapsLeft[rider->AIIndex] < 0) {
            continue;
        }
        if (rider->IsGettingUp) {
            rider->Velocity *= tickKeep(0.95f);
            continue;
        }
        if (rider->IsFallen) {
            rider->IsCarried = true; // ONLINE: for the body's setV
            rider->Velocity.Vector.X *= tickKeep(0.95f);
            rider->Velocity.Vector.Y *= tickKeep(0.95f);
        }
        // Within 10 m of the middle the rider is lifted off the ground, 10 cm up and 20 cm inwards, and then pushed.
        t4Vector offset((Instance->m_fvMax + Instance->m_fvMin) * 0.5f, 1.0f);
        offset -= rider->Position;
        offset.Vector.Z = 0.0f;
        if (~offset <= 1000.0f || IsBoosted[rider->AIIndex]) {
            if (IsBoosted[rider->AIIndex] == 0) {
                offset = !offset;
                offset *= 20.0f;
                offset.Vector.Z = 10.0f;
                rider->Position += offset;
            }
            IsBoosted[rider->AIIndex] = 1;
            rider->Velocity[0] *= tickKeep(0.92f);
            rider->Velocity[1] *= tickKeep(0.92f);
            t4Vector& velocity = rider->Velocity;
            float speed = StateMaxSpeed - velocity * Boost;
            if (speed > 0.0f) {
                t4Vector push = Boost * boostPush(speed, StateDrag, Boost);
                velocity += push;
            }
        }
    }
    for (size_t i = 0; i < touched.size(); i++) {
        if (touched[i] == 0) {
            IsBoosted[i] = 0;
        }
    }
}

void cLapBoostNode::loseFocus()
{
}

void cLapBoostNode::expire(const bool runscript)
{
    if (runscript) {
        runExpireScript();
    }
}

// Descriptive name: a direction that is still to be picked for a rider.
#define NOT_PICKED 1e10f

cRandomBoostNode::cRandomBoostNode(const int bucket, tInstanceRecord* inst, tMakeRandomBoostData* data)
    : cBoostNode(bucket, ATYPE_RANDOMBOOST, inst, data)
{
    OtherBoost = t4Vector(data->OtherBoostX, data->OtherBoostY, data->OtherBoostZ, 0.0f);
    IsTouching.assign(cCoursePlay::Playing->Riders.size(), 0);
    Directions.assign(cCoursePlay::Playing->Riders.size(), t4Vector(NOT_PICKED, NOT_PICKED, NOT_PICKED, 0.0f));
}

// Pushes a rider along a direction of its own: one picked at random between the node's two when it first gets here.
void cRandomBoostNode::applyBoost(cBoarder* rider)
{
    t4Vector& direction = Directions[rider->AIIndex];
    if (direction.Vector.X == NOT_PICKED) {
        t4Vector range = Boost - OtherBoost;
        direction = (Boost + OtherBoost) * 0.5f;
        range.Vector.X = EA::Math::fAbs(range.Vector.X) * 0.5f;
        range.Vector.Y = EA::Math::fAbs(range.Vector.Y) * 0.5f;
        range.Vector.Z = EA::Math::fAbs(range.Vector.Z) * 0.5f;
        if (range.Vector.X > 0.005f) {
            direction.Vector.X += AIfrand(-range.Vector.X, range.Vector.X);
        }
        if (range.Vector.Y > 0.005f) {
            direction.Vector.Y += AIfrand(-range.Vector.Y, range.Vector.Y);
        }
        if (range.Vector.Z > 0.005f) {
            direction.Vector.Z += AIfrand(-range.Vector.Z, range.Vector.Z);
        }
        direction = !direction;
    }
    t4Vector& velocity = rider->Velocity;
    float speed = MaxSpeed - velocity * direction;
    if (speed > 0.0f) {
        t4Vector push = direction * boostPush(speed, Drag, direction);
        velocity += push;
    }
    IsTouching[rider->AIIndex] = 1;
}

void cRandomBoostNode::boostStart()
{
    IsTouching.assign(cCoursePlay::Playing->Riders.size(), 0);
}

// A rider who has left it gets another direction the next time.
void cRandomBoostNode::boostEnd()
{
    if (Time <= 0) {
        for (size_t i = 0; i < IsTouching.size(); i++) {
            if (IsTouching[i] == 0) {
                Directions[i].x() = NOT_PICKED;
            }
        }
    }
}

cZBoostNode::cZBoostNode(const int bucket, tInstanceRecord* inst, tMakeZBoostData* data)
    : cControllerNode(bucket, ATYPE_ZBOOST, inst)
{
    Boost = t4Vector(data->BoostX, data->BoostY, data->BoostZ, 0.0f);
    StateMaxSpeed = data->MaxSpeed * 100.0f;
    StateDrag = data->Drag;
    Height = data->Height;
    IsLifted.assign(cCoursePlay::Playing->Riders.size(), 0);
    OverlapBox.setBounds(&Instance->m_fvMin, &Instance->m_fvMax);
}

cZBoostNode::~cZBoostNode()
{
}

// Lifts the riders that touched it straight up until they are at its height; from 400 m below on they are put there at
// once. Expires when nobody is being lifted.
void cZBoostNode::update()
{
    bool alive = false;
    for (cBoarder& rider : cCoursePlay::Playing->Riders) {
        tIntersectInfo hit;
        if (OverlapBox.touches(rider) && intersectInstance(&rider, &hit) > 0.0f) {
            IsLifted[static_cast<size_t>(rider.AIIndex)] = 1;
        }
    }
    for (int i = 0; i < static_cast<int>(cCoursePlay::Playing->Riders.size()); i++) {
        if (IsLifted[i]) {
            cBoarder* rider = &cCoursePlay::Playing->Riders[static_cast<size_t>(i)];
            float height = rider->Position.Vector.Z;
            if (height < Height) {
                if (Height - height < 40000.0f) {
                    rider->Position.Vector.Z = Height;
                } else {
                    if (rider->IsFallen) {
                        rider->give(tGift::kUpright, 0.0f); // ONLINE: rather than putAt
                    }
                    t4Vector& velocity = rider->Velocity;
                    float speed = StateMaxSpeed - velocity * Boost;
                    if (speed > 0.0f) {
                        t4Vector push = Boost * boostPush(speed, StateDrag, Boost);
                        velocity += push;
                    }
                    rider->Velocity.Vector.X = 0.0f;
                    rider->Velocity.Vector.Y = 0.0f;
                }
                alive = true;
            } else {
                IsLifted[i] = 0;
            }
        }
    }
    if (!alive) {
        expire(true);
    }
}

cCrackedNode::cCrackedNode(const int bucket, tInstanceRecord* inst, tMakeCrackedData* data, const tCollideInfo* collide)
    : cControllerNode(bucket, ATYPE_CRACKED, inst)
{
    Life = EA::Math::floatToInt(data->Time * 60.0f);
    Strength = data->Strength;
    HitDelay = HIT_DELAY_TICKS;
    applyHit(collide);
    TexFlip.init(Instance, -1);
    Instance->m_iFlags &= ~INST_DRAWN_BY_COURSE;
    Instance->m_iFlags |= INST_DRAWN_BY_NODE;
}

// Counts the node's times down; once its strength is used up it runs the instance's script or dies.
void cCrackedNode::update()
{
    if (tickFrame60() && HitDelay > 0) {
        HitDelay--;
    }
    if (tickFrame60() && Life > 0) {
        if (--Life == 0) {
            expire(true);
            return;
        }
    }
    if (Strength <= 0.0f) {
        int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnTrigger);
        if (script != -1) {
            cScriptNode::run(kBucket_Objects, script, Instance, 0, 0, 0);
        } else {
            makeThisDead();
        }
    }
}

void cCrackedNode::expire(const bool runscript)
{
    if (runscript && runExpireScript()) {
        return;
    }
    if (Life >= 0) {
        Instance->m_iFlags &= INST_START_FLAGS | INST_GROUP_ACTIVE;
        Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
        Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
        delete this;
    }
}

void cCrackedNode::loseFocus()
{
    if (Life >= 0) {
        Instance->m_iFlags &= INST_START_FLAGS;
        Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
        Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
        delete this;
    }
}

int cCrackedNode::pose(t4Matrix* meshes)
{
    return 0; // ONLINE: its cracked picture isn't shown
}

void cCrackedNode::signal(int signal, float arg)
{
    if (signal == kCrackedSignal_SetLife) {
        Life = EA::Math::floatToInt(arg * 60.0f);
    } else if (signal == kCrackedSignal_SetStrength) {
        Strength = arg;
    }
}

void cCrackedNode::onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    if (HitDelay == 0) {
        applyHit(start);
    }
}

// A hit wears the ice out by its force along the surface normal.
void cCrackedNode::applyHit(const tCollideInfo* collide)
{
    if (collide != 0 && Strength > 0.0f) {
        Strength -= fabsf(collide->Direct * collide->Reflect * collide->Vel) * (36.0f * 0.001f);
        HitDelay = HIT_DELAY_TICKS;
    }
}

cTrickTriggerNode::cTrickTriggerNode(const int bucket, tInstanceRecord* inst, tMakeTrickTriggerData* data,
                                     cBoarder* rider)
    : cControllerNode(bucket, ATYPE_TRICKTRIGGER, inst)
{
    StateUnknown08 = data->Unknown0C;
    PointsNeeded = data->PointsNeeded;
    Life = EA::Math::floatToInt(data->Time * 60.0f);
    Rider = rider;
    RiderIndex = rider->AIIndex;
    StartPoints = rider->Points;
    OverlapBox.setBounds(&Instance->m_fvMin, &Instance->m_fvMax);
}

cTrickTriggerNode::~cTrickTriggerNode()
{
}

// Waits while the rider is in the air inside the box. When they are down it runs the instance's script if they have scored
// enough, and expires if they haven't or if they have left the box.
void cTrickTriggerNode::update()
{
    if (Rider) {
        if (OverlapBox.touches(*Rider)) {
            if (Rider->IsInAir) {
                return;
            }
            if (Rider->Points - StartPoints >= PointsNeeded) {
                int script = getWScriptHeaderId(&gCourseData, Instance, kInstanceScript_OnTrigger);
                if (script != -1) {
                    Rider = 0;
                    cScriptNode::run(kBucket_Objects, script, Instance, 0, 0, 0);
                    return;
                }
            }
        }
        expire(true);
    } else if (tickFrame60() && Life > 0) {
        if (--Life == 0) {
            expire(false);
        }
    }
}

cEmitterNode::cEmitterNode(const int bucket, tInstanceRecord* inst, tMakeParticleData* data)
    : cBxTypeObjNode(bucket, ATYPE_EMITTER)
{
    Instance = inst;
    Effect.init(inst->m_fmTransform, data);
}

void cEmitterNode::update()
{
    if ((Instance->m_iFlags & (INST_GROUP_ACTIVE | INST_STOPPED)) != INST_GROUP_ACTIVE) {
        delete this;
        return;
    }
    if (Effect.Duration < 0.0f) {
        Effect.update();
    } else {
        Effect.update();
        if (Effect.Duration <= 0.0f) {
            delete this;
        }
    }
}

cParticleNode::cParticleNode(const int bucket, tInstanceRecord* inst, tMakeParticleData* data)
    : cControllerNode(bucket, ATYPE_PARTICLE, inst)
{
    Effect.init(inst->m_fmTransform, data);
    if (Effect.Duration < 0.0f) {
        Effect.setTime(0.0f);
    }
}

void cParticleNode::update()
{
    if (Effect.Duration < 0.0f) {
        Effect.update();
        return;
    }
    Effect.update();
    if (Effect.Duration <= 0.0f) {
        expire(true);
    }
}

void cParticleNode::signal(int signal, float arg)
{
    if (signal == kParticleSignal_SetTime) {
        if (Effect.Duration < 0.0f) {
            Effect.setTime(arg);
        }
    } else {
        cControllerNode::signal(signal, arg);
    }
}

cUVScrollNode::cUVScrollNode(const int bucket, const int type, tInstanceRecord* inst, tMakeUVScrollData* data)
    : cControllerNode(bucket, type, inst)
{
    ScrollData = data;
    Life = EA::Math::floatToInt(data->Life * 60.0f);
    UV.Vector.X = 0;
    UV.Vector.Y = 0;
    TimeOn = data->TimeOn;
    On = true;
    TimeOff = data->TimeOff;
    Time = 0;
    Type = data->Type;
    readScrollData();
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
}

void cUVScrollNode::readScrollData()
{
    tMakeUVScrollData* data = ScrollData;
    UVScroll.Vector.X = data->ScrollU;
    UVScroll.Vector.Y = data->ScrollV;
    TimeOn = data->TimeOn;
    TimeOff = data->TimeOff;
}

// Scrolls the texture for TimeOn seconds and rests for TimeOff. Two of the types turn round each time, and one of
// those also speeds up and slows down.
void cUVScrollNode::update()
{
    if (tickFrame60() && Life > 0) {
        if (--Life == 0) {
            expire(true);
            return;
        }
    }
    if (TimeOn <= 0.0f && TimeOff <= 0.0f) {
        return;
    }
    Time += TICK_DT;
    if (On) {
        if (TimeOn <= Time) {
            Time = 0.0f;
            if (TimeOff > 0.0f) {
                On = false;
            }
            if (Type == kUVScroll_Smooth || Type == kUVScroll_BackAndForth) {
                UVScroll = -UVScroll;
            }
        }
        if (On) {
            if (Type == kUVScroll_Smooth) {
                const t2Vector& scroll = UVScroll;
                if (UVScroll.Vector.X < 0.0f) {
                    if (Time < TimeOn * 0.5f) {
                        UV += scroll * tickStep(Time) * (1.0f / TimeOn);
                    } else {
                        UV += scroll * tickStep(TimeOn - Time) * (1.0f / TimeOn);
                    }
                } else {
                    float left = TimeOn - Time;
                    if (left < TimeOn * 0.5f) {
                        UV += scroll * tickStep(left) * (1.0f / TimeOn);
                    } else {
                        UV += scroll * tickStep(TimeOn - left) * (1.0f / TimeOn);
                    }
                }
            } else {
                UV += UVScroll * port_tick_scale;
            }
            if (UV.Vector.X > 1.0f) {
                UV.Vector.X -= 1.0f;
            } else if (UV.Vector.X < -1.0f) {
                UV.Vector.X += 1.0f;
            }
            if (UV.Vector.Y > 1.0f) {
                UV.Vector.Y -= 1.0f;
            } else if (UV.Vector.Y < -1.0f) {
                UV.Vector.Y += 1.0f;
            }
        }
    } else if (TimeOff <= Time) {
        Time = 0.0f;
        if (TimeOn > 0.0f) {
            On = true;
        }
    }
}

// ONLINE:
bool cUVScrollNode::scroll(t2Vector* uv) const
{
    *uv = UV;
    return true;
}

// A value out of its range is ignored.
void cUVScrollNode::signal(int signal, float arg)
{
    if (signal == kUVScrollSignal_SetSpeedU || signal == kUVScrollSignal_SetSpeedV) {
        if (arg >= -1.0f && arg <= 1.0f) {
            if (signal == kUVScrollSignal_SetSpeedU) {
                UVScroll.Vector.X = arg;
            } else {
                UVScroll.Vector.Y = arg;
            }
        }
    } else if (signal == kUVScrollSignal_SetTimeOn || signal == kUVScrollSignal_SetTimeOff) {
        if (arg >= 0.0f && arg <= 60.0f) {
            if (signal == kUVScrollSignal_SetTimeOn) {
                TimeOn = arg;
            } else {
                TimeOff = arg;
            }
        }
    } else if (signal == kUVScrollSignal_SetU || signal == kUVScrollSignal_SetV) {
        if (arg >= -4.0f && arg <= 4.0f) {
            if (signal == kUVScrollSignal_SetU) {
                UV.Vector.X = arg;
            } else {
                UV.Vector.Y = arg;
            }
        }
    }
    if (signal < kUVScrollSignal_SetSpeedU || signal > kUVScrollSignal_SetV) {
        cControllerNode::signal(signal, arg);
    }
}

cTexFlip::cTexFlip()
{
    TexIndex = 0;
    NumTexFlipMaterials = 0;
}

void cTexFlip::init(tInstanceRecord* inst, int texIndex)
{
    const tMdrModelFile* model = getModel(inst);
    NumTexFlipMaterials = 0;
    for (int i = 0; i < model->NumMeshes; i++) {
        const tWorldMaterial& material = gCourseData.Materials[model->Meshes[i]->Material];
        if (material.TexFlip != -1) {
            NumTexFlipMaterials = getTexFlip(&gCourseData, material.TexFlip)->NumTextures;
            break;
        }
    }
    setTexIndex(texIndex);
}

// Picks the texture to show: a negative index is a random one, then it is kept inside the flip's textures.
void cTexFlip::setTexIndex(int index)
{
    if (index < 0) {
        if (NumTexFlipMaterials >= 3) {
            index = EA::Math::floatToInt(EA::Math::fCeil(frand(1.0f, static_cast<float>(NumTexFlipMaterials))));
        } else {
            index = 1;
        }
    }
    if (index >= NumTexFlipMaterials) {
        index = NumTexFlipMaterials - 1;
    }
    TexIndex = index < 0 ? 0 : index; // ONLINE: one without any
}

// Starts one for an instance, from the script's data.
cTexFlipNode::cTexFlipNode(const int bucket, tInstanceRecord* inst, tMakeTexFlipData* data)
    : cControllerNode(bucket, ATYPE_TEXFLIP, inst)
{
    Life = EA::Math::floatToInt(data->Life * 60.0f);
    Speed = data->Speed * (1.0f / 60.0f);
    Time = 0;
    Dir = data->Dir; // ONLINE: the game leaves it as the memory was
    if (data->StartId < Time) {
        TexIndex = EA::Math::floatToInt(EA::Math::fCeil(frand(Time, Time + 7.0f)));
    } else {
        TexIndex = data->StartId;
    }
    if (data->StartId == -2.0f) {
        IsRandom = 1;
    } else {
        IsRandom = 0;
    }
    TexFlip.init(Instance, TexIndex);
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
}

// Shows the next texture each time the rate has added up to one: the next or the one before, or any at random.
void cTexFlipNode::update()
{
    if (tickFrame60() && Life > 0) {
        if (--Life == 0) {
            expire(true);
            return;
        }
    }
    if (Speed > 0.0f) {
        Time += tickStep(Speed);
        if (Time >= 1.0f) {
            Time -= 1.0f;
            if (Dir == 0) {
                if (IsRandom && TexFlip.getNumTextures() >= 2) {
                    TexIndex = EA::Math::floatToInt(EA::Math::fCeil(frand(0.0f,
                                                                          static_cast<float>(TexFlip.getNumTextures() - 1))));
                } else {
                    TexIndex++;
                    if (TexIndex >= TexFlip.getNumTextures()) {
                        TexIndex = 0;
                    }
                }
            } else {
                if (IsRandom && TexFlip.getNumTextures() >= 2) {
                    TexIndex = EA::Math::floatToInt(EA::Math::fCeil(frand(0.0f,
                                                                          static_cast<float>(TexFlip.getNumTextures() - 1))));
                } else {
                    TexIndex--;
                    if (TexIndex < 0) {
                        TexIndex = TexFlip.getNumTextures() - 1;
                    }
                }
            }
            TexFlip.setTexIndex(TexIndex);
        }
    }
}

// Signal 1 sets the rate, 2 the texture, 3 shows the next one.
void cTexFlipNode::signal(int signal, float arg)
{
    if (signal == kTexFlipSignal_SetSpeed) {
        Speed = arg;
    } else if (signal == kTexFlipSignal_SetTexture) {
        if (arg >= 0.0f && arg <= 7.0f) {
            TexIndex = EA::Math::floatToInt(EA::Math::fCeil(arg));
            TexFlip.setTexIndex(TexIndex);
        }
    } else if (signal == kTexFlipSignal_NextTexture) {
        TexIndex++;
        if (TexIndex >= TexFlip.getNumTextures()) {
            TexIndex = 1;
        }
        TexFlip.setTexIndex(TexIndex);
    } else {
        cControllerNode::signal(signal, arg);
    }
}

static const float kFenceNetProfile[9] = { 0.0f, 0.17365f, 0.34202f, 0.5f, 0.64278f, 0.76604f, 0.86602f, 0.9848f, 1.0f };

// Takes the instance's mesh apart: sixteen points along each of its two edges.
bool tFenceSheet::init(tInstanceRecord* inst)
{
    t3Vector corners[4]; // the top's two, then the base's
    t3Vector normal;
    if (!cCoursePlay::Playing->Ground->quadOf(inst, corners, &normal)) {
        return false;
    }
    Normal = t4Vector(normal, 0.0f);
    Top[0] = t4Vector(corners[0], 1.0f);
    Top[15] = t4Vector(corners[1], 1.0f);
    Base[0] = t4Vector(corners[2], 1.0f);
    Base[15] = t4Vector(corners[3], 1.0f);
    t4Vector topStep = Top[15] - Top[0];
    t4Vector baseStep = Base[15] - Base[0];
    topStep *= 1.0f / 15.0f;
    baseStep *= 1.0f / 15.0f;
    for (int i = 0; i < 14; i++) {
        Top[i + 1] = Top[i] + topStep;
        Base[i + 1] = Base[i] + baseStep;
    }
    return true;
}

// ONLINE: from render: each point is moved by its offset, which are taken from the last one back.
int tFenceSheet::grid(const tInstanceRecord* inst, const t4Vector* offsets, bool bothRows, t4Vector* verts) const
{
    const t3Vector& scale = getModel(inst)->Scale;
    const float unit = 1.0f / 32768.0f;
    t4Matrix transform = inst->m_fmTransform.scale(t4Vector(scale.Vector.X * unit, scale.Vector.Y * unit, scale.Vector.Z * unit, 1.0f));
    for (int i = 0; i < GRID_POINTS; i++) {
        t4Vector top = Top[i] + offsets[GRID_POINTS - 1 - i];
        t4Vector base = bothRows ? Base[i] + offsets[GRID_POINTS - 1 - i] : Base[i];
        top.Vector.W = base.Vector.W = 1.0f;
        verts[i] = transform * top;
        verts[i + GRID_POINTS] = transform * base;
    }
    return GRID_VERTICES;
}

// A hit makes it: the force is the hit's speed along the mesh's normal (or the hit's own normal without a mesh), and
// both neighbours are set off at once.
cFenceNode::cFenceNode(const int bucket, tInstanceRecord* inst, tMakeFenceData* data, const tCollideInfo* collide)
    : cControllerNode(bucket, ATYPE_FENCE, inst)
{
    FenceData = data;
    setupFence();
    NextPropTime = 0; // ONLINE: the game leaves them as the memory was
    PrevPropTime = 0;
    float force;
    if (GridMesh) {
        force = Sheet.Normal * collide->Direct;
        force *= EA::Math::fAbs(collide->Vel) * 0.001f;
    } else {
        force = collide->Reflect * collide->Direct;
        force *= EA::Math::fAbs(collide->Vel) * 0.001f;
    }
    setForce(force);
    if (NextInstance) {
        makeNeighbour(NextInstance, true);
    }
    if (PrevInstance) {
        makeNeighbour(PrevInstance, false);
    }
}

// The wave of the fence beside it makes this one (makeNeighbour).
cFenceNode::cFenceNode(const int bucket, tInstanceRecord* inst, tMakeFenceData* data, bool next, float force)
    : cControllerNode(bucket, ATYPE_FENCE, inst)
{
    FenceData = data;
    setupFence();
    setForce(force);
    NextPropTime = FENCE_WAVE_TICKS;
    PrevPropTime = FENCE_WAVE_TICKS;
}

// Passes half the swing on to a neighbour, the other way round: to its fence node if it has one, or to a new one.
void cFenceNode::makeNeighbour(tInstanceRecord* pInst, bool bNext)
{
    if (pInst) {
        float force;
        if (ForceStep < 0.0f) {
            force = ForceMax * 0.5f;
        } else {
            force = ForceMax * -0.5f;
        }
        cControllerNode* node = activeNode(pInst);
        if (node) {
            if (isNodeType(node, ATYPE_FENCE) && EA::Math::fAbs(force) >= 0.25f) {
                if (bNext) {
                    if (NextInstance && activeNode(NextInstance)) {
                        static_cast<cFenceNode*>(activeNode(NextInstance))->neighbourCollide(bNext, force);
                    }
                } else {
                    if (PrevInstance && activeNode(PrevInstance)) {
                        static_cast<cFenceNode*>(activeNode(PrevInstance))->neighbourCollide(false, force);
                    }
                }
            }
        } else if (EA::Math::fAbs(force) >= 0.01f) { // ONLINE: or it would go round a ring of fences for good
            new cFenceNode(kBucket_Objects, pInst, FenceData, bNext, force);
        }
    }
}

// The wave comes from the fence beside this one: bends it, and passes the wave on after a while.
void cFenceNode::neighbourCollide(bool bNext, float force)
{
    setForce(force);
    if (bNext) {
        if (!NextPropTime) {
            NextPropTime = FENCE_WAVE_TICKS;
        }
    } else {
        if (!PrevPropTime) {
            PrevPropTime = FENCE_WAVE_TICKS;
        }
    }
}

// Swings the fence, less and less, and passes the wave on; expires when it hangs still.
void cFenceNode::update()
{
    if (tickFrame60() && NextPropTime > 0 && --NextPropTime == 0) {
        makeNeighbour(NextInstance, true);
    }
    if (tickFrame60() && PrevPropTime > 0 && --PrevPropTime == 0) {
        makeNeighbour(PrevInstance, false);
    }
    Force += tickStep(ForceStep);
    if (ForceMax < 0.01f && EA::Math::fAbs(Force) < 0.01f) {
        expire(true);
        return;
    }
    if (ForceStep >= 0.0f) {
        if (Force >= ForceMax) {
            Force = ForceMax;
            ForceMax *= 0.5f;
            ForceStep = -ForceMax * 0.1f;
        }
    } else {
        if (Force <= -ForceMax) {
            Force = -ForceMax;
            ForceMax *= 0.5f;
            ForceStep = ForceMax * 0.1f;
        }
    }
}

// Finds the neighbours, makes the mesh and takes the instance's points for it.
void cFenceNode::setupFence()
{
    Type = FenceData->Type;
    NextInstance = 0;
    Flexibility = FenceData->Flexibility;
    ForceMax = 0.0f;
    Force = 0.0f;
    ForceStep = 0.0f;
    PrevInstance = 0;
    GridMesh = false;
    if (!(Instance->m_iFlags & INST_LAST_FENCE)) {
        NextInstance = findCourseInstance(&gCourseData, Instance->NextInstance);
    }
    if (!(Instance->m_iFlags & INST_FIRST_FENCE)) {
        PrevInstance = findCourseInstance(&gCourseData, Instance->PrevInstance);
    }
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_NODE) | INST_DRAWN_BY_COURSE;
    GridMesh = Sheet.init(Instance);
    if (GridMesh) {
        Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
        Flexibility *= 1.0f / getModel(Instance)->Scale.Vector.X * 32768.0f;
    }
}

// Bends the fence into a half sine wave along its length, scaled by the force and the fence's flexibility. The
// first and the last point stay where they are.
void cFenceNode::updateGrid(t4Vector* offsets) const
{
    t4Vector amplitude(200.0f, 0.0f, -5.0f, 0.0f);
    amplitude *= Force * Flexibility;
    t4Vector* offset = &offsets[1];
    int i;
    for (i = 1; i < GRID_COLUMNS; i++) {
        *offset++ = amplitude * kFenceNetProfile[i];
    }
    for (int j = 0; j < 7; j++) {
        *offset++ = amplitude * kFenceNetProfile[8 - j];
    }
}

// Something hit the fence: it takes the force and passes it on, to the next neighbour only.
void cFenceNode::onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    if (ForceMax >= 1.0f) {
        return;
    }
    setForce(start->Reflect * start->Direct * (start->Vel * 0.001f));
    if (NextPropTime == 0) {
        NextPropTime = FENCE_WAVE_TICKS;
    }
    // This game sets the first timer here too (SSX Tricky sets PrevPropTime).
    if (PrevPropTime == 0) {
        NextPropTime = FENCE_WAVE_TICKS;
    }
}

// Adds a push to the swing.
void cFenceNode::setForce(float force)
{
    ForceMax += EA::Math::fAbs(force);
    if (ForceMax > 1.0f) {
        ForceMax = 1.0f;
    }
    if (ForceStep == 0.0f) {
        if (force < 0.0f) {
            ForceStep = ForceMax * -0.1f;
        } else {
            ForceStep = ForceMax * 0.1f;
        }
    } else if (ForceStep < 0.0f) {
        ForceStep = ForceMax * -0.1f;
    } else {
        ForceStep = ForceMax * 0.1f;
    }
}

// ONLINE: render
int cFenceNode::grid(t4Vector* verts) const
{
    if (!GridMesh) {
        return 0;
    }
    t4Vector offsets[GRID_POINTS]; // which has nothing in it until it is given something
    std::fill(std::begin(offsets), std::end(offsets), t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
    updateGrid(offsets);
    return Sheet.grid(Instance, offsets, Type == kFence_BothRows, verts);
}

// A height or a rate of -1 in the script data is a random one; the wave starts at a random phase, and the height
// is scaled to the model's units.
cFlagNode::cFlagNode(const int bucket, tInstanceRecord* inst, tMakeFlagData* data) :
    cControllerNode(bucket, ATYPE_FLAG, inst)
{
    FlagData = data;
    setupFlag();
    if (StateHeight == -1.0f) {
        StateHeight = frand(5.0f, 50.0f) * (1.0f / 60.0f);
    }
    if (PhaseStep == -1.0f) {
        PhaseStep = frand(0.5f, 2.0f) * (1.0f / 60.0f);
    }
    Phase = frand(0.0f, 1.0f);
    StateHeight *= 1.0f / getModel(inst)->Scale.Vector.X * 32768.0f;
}

// Takes the wave from the script's data, and a mesh from the pool; without one the course draws the flag.
void cFlagNode::setupFlag()
{
    Type = FlagData->Type;
    PhaseStep = FlagData->WaveSpeed * (1.0f / 60.0f);
    StateHeight = FlagData->WaveHeight;
    Life = EA::Math::floatToInt(FlagData->Time * 60.0f);
    Phase = 0.0f;
    GridMesh = false;
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_NODE) | INST_DRAWN_BY_COURSE;
    GridMesh = Sheet.init(Instance);
    if (GridMesh) {
        Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    }
}

// Moves the wave on, and expires when the time is up.
void cFlagNode::update()
{
    if (tickFrame60() && Life > 0) {
        if (--Life == 0) {
            expire(true);
            return;
        }
    }
    Phase += tickStep(PhaseStep);
    if (Phase >= 1.0f) {
        Phase -= 1.0f;
    }
}

// ONLINE: render: a sine wave along the flag that grows towards its free end.
int cFlagNode::grid(t4Vector* verts) const
{
    if (!GridMesh) {
        return 0;
    }
    t4Vector offsets[GRID_POINTS]; // which has nothing in it until it is given something
    std::fill(std::begin(offsets), std::end(offsets), t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
    float phase = Phase * -(2.0f * EA::Math::kPi);
    for (int i = 1; i < GRID_POINTS; i++) {
        float along = i * (1.0f / 16.0f);
        offsets[Type == 0 ? i : GRID_POINTS - i].Vector.X = StateHeight * along * fSin(phase + along * (2.0f * EA::Math::kPi));
    }
    return Sheet.grid(Instance, offsets, true, verts);
}

// Starts one for an instance, from the script's data.
cCrowdBoxNode::cCrowdBoxNode(const int bucket, tInstanceRecord* inst, tMakeCrowdBoxData* data)
    : cControllerNode(bucket, ATYPE_CROWDBOX, inst)
{
    StateActive = 0;
    StateDepth = data->Depth * 100.0f;
    initState();
    Chance.seed(static_cast<unsigned int>(inst->Number));
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
}

// No people yet.
void cCrowdBoxNode::initState()
{
    for (tCrowdRow& row : Rows) {
        row = tCrowdRow();
    }
    StateNumSingles = 0;
    StateNumDoubles = 0;
    StateNumQuads = 0;
    StateDetail = 0;
    memset(Singles, 0, sizeof(Singles));
    memset(Doubles, 0, sizeof(Doubles));
    memset(Quads, 0, sizeof(Quads));
}

// A crowd with no kinds goes; a set-up one moves to its next frames every fifth tick.
void cCrowdBoxNode::update()
{
    if (StateNumSingles <= 0 && StateNumDoubles <= 0 && StateNumQuads <= 0) {
        expire(false);
        return;
    }
    if (StateActive) {
        if (cCoursePlay::Playing->Ticks % 5 == 0) {
            animate();
        }
    }
}

// Every model of every row goes to its next frame; after the ninth it starts again as a new kind.
void cCrowdBoxNode::animate()
{
    tCrowdRow* row = Rows;
    for (int i = 0; i < 3; i++, row++) {
        tCrowdBlock* block = row->Blocks;
        for (int j = 0; j < 4; j += row->Width, block += row->Width) {
            if (block->Frame == 0) {
                block->Kind = pickKind(row);
                block->Frame = 1;
            }
            block->Frame++;
            if (block->Frame >= 9) {
                block->Frame = 0;
            }
        }
    }
}

// Adds a kind of spectator to the list of its type; each list takes four.
void cCrowdBoxNode::addScriptData(tMakeNodeData* data)
{
    tMakeCrowdBoxData* kind = static_cast<tMakeCrowdBoxData*>(data);
    if (kind->Type == kCrowd_Single) {
        if (StateNumSingles < 4) {
            Singles[StateNumSingles++] = kind;
        }
    } else if (kind->Type == kCrowd_Double) {
        if (StateNumDoubles < 4) {
            Doubles[StateNumDoubles++] = kind;
        }
    } else {
        if (StateNumQuads < 4) {
            Quads[StateNumQuads++] = kind;
        }
    }
}

// Takes the instance's matrices and lays the rows out along it, then gives every block a random kind, frame and
// pictures.
void cCrowdBoxNode::layOut()
{
    if (StateNumSingles <= 0 && StateNumDoubles <= 0 && StateNumQuads <= 0) {
        StateActive = 0;
        return;
    }
    tInstanceRecord* inst = Instance;
    Transform = inst->m_fmTransform;
    Transform.Rows[2].Vector.X = -Transform.Rows[2].Vector.X;
    Transform.Rows[2].Vector.Y = -Transform.Rows[2].Vector.Y;
    Transform.Rows[1].Vector.Z = 1.0f;
    Transform.Rows[1].Vector.X = 0.0f;
    Transform.Rows[1].Vector.Y = 0.0f;
    Transform.Rows[0].Vector.Z = 0.0f;
    Transform.Rows[3].Vector.Z = 0.0f;
    Across = t4Vector(inst->m_fmTransform.Rows[0].Vector.X, inst->m_fmTransform.Rows[0].Vector.Y,
                      inst->m_fmTransform.Rows[0].Vector.Z, inst->m_fmTransform.Rows[0].Vector.W) * 200.0f;
    Back = t4Vector(inst->m_fmTransform.Rows[2].Vector.X, inst->m_fmTransform.Rows[2].Vector.Y,
                    inst->m_fmTransform.Rows[2].Vector.Z, inst->m_fmTransform.Rows[2].Vector.W) * -StateDepth;
    Origin = getMatrixPosition(inst->m_fmTransform);
    chooseRowTypes(StateDetail);
    tCrowdRow* row = Rows;
    for (int i = 0; i < 3; i++, row++) {
        tCrowdBlock* block = row->Blocks;
        for (int j = 0; j < 4; j++, block++) {
            block->Kind = pickKind(row);
            block->Frame = row->NumKinds > 0 ? Chance.random() % row->NumKinds : 0;
            block->Texture[0] = Chance.random() & 7;
            block->Texture[1] = Chance.random() & 7;
        }
    }
    animate();
    StateActive = 1;
}

// A kind of the row's, by the kinds' chances; the first when none takes the draw.
int cCrowdBoxNode::pickKind(tCrowdRow* row)
{
    float draw = (Chance.random() >> 9) * (1000.0f / 8388608.0f);
    for (int i = 0; i < row->NumKinds; i++) {
        if (draw <= row->Kinds[i]->Chance) {
            return i;
        }
    }
    return 0;
}

// Picks the type each row is drawn with: the further away, the wider the models. A type the node has no kinds of
// is replaced by another.
void cCrowdBoxNode::chooseRowTypes(int detail)
{
    int fine = 0;
    int medium = 1;
    int coarse = 2;
    StateDetail = detail;
    if (StateNumSingles == 0) {
        fine = 1;
        if (StateNumDoubles == 0) {
            fine = 2;
            medium = 2;
        }
    } else if (StateNumDoubles == 0) {
        medium = 2;
        if (StateNumQuads == 0) {
            medium = 0;
            coarse = 0;
        }
    } else if (StateNumQuads == 0) {
        coarse = medium;
    }
    int row0;
    int row1;
    int row2;
    switch (StateDetail) {
    case 0:
        row0 = medium;
        row1 = fine;
        row2 = fine;
        break;
    case 1:
        row0 = medium;
        row1 = medium;
        row2 = fine;
        break;
    case 2:
        row0 = coarse;
        row1 = medium;
        row2 = fine;
        break;
    case 3:
        row0 = coarse;
        row1 = medium;
        row2 = medium;
        break;
    case 4:
        row0 = coarse;
        row1 = coarse;
        row2 = medium;
        break;
    case 5:
    default:
        row0 = coarse;
        row1 = coarse;
        row2 = coarse;
        break;
    }
    if (row0 == 1) {
        setupDoubleRow(0);
    } else if (row0 == 2) {
        setupQuadRow(0);
    } else {
        setupSingleRow(0);
    }
    if (row1 == 1) {
        setupDoubleRow(1);
    } else if (row1 == 2) {
        setupQuadRow(1);
    } else {
        setupSingleRow(1);
    }
    if (row2 == 1) {
        setupDoubleRow(2);
    } else if (row2 == 2) {
        setupQuadRow(2);
    } else {
        setupSingleRow(2);
    }
}

// A row of four people who are drawn one by one.
void cCrowdBoxNode::setupSingleRow(int rowIndex)
{
    tCrowdRow* row = &Rows[rowIndex];
    if (StateNumSingles != 0) {
        row->NumModels = 4;
        row->Width = 1;
        row->NumKinds = StateNumSingles;
        row->Kinds = Singles;
        row->Visible = 1;
        t4Vector position = Back * static_cast<float>(rowIndex);
        position -= Across * 1.5f;
        tCrowdBlock* block = row->Blocks;
        for (int i = 0; i < 4; i++, block++) {
            block->Position = Origin + position;
            position += Across;
        }
    } else {
        row->Visible = 0;
    }
}

// A row of four people in two pairs.
void cCrowdBoxNode::setupDoubleRow(int rowIndex)
{
    tCrowdRow* row = &Rows[rowIndex];
    if (StateNumDoubles != 0) {
        row->Width = 2;
        row->NumModels = 2;
        row->NumKinds = StateNumDoubles;
        row->Kinds = Doubles;
        row->Visible = 1;
        t4Vector position = Back * static_cast<float>(rowIndex);
        position -= Across;
        tCrowdBlock* block = row->Blocks;
        for (int i = 0; i < 4; i += 2, block += 2) {
            block->Position = Origin + position;
            position += Across * 2.0f;
            block->Kind %= row->NumKinds;
        }
    } else {
        row->Visible = 0;
    }
}

// A row of four people in one picture.
void cCrowdBoxNode::setupQuadRow(int rowIndex)
{
    tCrowdRow* row = &Rows[rowIndex];
    if (StateNumQuads != 0) {
        row->Width = 4;
        row->NumModels = 1;
        row->NumKinds = StateNumQuads;
        row->Kinds = Quads;
        row->Visible = 1;
        t4Vector position = Back * static_cast<float>(rowIndex);
        tCrowdBlock* block = row->Blocks;
        for (int i = 0; i < 4; i += 4, block += 4) {
            block->Position = Origin + position;
            block->Kind %= row->NumKinds;
        }
    } else {
        row->Visible = 0;
    }
}

// A script's signal: lays out the people, or one for every node.
void cCrowdBoxNode::signal(int signal, float arg)
{
    if (signal == kCrowdBoxSignal_Start) {
        layOut();
    } else {
        cControllerNode::signal(signal, arg);
    }
}

void cCrowdBoxNode::lookFrom(float distance)
{
    int detail = distance < 100000.0f ? static_cast<int>(distance * 0.00128f) : 5;
    if (detail > 5) {
        detail = 5;
    }
    if (StateActive && detail != StateDetail) {
        chooseRowTypes(detail);
    }
}

// ONLINE: from render.
void cCrowdBoxNode::show(std::vector<tShown>* out) const
{
    if (!StateActive) {
        return;
    }
    for (const tCrowdRow& row : Rows) {
        if (!row.Visible) {
            continue;
        }
        for (int i = 0; i < 4; i += row.Width) {
            const tCrowdBlock& block = row.Blocks[i];
            if (block.Kind < 0 || block.Kind >= row.NumKinds || block.Frame < 0 || block.Frame >= 9) {
                continue; // the row has just become of another type, with fewer kinds
            }
            tShown shown = {};
            shown.Model = findCourseInstance(&gCourseData, row.Kinds[block.Kind]->Frames[block.Frame]);
            if (!shown.Model) {
                continue;
            }
            shown.Transform = Transform;
            shown.Transform.Rows[3] = block.Position;
            shown.Transform.Rows[3].Vector.W = 1.0f;
            for (int j = 0; j < row.Width; j++) {
                shown.Pictures[shown.NumPictures++] = row.Blocks[i + j].Texture[0];
                shown.Pictures[shown.NumPictures++] = row.Blocks[i + j].Texture[1];
            }
            out->push_back(shown);
        }
    }
}

// Starts one for an instance, from the script's data.
cUVScrollTexFlipNode::cUVScrollTexFlipNode(const int bucket, tInstanceRecord* inst, tMakeUVScrollTexFlipData* data)
    : cUVScrollNode(bucket, ATYPE_UVSCROLLTEXFLIP, inst, data)
{
    StateFlipRate = data->FlipSpeed * (1.0f / 60.0f);
    StateFlipTime = 0;
    if (data->StartId < StateFlipTime) {
        StateFlipTexture = EA::Math::floatToInt(EA::Math::fCeil(frand(StateFlipTime, StateFlipTime + 7.0f)));
    } else {
        StateFlipTexture = data->StartId;
    }
    if (data->StartId == -2.0f) {
        StateFlipRandom = 1;
    } else {
        StateFlipRandom = 0;
    }
    TexFlip.init(Instance, StateFlipTexture);
}

// Flips the texture when it is time, and scrolls as cUVScrollNode does.
void cUVScrollTexFlipNode::update()
{
    if (StateFlipRate > 0.0f) {
        StateFlipTime += tickStep(StateFlipRate);
        if (StateFlipTime >= 1.0f) {
            StateFlipTime -= 1.0f;
            if (StateFlipRandom && TexFlip.getNumTextures() >= 2) {
                StateFlipTexture = EA::Math::floatToInt(EA::Math::fCeil(frand(0.0f,
                                                                              static_cast<float>(TexFlip.getNumTextures() - 1))));
            } else {
                StateFlipTexture++;
                if (StateFlipTexture >= TexFlip.getNumTextures()) {
                    StateFlipTexture = 0;
                }
            }
            TexFlip.setTexIndex(StateFlipTexture);
        }
    }
    cUVScrollNode::update();
}

// Signals 0x15 to 0x17 are the texture flip node's 1 to 3.
void cUVScrollTexFlipNode::signal(int signal, float arg)
{
    if (signal == kUVScrollTexFlipSignal_SetSpeed) {
        StateFlipRate = arg;
    } else if (signal == kUVScrollTexFlipSignal_SetTexture) {
        if (arg >= 0.0f && arg <= 7.0f) {
            StateFlipTexture = EA::Math::floatToInt(EA::Math::fCeil(arg));
            TexFlip.setTexIndex(StateFlipTexture);
        }
    } else if (signal == kUVScrollTexFlipSignal_NextTexture) {
        StateFlipTexture++;
        if (StateFlipTexture >= TexFlip.getNumTextures()) {
            StateFlipTexture = 1;
        }
        TexFlip.setTexIndex(StateFlipTexture);
    } else {
        cUVScrollNode::signal(signal, arg);
    }
}

// The pieces fly off with the script's velocity, or with the hit's when the script gives none.
cMeshAnimNode::cMeshAnimNode(const int bucket, tInstanceRecord* inst, tMakeMeshAnimData* data,
                             const tCollideInfo* collide)
    : cControllerNode(bucket, ATYPE_MESHANIM, inst)
{
    Type = data->Type;
    StateLife = EA::Math::floatToInt(data->Life * 60.0f);
    Drag = data->Drag;
    Disperse = t4Vector(data->DisperseX, data->DisperseY, data->DisperseZ, 0.0f);
    if (data->VelX == 0.0f && data->VelY == 0.0f && data->VelZ == 0.0f) {
        if (collide) {
            InitVel = collide->Direct * EA::Math::fAbs(collide->Vel);
        } else {
            InitVel = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        }
        InitVel *= 0.8f;
    } else {
        InitVel = t4Vector(data->VelX, data->VelY, data->VelZ, 0.0f);
    }
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    init();
}

// Gives each mesh one of four rotations, which start as the instance's and get a random spin (rate and unit
// axis), and a velocity: the initial velocity per tick plus a random spread of up to Disperse per second (x and
// y in either direction).
void cMeshAnimNode::init()
{
    MeshActive = 1;
    const tMdrModelFile* model = getModel(Instance);
    size_t count = static_cast<size_t>(model->NumMeshes);
    Pos.resize(count);
    Center.resize(count);
    Vel.resize(count);
    Rotation.resize(count);
    for (int& rotation : Rotation) {
        rotation = BXrand() & 3;
    }
    tPose pose(turnOf(Instance->m_fmTransform));
    for (int i = 0; i < 4; i++) {
        Qrot[i] = pose.Q;
        Angle[i] = frand(2.0f, 10.0f) * (1.0f / 60.0f);
        // ONLINE: one by one, last first as MSVC takes arguments; compilers choose their order, and all machines need the same.
        const float alongZ = frand(-1.0f, 1.0f), alongY = frand(-1.0f, 1.0f), alongX = frand(-1.0f, 1.0f);
        Axis[i] = t4Vector(alongX, alongY, alongZ, 0.0f);
        Axis[i] = !Axis[i];
    }
    for (int j = 0; j < model->NumMeshes; j++) {
        const tMdrMesh* mesh = model->Meshes[j];
        Center[j] = t4Vector(mesh->Max + mesh->Min, 0.0f) * 0.5f;
        Pos[j] = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        float vx = frand(0.0f, Disperse.Vector.X) * (1.0f / 60.0f);
        if (BXrand() & 1) {
            vx = -vx;
        }
        float vy = frand(0.0f, Disperse.Vector.Y) * (1.0f / 60.0f);
        if (BXrand() & 1) {
            vy = -vy;
        }
        float vz = frand(0.0f, Disperse.Vector.Z) * (1.0f / 60.0f);
        Vel[j] = InitVel * (1.0f / 60.0f);
        Vel[j] += t4Vector(vx, vy, vz, 0.0f);
    }
}

// Counts the life down (going at zero), then spins the four rotations about their axes and lets the meshes fall.
void cMeshAnimNode::update()
{
    if ((StateLife -= tickFrame60()) <= 0) {
        makeThisDead();
        return;
    }
    if (MeshActive) {
        for (int i = 0; i < 4; i++) {
            Qrot[i].rotate(Axis[i], tickStep(Angle[i]));
            Qrot[i].normalize();
        }
        const tMdrModelFile* model = getModel(Instance);
        for (int j = 0; j < model->NumMeshes; j++) {
            Pos[j] += Vel[j] * port_tick_scale;
            Vel[j] += t4Vector(0.0f, 0.0f, Drag * tickStep(-980.0f * (1.0f / 60.0f)), 0.0f);
        }
    }
}

// Goes, without a script.
void cMeshAnimNode::expire(const bool runscript)
{
    makeThisDead();
}

// The same when no rider is near.
void cMeshAnimNode::loseFocus()
{
    makeThisDead();
}

// ONLINE: from render: each mesh turned about the middle of its box by its rotation and moved by how far it has flown.
int cMeshAnimNode::pose(t4Matrix* meshes)
{
    if (!MeshActive) {
        return -1;
    }
    t4Matrix size = inverseOf(turnOf(Instance->m_fmTransform)) * Instance->m_fmTransform;
    t4Vector at = Instance->getPosition();
    for (size_t j = 0; j < Rotation.size(); j++) {
        t4Matrix rotation;
        Qrot[Rotation[j]].matrix(rotation);
        meshes[j] = rotation * size;
        t4Vector place = Instance->m_fmTransform * Center[j];
        t4Vector delta = place - meshes[j] * Center[j];
        t4Vector offset = at + Pos[j] + delta;
        offset.Vector.W = 1.0f;
        meshes[j].Rows[3] = offset;
    }
    return 1;
}

} // namespace ssx::online::ssx1::game
