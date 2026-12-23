// Copied from SSX 3 (the decomp's src/object/rollermodifier.cpp).
#include "common.h"
#include "object/rollermodifier.h"
#include "eamath.h"
#include "wscript/wscriptargs.h"
#include "util/objectinterface.h"
#include "world/world.h"
#include "world/chunkresolve.h"
#include "intersect/worldsphtree.h"
#include "intersect/intersectinfo.h"
#include "intersect/bxnash.h"

namespace ssx::online::ssx3::game {

cRigidBody::cRigidBody()
{
}

// Sets the angular velocity and the angular momentum that gives it: L = MOI * W (PSP name).
void cRigidBody::setW(const t4Vector& w)
{
    W = w;
    t3Matrix moi = InvMOI;
    // PORT: some models have no spin about one axis (0 there), so this has no inverse. The EE's floats have no infinity
    // or NaN and got by; here the roller flew off to nowhere and the collision grid never found a cell for it.
    const float mean = (moi[0][0] + moi[1][1] + moi[2][2]) / 3.0f;
    t3Matrix unit = moi;
    unit *= 1.0f / mean; // near 1, where the products below keep their precision
    const float det = unit[0][0] * (unit[1][1] * unit[2][2] - unit[1][2] * unit[2][1]) -
                      unit[0][1] * (unit[1][0] * unit[2][2] - unit[1][2] * unit[2][0]) +
                      unit[0][2] * (unit[1][0] * unit[2][1] - unit[1][1] * unit[2][0]);
    if (!(det > 0.0001f)) {
        for (int i = 0; i < 3; i++) moi.Matrix.M[i][i] += mean * 0.01f;
    }
    moi.invert();
    L = moi * W;
}

// The velocities from the momenta: V = P / M and W = InvMOI * L.
void cRigidBody::updateImplicit()
{
    V = P * InvM;
    t4Vector w;
    w = t4Vector(InvMOI[0][0] * L.x + InvMOI[1][0] * L.y + InvMOI[2][0] * L.z,
                 InvMOI[0][1] * L.x + InvMOI[1][1] * L.y + InvMOI[2][1] * L.z,
                 InvMOI[0][2] * L.x + InvMOI[1][2] * L.y + InvMOI[2][2] * L.z, L.w);
    W = w;
}

void cRigidBody::stepMotion(float dt, const t4Vector& force, const t4Vector& torque)
{
    Pose.P += V * dt;
    {
        t4Vector step = reinterpret_cast<const tquat&>(Pose.Q).deriv(W) * dt;
        t4Vector& q = Pose.Q; // tquat::operator+= in the PSP build
        q.x += step.x;
        q.y += step.y;
        q.z += step.z;
        q.w += step.w;
    }
    reinterpret_cast<tquat&>(Pose.Q).normalize();
    P += force * dt;
    L += torque * dt;
}

// Bounces the body off a surface: an impulse against the sliding at the hit point (friction), then one along the
// normal that turns the approach speed round, scaled by elastic (PSP name; the PSP asserts vn < 0).
// 98.08%, same behaviour: see docs/problematic_functions.md.
void cRigidBody::rigidImpact(const t4Vector& hitP, const t4Vector& hitN, float elastic, float friction)
{
    t4Vector r = hitP - Pose.P;
    t4Vector v = pointVelocity(hitP);
    float vn = v * hitN;
    if (friction != 0.0f) {
        t4Vector vt = v - vn * hitN;
        float lv = ~vt;
        if (lv > 0.001f) {
            t4Vector vtn = vt / lv;
            float t = vtn * ((InvMOI * (r % vtn)) % r);
            float impulse = -friction * lv / (InvM + t);
            t4Vector f = impulse * vtn;
            applyImpulse(r, f);
            v = pointVelocity(hitP);
            vn = v * hitN;
            if (vn > 0.0f) {
                return;
            }
        }
    }
    float t = hitN * ((InvMOI * (r % hitN)) % r);
    float impulse = -(elastic + 1.0f) * vn / (InvM + t);
    t4Vector force = impulse * hitN;
    applyImpulse(r, force);
}

// Adds an impulse at pos (relative to the centre of mass) to the momentum and angular momentum, and brings the
// velocities up to date (PSP name).
void cRigidBody::applyImpulse(const t4Vector& pos, const t4Vector& impulse)
{
    P += impulse;
    L += pos % impulse;
    V = InvM * P;
    W = InvMOI * L;
}

// Turns a hit instance into a loose roller: takes over the instance and its sphere tree, sets up the rigid body
// about the tree's centre of mass, flags the instance as moving and gives it the collision's kick (PSP build).
cRollerModifier::cRollerModifier(const tAddRollerData& data, const tIntersectInfo* intersect,
                                 const tCollideInfo* collide)
{
    Life = 0.0f;
    m_pInstance = intersect->Inst;
    SphTree = *intersect->SphTree;
    mMass = data.Mass;
    mElast = data.Elast;
    setM(mMass);
    COMOffset = t4Vector(SphTree.treeInfo->centerOfMass, 0.0f);
    memcpy(&InvBodyMOI, SphTree.treeInfo->invMomentOfInertia, sizeof(InvBodyMOI));
    InvBodyMOI *= 0.5f;
    tPose pose(m_pInstance->m_fmTransform);
    pose.translate(static_cast<const tquat&>(pose.Q).xform(COMOffset));
    setPose(pose);
    getBodyPose().matrix(Transform);
    updateMOI();
    updateImplicit();
    ContactElastic = 0.1f;
    ContactFriction = 0.4f;
    StopContactSpeed = 277.77777f;
    ViscousDrag = 0.0f;
    m_pInstance->m_iFlags = (m_pInstance->m_iFlags & 0xFFFFFFDF) | 0x40;
    m_pInstance->m_iFlags = (m_pInstance->m_iFlags & 0xFFFFFFFD) | 0x4;
    m_pInstance->m_iFlags |= 0x1;
    Collision(collide, intersect);
}

// Knocks the roller away from a collision: half the hit's velocity plus an upward kick that is larger for light
// rollers, spinning about the reflected direction (PSP name).
// 88.83%, same behaviour: see docs/problematic_functions.md.
void cRollerModifier::Collision(const tCollideInfo* info, const tIntersectInfo* intersect)
{
    HitFrequency = 0.0f;
    float addZ = 5000.0f / mMass + 100.0f;
    if (addZ > 600.0f) {
        addZ = 600.0f;
    }
    setV(info->Vel * info->Direct / 2.0f + t4Vector(0.0f, 0.0f, addZ, 0.0f));
    setW(info->Reflect * 10.0f);
    mKineticEnergy = getKineticEnergy();
}

// Rebuilds a roller from a replay frame: the rigid body, the node state and the instance, then the instance
// mesh sphere tree and the body values taken from it (PSP build).
// The inverse moment of inertia in world space: the body's, turned by the pose's rotation (PSP name).
void cRollerModifier::updateMOI()
{
    t4Matrix R4;
    static_cast<const tquat&>(getPose().Q).matrix(R4);
    t3Matrix R;
    t3Matrix Rt;
    R = Rt = R4.as3Matrix();
    Rt.transpose();
    setInvMOI(R * InvBodyMOI * Rt);
}

// The body's pose moved back by the rotated centre-of-mass offset.
tPose cRollerModifier::getBodyPose() const
{
    tPose pose = Pose;
    pose.translate(-static_cast<const tquat&>(Pose.Q).xform(COMOffset));
    return pose;
}

// One tick of a loose roller. It tumbles under gravity and drag until its smoothed energy runs low or it is ten
// seconds old, then lies still; from sixteen seconds on it sinks into the ground (PSP name).
void cRollerModifier::update()
{
    Life += TICK_DT;
    if (Life >= 11.0f) {
        if (Life >= 16.0f) {
            translateMe(t4Vector(0.0f, 0.0f, tickStep(-10.0f), 0.0f));
            getBodyPose().matrix(Transform);
            SphTree.TransformAbs(Transform, 1.0f);
        }
        return;
    }
    mKineticEnergy = mKineticEnergy * tickKeep(0.95f) + getKineticEnergy() * tickPart(0.05f) / getM();
    if (mKineticEnergy < 10000.0f || Life >= 10.0f) {
        Life = 11.0f;
        setP(t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
        setL(t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
        return;
    }
    const float kGravity = -980.0f;
    float kHitDecay = 1.0f / 6.0f; // not const: retail loads the 1.0f here
    HitFrequency *= tickKeep(1.0f - kHitDecay);
    float drag = bracket(0.0f, HitFrequency * 10.0f, 2.0f) * (Life * 2.0f + 1.0f);
    t4Vector f = t4Vector(0.0f, 0.0f, kGravity / getInvM(), 0.0f) - drag * getP();
    t4Vector t = t4Vector(0.0f, 0.0f, 0.0f, 0.0f) - drag * getL();
    stepMotion(TICK_DT, f, t);
    updateMOI();
    updateImplicit();
    getBodyPose().matrix(Transform);
    SphTree.TransformAbs(Transform, 1.0f);
    collide();
    getBodyPose().matrix(Transform);
}

void cRollerModifier::updateRootTransform() {}

void cRollerModifier::translateMe(const t4Vector& offset)
{
    Pose.P += offset;
    SphTree.MoveOffset(offset);
}

// Pushes the roller out of the terrain it overlaps, damps it and bounces it off the surface.
void cRollerModifier::collide()
{
    tIntersectInfo ii;
    cWorldSphTree w(&SphTree, true);
    float overlap = cObjectInterface::getNash()->terrainIntersect(w, ii, &RollerHint) - SphTree.GetResolution();
    if (overlap > 0.0f) {
        t4Vector offset = (overlap + 2.0f) * ii.Inorm;
        translateMe(offset);

        const float kContactDampFactor = 0.975f;
        setL(kContactDampFactor * getL());
        setV(kContactDampFactor * getV());

        t4Vector v = pointVelocity(ii.Ipos);
        float vn = v * ii.Inorm;
        if (vn < 0.0f) {
            float speed = ~getV();
            float elastic = ContactElastic;
            float friction = ContactFriction;
            if (speed < StopContactSpeed) {
                elastic = 0.0f;
            }
            rigidImpact(ii.Ipos, ii.Inorm, elastic, friction);
            HitFrequency += TICK_DT;
            if (Life > 5.0f) {
                Life = 10.0f;
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
