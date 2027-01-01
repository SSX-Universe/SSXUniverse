// Copied from SSX Tricky's decomp (object/railmannode.cpp): changed only to run in SSX Online (// ONLINE:), drawing left to pose, scroll, look and grid.
#include "common.h"
#include "object/railmannode.h"
#include "object/animobject.h"
#include "object/scriptnode.h"
#include "bx/bxutil.h"
#include "math/eamath.h"
#include "ps2/tick.h"

namespace ssx::online::tricky::game {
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

// Where each mesh of an instance is while nothing animates it (cPS2GraphicsMan::RenderModel).
void stillPose(const tInstanceRecord* inst, const t4Matrix& transform, t4Matrix* meshes)
{
    const tModelMesh* mesh = inst->m_Model->m_Meshes;
    for (int i = 0; i < inst->m_Model->m_iNumMeshes; i++, mesh++) {
        const t4Matrix& own = mesh->Matrix ? *mesh->Matrix : t4Matrix::Identity;
        meshes[i] = own * (mesh->Parent != -1 ? meshes[mesh->Parent] : transform);
    }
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
    translate(pose.P, pose.Q.xform(COMOffset));
    setPose(pose);
    updateMOI();
    updateImplicit();
    ContactElastic = 0.0f;
    ViscousDrag = 0.0f;
    ContactFriction = 0.5f;
    StopContactSpeed = kph2cps(10.0f);
    BoxMin = SphTree.transCenter
                 - t4Vector(SphTree.GetRadius(), SphTree.GetRadius(), SphTree.GetRadius(), 0.0f);
    BoxMax = SphTree.transCenter
                 + t4Vector(SphTree.GetRadius(), SphTree.GetRadius(), SphTree.GetRadius(), 0.0f);
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_CAN_BE_HIT) | INST_HIT_BY_NODE;
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    Instance->m_iFlags |= INST_VISIBLE;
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

// Knocks it away: half the hit's velocity and an upward kick that is larger for light rollers, spinning about the
// reflected direction.
void cRollerNode::Collision(const tCollideInfo* info, const tIntersectInfo* intersect)
{
    HitFrequency = 0.0f;
    StateUnknown30 = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    float addZ = 5000.0f / Mass + 100.0f;
    if (addZ > 600.0f) {
        addZ = 600.0f;
    }
    setV(info->Vel * info->Direct / 2.0f + t4Vector(0.0f, 0.0f, addZ, 0.0f));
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
    translate(pose.P, -Pose.Q.xform(COMOffset));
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
    t4Matrix size = Instance->m_fmTransform * inverseOf(turnOf(Instance->m_fmTransform));
    stillPose(Instance, size * now, meshes);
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

// ONLINE: 0 for one that the course hasn't got.
tSplineRecord* getRail(cCourseRefMan* man, int id)
{
    return id >= 0 && id < man->Header->NumSplines ? man->getSpline(id) : 0;
}

cRailNode::cRailNode(const int bucket, tInstanceRecord* inst, tMakeRailData* data) : cControllerNode(bucket, ATYPE_RAIL, inst)
{
    StateRail = data->Rail;
    StateTime = EA::Math::floatToInt(data->Time * 60.0f);
    unsigned int flags = Instance->m_iFlags;
    flags &= ~INST_DRAWN_BY_COURSE;
    flags |= INST_DRAWN_BY_NODE;
    flags &= ~INST_CAN_BE_HIT;
    flags |= INST_HIT_BY_NODE;
    StateEnable = data->Enable != 0;
    Instance->m_iFlags = flags;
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
    tSplineRecord* rail = getRail(&gCourseData.Resolver.RefMan, StateRail);
    if (rail) {
        unsigned int flags = rail->m_iFlags;
        rail->m_iFlags = (flags & RAIL_START_FLAGS) | (flags >> RAIL_START_SHIFT);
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
    if (getRail(&gCourseData.Resolver.RefMan, StateRail)) {
        getRail(&gCourseData.Resolver.RefMan, StateRail)->m_iFlags |= RAIL_ON;
    }
}

void cRailNode::disableRail()
{
    if (getRail(&gCourseData.Resolver.RefMan, StateRail)) {
        getRail(&gCourseData.Resolver.RefMan, StateRail)->m_iFlags &= ~RAIL_ON;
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
// the ground plane and pushes them along. Also notes where they came in, for the boost at the end of the tube.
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
        // Which end of the tube is it? More than 10 m above the floor the side of the middle counts.
        if (IsBoosted[rider->AIIndex] == 0) {
            tInstanceRecord* inst = Instance;
            int end = kTubeEnd_Low;
            if (rider->Position.Vector.Z - inst->m_fvMin.Vector.Z > 1000.0f) {
                end = kTubeEnd_HighInFront;
                t4Vector min(inst->m_fvMin.Vector.X, inst->m_fvMin.Vector.Y, 0.0f, 1.0f);
                t4Vector max(inst->m_fvMax.Vector.X, inst->m_fvMax.Vector.Y, 0.0f, 1.0f);
                t4Vector center = min + (max - min) * 0.5f;
                t4Vector position(rider->Position.Vector.X, rider->Position.Vector.Y, 0.0f, 1.0f);
                t4Vector axis = inst->m_fmTransform * t4Vector(1.0f, 0.0f, 0.0f, 0.0f);
                axis.Vector.Z = 0.0f;
                if ((position - center) * axis < 0.0f) {
                    end = kTubeEnd_HighBehind;
                }
            }
            rider->TubeEnd = end;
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

cTubeEndBoostNode::cTubeEndBoostNode(const int bucket, tInstanceRecord* inst, tMakeTubeEndBoostData* data)
    : cBoostNode(bucket, ATYPE_TUBEENDBOOST, inst, data)
{
    EndBoosts[0] = t4Vector(data->EndBoosts[0][0], data->EndBoosts[0][1], data->EndBoosts[0][2], 0.0f);
    EndBoosts[1] = t4Vector(data->EndBoosts[1][0], data->EndBoosts[1][1], data->EndBoosts[1][2], 0.0f);
    EndBoosts[2] = t4Vector(data->EndBoosts[2][0], data->EndBoosts[2][1], data->EndBoosts[2][2], 0.0f);
    EndSpeeds[0] = data->EndSpeeds[0] * 100.0f;
    EndSpeeds[1] = data->EndSpeeds[1] * 100.0f;
    EndSpeeds[2] = data->EndSpeeds[2] * 100.0f;
    IsTouching.assign(cCoursePlay::Playing->Riders.size(), 0);
    Directions.assign(cCoursePlay::Playing->Riders.size(), t4Vector(NOT_PICKED, NOT_PICKED, NOT_PICKED, 0.0f));
}

// Pushes a rider along the direction and up to the speed of the end the rider was given.
void cTubeEndBoostNode::applyBoost(cBoarder* rider)
{
    t4Vector& direction = Directions[static_cast<size_t>(rider->AIIndex)];
    if (direction.Vector.X == NOT_PICKED) {
        direction = EndBoosts[rider->TubeEnd];
        direction = !direction;
    }
    t4Vector& velocity = rider->Velocity;
    float speed = EndSpeeds[rider->TubeEnd] - velocity * direction;
    if (speed > 0.0f) {
        t4Vector push = direction * boostPush(speed, Drag, direction);
        velocity += push;
    }
    IsTouching[static_cast<size_t>(rider->AIIndex)] = 1;
}

void cTubeEndBoostNode::boostStart()
{
    IsTouching.assign(cCoursePlay::Playing->Riders.size(), 0);
}

// A rider who has left it gets a direction by how they entered the tube the next time.
void cTubeEndBoostNode::boostEnd()
{
    if (Time <= 0) {
        for (int i = 0; i < static_cast<int>(cCoursePlay::Playing->Riders.size()); i++) {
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
    Tolerance = data->Tolerance;
    IsLifted.assign(cCoursePlay::Playing->Riders.size(), 0);
    OverlapBox.setBounds(&Instance->m_fvMin, &Instance->m_fvMax);
}

cZBoostNode::~cZBoostNode()
{
}

// Lifts the riders that touched it straight up until they are at its height; from Tolerance below on they are put there at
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
                if (Height - height < Tolerance) {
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

cFlagNode::cFlagNode(const int bucket, tInstanceRecord* inst, tMakeFlagData* data) : cControllerNode(bucket, ATYPE_FLAG, inst)
{
    FlagData = data;
    setupFlag();
}

// Reads the wave from the script data and builds the flag's 8 by 2 grid from the instance's first quad.
void cFlagNode::setupFlag()
{
    Type = FlagData->Type;
    PhaseStep = FlagData->WaveSpeed * (1.0f / 60.0f);
    WaveHeight = FlagData->WaveHeight;
    Life = EA::Math::floatToInt(FlagData->Time * 60.0f);
    if (WaveHeight == -1.0f) {
        WaveHeight = frand(5.0f, 50.0f) * (1.0f / 60.0f);
    }
    // Tested after the division by 60, so a speed of -1 in the script isn't a random one.
    if (PhaseStep == -1.0f) {
        PhaseStep = frand(0.5f, 2.0f) * (1.0f / 60.0f);
    }
    Phase = frand(0.0f, 1.0f);
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    const tModelRecord* model = Instance->m_Model;
    t3Vector pos[4];
    t3Vector normals[4];
    GridMesh = cCoursePlay::Playing->Ground->quadOf(Instance, pos, normals); // ONLINE:
    if (!GridMesh) {
        return;
    }
    DrawScale = model->Scale;
    if (DrawScale.Vector.X < 1.0f) {
        DrawScale.Vector.X = 1.0f;
    }
    // The vertices are kept with an x 250 times smaller, which the scale makes up for when it is drawn.
    DrawScale.Vector.X *= 250.0f;
    WaveHeight /= DrawScale.Vector.X;
    for (int i = 0; i < 4; i++) {
        pos[i].Vector.X *= 0.004f;
    }
    for (int column = 0; column < GRID_COLUMNS; column++) {
        GridVertices[column] = pos[0] + (pos[1] - pos[0]) * static_cast<float>(column) * (1.0f / (GRID_COLUMNS - 1));
        GridVertices[column + GRID_COLUMNS] =
            pos[2] + (pos[3] - pos[2]) * static_cast<float>(column) * (1.0f / (GRID_COLUMNS - 1));
    }
}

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

// Bends the grid into one sine wave that grows towards the free end: the last column, or the first when the type
// isn't 0.
void cFlagNode::updateGrid(t3Vector* verts) const
{
    if (GridMesh) {
        float phase = Phase * (-2.0f * EA::Math::kPi);
        t3Vector offsets[GRID_COLUMNS];
        if (Type == 0) {
            offsets[0] = t3Vector(0.0f, 0.0f, 0.0f);
            t3Vector* offset = &offsets[1];
            for (float i = 1.0f; i < static_cast<float>(GRID_COLUMNS); i += 1.0f) {
                float along = i * (1.0f / GRID_COLUMNS);
                float x = WaveHeight * along * fSin(phase + along * (2.0f * EA::Math::kPi));
                *offset++ = t3Vector(x, 0.0f, 0.0f);
            }
        } else {
            offsets[GRID_COLUMNS - 1] = t3Vector(0.0f, 0.0f, 0.0f);
            t3Vector* offset = &offsets[GRID_COLUMNS - 2];
            for (float i = 1.0f; i < static_cast<float>(GRID_COLUMNS); i += 1.0f) {
                float along = i * (1.0f / GRID_COLUMNS);
                float x = WaveHeight * along * fSin(phase + along * (2.0f * EA::Math::kPi));
                *offset-- = t3Vector(x, 0.0f, 0.0f);
            }
        }
        for (int i = 0; i < GRID_COLUMNS; i++) {
            verts[i] = GridVertices[i] + offsets[i];
            verts[i + GRID_COLUMNS] = GridVertices[i + GRID_COLUMNS] + offsets[i];
        }
    }
}

// ONLINE: render
int cFlagNode::grid(t4Vector* verts) const
{
    if (!GridMesh) {
        return 0;
    }
    t3Vector bent[GRID_VERTICES];
    updateGrid(bent);
    t4Matrix transform = Instance->m_fmTransform.scale(t4Vector(DrawScale, 1.0f));
    for (int i = 0; i < GRID_VERTICES; i++) {
        verts[i] = transform * t4Vector(bent[i], 1.0f);
    }
    return GRID_VERTICES;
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

// Sets up the flying pieces of an instance: each mesh starts at its place in the world, with the frames of the
// animation that drove the instance if there was one, and init picks the spins and velocities.
cUVScrollTexFlipNode::cUVScrollTexFlipNode(const int bucket, tInstanceRecord* inst, tMakeUVScrollTexFlipData* data)
    : cUVScrollNode(bucket, ATYPE_UVSCROLLTEXFLIP, inst, data)
{
    FlipType = data->FlipType;
    FlipSpeed = data->FlipSpeed * (1.0f / 60.0f);
    BaseFlipSpeed = FlipSpeed;
    FlipTime = 0.0f;
    FlipDir = data->FlipDir;
    if (data->StartId < FlipTime) {
        TexIndex = EA::Math::floatToInt(EA::Math::fCeil(frand(0.0f, 8.0f)));
    } else {
        TexIndex = data->StartId;
    }
    if (data->StartId == -2.0f) {
        IsRandom = 1;
    } else {
        IsRandom = 0;
    }
    TexFlip.init(Instance, TexIndex);
}

// Flips the texture as cTexFlipNode does, then scrolls it.
void cUVScrollTexFlipNode::update()
{
    if (FlipSpeed > 0.0f) {
        FlipTime += tickStep(FlipSpeed);
        if (FlipTime >= 1.0f) {
            FlipTime -= 1.0f;
            if (FlipType == kTexFlip_Even) {
                if (FlipDir == 0) {
                    if (IsRandom && TexFlip.getNumTextures() > 1) {
                        TexIndex = EA::Math::floatToInt(
                            EA::Math::fCeil(frand(0.0f, static_cast<float>(TexFlip.getNumTextures() - 1))));
                    } else {
                        TexIndex++;
                        if (TexIndex >= TexFlip.getNumTextures()) {
                            TexIndex = 0;
                        }
                    }
                } else {
                    if (IsRandom && TexFlip.getNumTextures() > 1) {
                        TexIndex = EA::Math::floatToInt(
                            EA::Math::fCeil(frand(0.0f, static_cast<float>(TexFlip.getNumTextures() - 1))));
                    } else {
                        TexIndex--;
                        if (TexIndex < 0) {
                            TexIndex = TexFlip.getNumTextures() - 1;
                        }
                    }
                }
            } else if (FlipType == kTexFlip_Wait) {
                FlipType = kTexFlip_Flicker;
                TexIndex++;
                FlipSpeed = 1.0f / 6.0f;
                if (TexIndex >= TexFlip.getNumTextures()) {
                    TexIndex = 0;
                }
            } else if (FlipType == kTexFlip_Flicker) {
                FlipSpeed = BaseFlipSpeed * frand(0.25f, 1.0f);
                FlipType = kTexFlip_Wait;
                TexIndex++;
                if (TexIndex >= TexFlip.getNumTextures()) {
                    TexIndex = 0;
                }
            }
            TexFlip.setTexIndex(TexIndex);
        }
    }
    cUVScrollNode::update();
}

void cUVScrollTexFlipNode::signal(int signal, float arg)
{
    if (signal == kUVScrollTexFlipSignal_SetSpeed) {
        cUVScrollTexFlipNodeState::FlipSpeed = arg;
    } else if (signal == kUVScrollTexFlipSignal_SetTexture) {
        if (arg >= 0.0f && arg < 9.0f) {
            cUVScrollTexFlipNodeState::TexIndex = EA::Math::floatToInt(EA::Math::fCeil(arg));
            TexFlip.setTexIndex(cUVScrollTexFlipNodeState::TexIndex);
        }
    } else if (signal == kUVScrollTexFlipSignal_NextTexture) {
        cUVScrollTexFlipNodeState::TexIndex++;
        if (cUVScrollTexFlipNodeState::TexIndex >= TexFlip.getNumTextures()) {
            cUVScrollTexFlipNodeState::TexIndex = 1;
        }
        TexFlip.setTexIndex(cUVScrollTexFlipNodeState::TexIndex);
    } else {
        cUVScrollNode::signal(signal, arg);
    }
}

// Sets up the flying pieces of an instance: each mesh starts at its place in the world, with the frames of the
// animation that drove the instance if there was one, and init picks the spins and velocities.
cMeshAnimNode::cMeshAnimNode(const int bucket, tInstanceRecord* inst, tMakeMeshAnimData* data,
                             const tCollideInfo* collide, cControllerNode* parent)
    : cControllerNode(bucket, ATYPE_MESHANIM, inst)
{
    Type = data->Type;
    StateLife = EA::Math::floatToInt(data->Life * 60.0f);
    Drag = data->Drag;
    WasInView = 0;
    LightPlace = 0;
    tModelRecord* model = Instance->m_Model;
    const tModelMesh* meshes = model->m_Meshes;
    t4Matrix matrices[MAX_MODEL_MESHES];
    if (parent && parent->isAnimObject()) {
        const tModelMesh* mesh = meshes;
        cAnimObjectNode* anim = static_cast<cAnimObjectNode*>(parent);
        int frame = 0;
        anim->getFrameCount(); // the original asks for it too, and does nothing with it
        for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
            if (mesh->Animation) {
                int parentMesh = mesh->Parent;
                if (parentMesh != -1) {
                    matrices[i] = *anim->getFrameMatrix(frame++) * matrices[parentMesh];
                } else {
                    matrices[i] = *anim->getFrameMatrix(frame++);
                }
            } else {
                if (mesh->Matrix) {
                    matrices[i] = *mesh->Matrix;
                } else {
                    matrices[i] = t4Matrix::Identity;
                }
                if (mesh->Parent != -1) {
                    matrices[i] = matrices[i] * matrices[mesh->Parent];
                }
            }
        }
    } else {
        const tModelMesh* mesh = meshes;
        for (int i = 0; i < model->m_iNumMeshes; i++, mesh++) {
            if (mesh->Matrix) {
                matrices[i] = *mesh->Matrix;
            } else {
                matrices[i] = t4Matrix::Identity;
            }
            if (mesh->Parent != -1) {
                matrices[i] = matrices[i] * matrices[mesh->Parent];
            }
        }
    }
    for (int i = 0; i < model->m_iNumMeshes; i++) {
        tPose pose(turnOf(matrices[i] * Instance->m_fmTransform));
        Qrot[i] = pose.Q;
        Pos[i] = pose.P;
    }
    Disperse = t4Vector(data->DisperseX, data->DisperseY, data->DisperseZ, 0.0f);
    if (data->VelX == 0.0f && data->VelY == 0.0f && data->VelZ == 0.0f) {
        if (collide) {
            InitVel = EA::Math::fAbs(collide->Vel) * collide->Direct;
        } else {
            InitVel = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
        }
    } else {
        InitVel = Instance->m_fmTransform * t4Vector(data->VelX, data->VelY, data->VelZ, 0.0f);
    }
    InitVel *= data->VelScale;
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    init();
}

cMeshAnimNode::~cMeshAnimNode()
{
    if (LightPlace) {
        delete[] LightPlace;
    }
}

// Gives each mesh a random spin (rate and unit axis) and a velocity: the initial velocity per tick plus a random
// spread of up to Disperse per second (x and y in either direction).
void cMeshAnimNode::init()
{
    tModelRecord* model = Instance->m_Model;
    MeshActive = 1;
    for (int i = 0; i < model->m_iNumMeshes; i++) {
        Angle[i] = frand(2.0f, 10.0f) * (1.0f / 60.0f);
        // ONLINE: one by one, last first as MSVC takes arguments; compilers choose their order, and all machines need the same.
        const float alongZ = frand(-1.0f, 1.0f), alongY = frand(-1.0f, 1.0f), alongX = frand(-1.0f, 1.0f);
        Axis[i] = t4Vector(alongX, alongY, alongZ, 0.0f);
        Axis[i] = !Axis[i];
    }
    for (int j = 0; j < model->m_iNumMeshes; j++) {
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

// Counts the life down (expiring at zero), then spins each mesh about its axis and lets it fall.
void cMeshAnimNode::update()
{
    if (StateLife <= 0 || (StateLife -= tickFrame60()) <= 0) {
        MeshActive = 0;
        if (Type != kMeshAnim_ReturnsOnLoseFocus) {
            expire(true); // ONLINE: last, as the node may go
        }
        return;
    }
    if (MeshActive) {
        tModelRecord* model = Instance->m_Model;
        for (int i = 0; i < model->m_iNumMeshes; i++) {
            Qrot[i].rotate(Axis[i], tickStep(Angle[i]));
            Qrot[i].normalize();
        }
        for (int i = 0; i < model->m_iNumMeshes; i++) {
            Pos[i] += Vel[i] * port_tick_scale;
            Vel[i] += t4Vector(0.0f, 0.0f, Drag * tickStep(-980.0f * (1.0f / 60.0f)), 0.0f);
        }
    }
}

void cMeshAnimNode::loseFocus()
{
    if (Type == kMeshAnim_ReturnsOnLoseFocus) {
        Instance->m_iFlags &= INST_START_FLAGS | INST_GROUP_ACTIVE;
        Instance->m_iFlags |= Instance->m_iFlags >> INST_START_SHIFT;
        Instance->m_iFlags |= INST_DRAWN_BY_COURSE;
        delete this;
    } else {
        makeThisDead();
    }
}

// ONLINE: from render: each mesh at its own place and rotation.
int cMeshAnimNode::pose(t4Matrix* meshes)
{
    if (!MeshActive) {
        return -1;
    }
    for (int i = 0; i < Instance->m_Model->m_iNumMeshes; i++) {
        Qrot[i].matrix(meshes[i], Pos[i]);
    }
    return 1;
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
    } else if (Life > 0) {
        if (--Life == 0) {
            expire(false);
        }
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
    ScriptDelay = HIT_DELAY_TICKS;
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
    if (tickFrame60() && ScriptDelay > 0) {
        ScriptDelay--;
    }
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

void cUVScrollNode::onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    if (ScriptDelay <= 0) {
        runCollideScript(rider, start, end);
        ScriptDelay = HIT_DELAY_TICKS;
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

static float bendtable[8] = { 0.0f, 0.38267f, 0.7071f, 0.92387f, 0.92387f, 0.7071f, 0.38267f, 0.0f };

cTexFlip::cTexFlip()
{
    TexIndex = 0;
    NumTexFlipMaterials = 0;
}

void cTexFlip::init(tInstanceRecord* inst, int texIndex)
{
    for (int i = 0; i < inst->m_MaterialBlock->NumMaterials; i++) {
        const tTextureList* flip = inst->m_MaterialBlock->Materials[i].m_pMaterial->TextureFlipList;
        if (flip) {
            NumTexFlipMaterials = flip->Count;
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
    TexIndex = index;
}

cTexFlipNode::cTexFlipNode(const int bucket, tInstanceRecord* inst, tMakeTexFlipData* data)
    : cControllerNode(bucket, ATYPE_TEXFLIP, inst)
{
    Life = EA::Math::floatToInt(data->Life * 60.0f);
    Speed = data->Speed * (1.0f / 60.0f);
    IsShown = true;
    Dir = data->Dir;
    Time = 0;
    BaseSpeed = Speed;
    Type = data->Type;
    ScriptDelay = HIT_DELAY_TICKS;
    if (data->StartId < Time) {
        TexIndex = EA::Math::floatToInt(EA::Math::fCeil(frand(0.0f, 8.0f)));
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

// Shows the next texture each time the timer passes 1. An even flip steps forwards or backwards, or picks a random
// texture. The other two types take turns: a texture stays for a random time, the next one for six frames.
void cTexFlipNode::update()
{
    if (tickFrame60() && ScriptDelay > 0) {
        ScriptDelay--;
    }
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
            if (Type == kTexFlip_Even) {
                if (Dir == 0) {
                    if (IsRandom && TexFlip.getNumTextures() > 1) {
                        TexIndex = EA::Math::floatToInt(
                            EA::Math::fCeil(frand(0.0f, static_cast<float>(TexFlip.getNumTextures() - 1))));
                    } else {
                        TexIndex++;
                        if (TexIndex >= TexFlip.getNumTextures()) {
                            TexIndex = 0;
                        }
                    }
                } else {
                    if (IsRandom && TexFlip.getNumTextures() > 1) {
                        TexIndex = EA::Math::floatToInt(
                            EA::Math::fCeil(frand(0.0f, static_cast<float>(TexFlip.getNumTextures() - 1))));
                    } else {
                        TexIndex--;
                        if (TexIndex < 0) {
                            TexIndex = TexFlip.getNumTextures() - 1;
                        }
                    }
                }
            } else if (Type == kTexFlip_Wait) {
                Type = kTexFlip_Flicker;
                TexIndex++;
                Speed = 1.0f / 6.0f;
                if (TexIndex >= TexFlip.getNumTextures()) {
                    TexIndex = 0;
                }
            } else if (Type == kTexFlip_Flicker) {
                Speed = BaseSpeed * frand(0.25f, 1.0f);
                Type = kTexFlip_Wait;
                TexIndex++;
                if (TexIndex >= TexFlip.getNumTextures()) {
                    TexIndex = 0;
                }
            }
            TexFlip.setTexIndex(TexIndex);
        }
    }
}

void cTexFlipNode::onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    if (ScriptDelay <= 0) {
        runCollideScript(rider, start, end);
        ScriptDelay = HIT_DELAY_TICKS;
    }
}

void cTexFlipNode::signal(int signal, float arg)
{
    switch (signal) {
    case kTexFlipSignal_SetSpeed:
        Speed = arg;
        break;
    case kTexFlipSignal_SetTexture:
        if (arg >= 0.0f && arg < 9.0f) {
            TexIndex = EA::Math::floatToInt(EA::Math::fCeil(arg));
            TexFlip.setTexIndex(TexIndex);
        }
        break;
    case kTexFlipSignal_NextTexture:
        TexIndex++;
        if (TexIndex >= TexFlip.getNumTextures()) {
            TexIndex = 1;
        }
        TexFlip.setTexIndex(TexIndex);
        break;
    case kTexFlipSignal_Show:
        IsShown = arg != 0.0f;
        break;
    default:
        cControllerNode::signal(signal, arg);
        break;
    }
}

// A fence that something hit.
cFenceNode::cFenceNode(const int bucket, tInstanceRecord* inst, tMakeFenceData* data, const tCollideInfo* collide)
    : cControllerNode(bucket, ATYPE_FENCE, inst)
{
    FenceData = data;
    setupFence();
    float force = 0.0f;
    NextPropTime = 0;
    PrevPropTime = 0;
    if (GridMesh) {
        t4Vector axis = !(Instance->m_fmTransform * t4Vector(1.0f, 0.0f, 0.0f, 0.0f));
        force = axis * collide->Direct;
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

cFenceNode::cFenceNode(const int bucket, tInstanceRecord* inst, tMakeFenceData* data, bool next, float force)
    : cControllerNode(bucket, ATYPE_FENCE, inst)
{
    FenceData = data;
    setupFence();
    setForce(force);
    NextPropTime = FENCE_WAVE_TICKS;
    PrevPropTime = FENCE_WAVE_TICKS;
}

void cFenceNode::makeNeighbour(tInstanceRecord* pInst, bool bNext)
{
    if (GridMesh && pInst) {
        float force;
        if (ForceStep < 0.0f) {
            force = ForceMax * 0.4f; // the wave gets weaker from fence to fence
        } else {
            force = ForceMax * -0.4f;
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
        } else if (EA::Math::fAbs(force) >= 0.25f) {
            new cFenceNode(kBucket_Objects, pInst, FenceData, bNext, force);
        }
    }
}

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

// The fence swings to and fro: each time it is bent as far as ForceMax it turns round, with half of that. The wave goes on
// to the fences beside it after their ticks.
void cFenceNode::update()
{
    if (tickFrame60() && NextPropTime > 0 && --NextPropTime == 0) {
        makeNeighbour(NextInstance, true);
    }
    if (tickFrame60() && PrevPropTime > 0 && --PrevPropTime == 0) {
        makeNeighbour(PrevInstance, false);
    }
    Force += tickStep(ForceStep);
    if (ForceMax < 0.01f && __builtin_fabsf(Force) < 0.01f) {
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
    updateGrid();
}

// Bends the grid into a half sine wave across its eight columns, scaled by the force and the fence's flexibility.
void cFenceNode::updateGrid()
{
    if (GridMesh) {
        t3Vector amplitude(200.0f, 0.0f, 0.0f);
        amplitude *= Force * Flexibility;
        t3Vector offsets[GRID_COLUMNS];
        t3Vector* offset = offsets;
        for (int i = 0; i < GRID_COLUMNS; i++) {
            *offset++ = amplitude * bendtable[i];
        }
        t3Vector verts[GRID_VERTICES];
        if (Type == kFence_BothRows) {
            for (int i = 0; i < GRID_COLUMNS; i++) {
                verts[i] = Verts[i] + offsets[i];
                verts[i + GRID_COLUMNS] = Verts[i + GRID_COLUMNS] + offsets[i];
            }
        } else {
            for (int i = 0; i < GRID_COLUMNS; i++) {
                verts[i] = Verts[i] + offsets[i];
                verts[i + GRID_COLUMNS] = Verts[i + GRID_COLUMNS];
            }
        }
        for (int i = 0; i < GRID_VERTICES; i++) {
            Bent[i] = verts[i];
        }
    }
}

// Builds the fence's 8 by 2 grid from the instance's first quad.
void cFenceNode::setupFence()
{
    NextInstance = 0;
    Type = FenceData->Type;
    Flexibility = FenceData->Flexibility;
    ForceMax = 0.0f;
    Force = 0.0f;
    ForceStep = 0.0f;
    PrevInstance = 0;
    if (!(Instance->m_iFlags & INST_LAST_FENCE)) {
        NextInstance = Instance->NextInstance;
    }
    if (!(Instance->m_iFlags & INST_FIRST_FENCE)) {
        PrevInstance = Instance->PrevInstance;
    }
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
    const tModelRecord* model = Instance->m_Model;
    t3Vector pos[4];
    t3Vector normals[4];
    GridMesh = cCoursePlay::Playing->Ground->quadOf(Instance, pos, normals); // ONLINE:
    if (!GridMesh) {
        return;
    }
    DrawScale = model->Scale;
    if (DrawScale.Vector.X < 1.0f) {
        DrawScale.Vector.X = 1.0f;
    }
    // The vertices are kept with an x 250 times smaller, which the scale makes up for when it is drawn.
    DrawScale.Vector.X *= 250.0f;
    Flexibility /= DrawScale.Vector.X;
    for (int i = 0; i < 4; i++) {
        pos[i].Vector.X *= 0.004f;
    }
    for (int column = 0; column < GRID_COLUMNS; column++) {
        Verts[column] = pos[0] + (pos[1] - pos[0]) * static_cast<float>(column) * (1.0f / (GRID_COLUMNS - 1));
        Verts[column + GRID_COLUMNS] = pos[2] + (pos[3] - pos[2]) * static_cast<float>(column) * (1.0f / (GRID_COLUMNS - 1));
    }
    GridNormal = normals[0];
    updateGrid();
}

// Something hit the fence: it takes the force and passes it to both neighbours.
void cFenceNode::onCollide(cBoarder* rider, const tCollideInfo* start, const tIntersectInfo* end)
{
    if (ForceMax >= 1.0f) {
        return;
    }
    setForce(start->Reflect * start->Direct * (start->Vel * 0.001f));
    if (NextPropTime == 0) {
        NextPropTime = FENCE_WAVE_TICKS;
    }
    if (PrevPropTime == 0) {
        PrevPropTime = FENCE_WAVE_TICKS;
    }
}

// Adds to how far the fence swings. A fence that is swinging already keeps its direction.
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
    t4Matrix transform = Instance->m_fmTransform.scale(t4Vector(DrawScale, 1.0f));
    for (int i = 0; i < GRID_VERTICES; i++) {
        verts[i] = transform * t4Vector(Bent[i], 1.0f);
    }
    return GRID_VERTICES;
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

cCollideEmitterNode::cCollideEmitterNode(const int bucket, tInstanceRecord* inst, cBoarder* rider,
                                         const tCollideInfo* collide, tMakeParticleData* data)
    : cBxTypeObjNode(bucket, ATYPE_COLLIDEEMITTER)
{
    Instance = inst;
    RiderIndex = rider->AIIndex;
    float speed = ~t4Vector(data->VelX, data->VelY, data->VelZ, 0.0f);
    t4Vector velocity = collide->Reflect * speed;
    tParticleData made = *data;
    made.OffX = collide->Pos.Vector.X;
    made.OffY = collide->Pos.Vector.Y;
    made.OffZ = collide->Pos.Vector.Z;
    made.VelX = velocity.Vector.X;
    made.VelY = velocity.Vector.Y;
    made.VelZ = velocity.Vector.Z;
    Effect.init(t4Matrix::Identity, &made);
    cCoursePlay::Playing->numCollideEmitters(RiderIndex)++;
}

cCollideEmitterNode::~cCollideEmitterNode()
{
    cCoursePlay::Playing->numCollideEmitters(RiderIndex)--;
}

// A computer rider gets one emitter at a time, a player three.
bool canAddEmitter(cBoarder* rider)
{
    if (rider->IsComputer) {
        return cCoursePlay::Playing->numCollideEmitters(rider->AIIndex) < 1;
    }
    return cCoursePlay::Playing->numCollideEmitters(rider->AIIndex) < 3;
}

void cCollideEmitterNode::update()
{
    if ((Instance->m_iFlags & (INST_GROUP_ACTIVE | INST_STOPPED)) != INST_GROUP_ACTIVE) {
        delete this;
        return;
    }
    Effect.update();
    if (Effect.Duration <= 0.0f) {
        delete this;
    }
}


static const int kCrowdAnimMaterials[NUM_CROWD_ANIMS][NUM_CROWD_ANIM_FRAMES] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
    { 0, 1, 2, 3, 2, 1, 0, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
    { 0, 1, 2, 3, 4, 5, 6, 7, 6, 5, 4, 3, 2, 1, 0, 0 },
    { 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 5, 4, 3, 2, 1 },
};
static const unsigned int kCrowdPauseChance[MAX_CROWD_EXCITEMENT + 1] = { 256, 0, 50, 100, 200, 100, 50, 0 };

cCrowdBox::cCrowdBox(unsigned int seed, int excitement) : Excitement(excitement)
{
    Random.seed(seed);
    for (int i = 0; i < MAX_CROWD_BLOCKS; i++) {
        AnimFrames[i] = Random.random() & (NUM_CROWD_ANIM_FRAMES - 1);
        Anims[i] = Random.random() & (NUM_CROWD_ANIMS - 1);
    }
    updateMaterials();
}

// Each person goes through an animation of their own, and after it may pause for a while.
void cCrowdBox::updateMaterials()
{
    int i;
    if (Excitement) {
        for (i = 0; i < MAX_CROWD_BLOCKS; i++) {
            AnimFrames[i]++;
            if (AnimFrames[i] >= NUM_CROWD_ANIM_FRAMES && (AnimFrames[i] & (NUM_CROWD_ANIM_FRAMES - 1)) == 0) {
                unsigned int random = Random.random();
                Anims[i] = random & (NUM_CROWD_ANIMS - 1);
                if (Excitement < MAX_CROWD_EXCITEMENT && (random & 0xFF) < kCrowdPauseChance[Excitement]) {
                    AnimFrames[i] = -static_cast<int>(random & 0x3F); // the frames below zero are the pause
                }
            }
        }
    }
    int block = 0;
    for (i = 0; i < 4; i++) {
        for (int column = 0; column < 4; column++) {
            if (AnimFrames[block] >= 0) {
                int frame = (AnimFrames[block] + block) & (NUM_CROWD_ANIM_FRAMES - 1);
                Materials[block] = kCrowdAnimMaterials[Anims[block]][frame];
            } else {
                Materials[block] = kCrowdAnimMaterials[Anims[block]][0];
            }
            block++;
        }
    }
}

cCrowdBoxNode::cCrowdBoxNode(const int bucket, tInstanceRecord* inst, tMakeCrowdBoxData* data)
    : cControllerNode(bucket, ATYPE_CROWDBOX, inst)
{
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
}

cMovieNode::cMovieNode(const int bucket, tInstanceRecord* inst, tMakeNodeData* data)
    : cControllerNode(bucket, ATYPE_MOVIE, inst)
{
    Instance->m_iFlags = (Instance->m_iFlags & ~INST_DRAWN_BY_COURSE) | INST_DRAWN_BY_NODE;
}

cRailManNode::cRailManNode(const int bucket) : cBxSortObjNode(bucket, ATYPE_RAILMAN)
{
    cCoursePlay::Playing->RailMan = this;
}

// Sets or clears the flag of the rail's resource that says whether the rail is on.
void cRailManNode::applyRailState(int index)
{
    tSplineRecord* rail = getRail(&gCourseData.Resolver.RefMan, RailInfo[index].Rail);
    if (RailInfo[index].IsOn) {
        rail->m_iFlags |= RAIL_ON;
    } else {
        rail->m_iFlags &= ~RAIL_ON;
    }
}

cRailManNode::~cRailManNode()
{
    for (const tRailInfo& info : RailInfo) {
        tSplineRecord* rail = getRail(&gCourseData.Resolver.RefMan, info.Rail);
        unsigned int flags = rail->m_iFlags;
        rail->m_iFlags = (flags & RAIL_START_FLAGS) | (flags >> RAIL_START_SHIFT);
    }
    cCoursePlay::Playing->RailMan = 0;
}

// Sets whether a rail is on, listing it first if the manager doesn't track it yet.
void cRailManNode::addRail(int id, int enable)
{
    if (!getRail(&gCourseData.Resolver.RefMan, id)) { // ONLINE:
        return;
    }
    if (cCoursePlay::Playing->RailMan == 0) {
        new cRailManNode(kBucket_Objects);
    }
    cRailManNode* man = cCoursePlay::Playing->RailMan;
    for (int i = 0; i < static_cast<int>(man->RailInfo.size()); i++) {
        if (man->RailInfo[i].Rail == id) {
            man->RailInfo[i].IsOn = enable;
            man->applyRailState(i);
            return;
        }
    }
    man->RailInfo.push_back({ id, enable });
    man->applyRailState(static_cast<int>(man->RailInfo.size()) - 1);
}

} // namespace ssx::online::tricky::game
