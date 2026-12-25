// Copied from SSX Tricky's decomp (object/rigidbody.h): changed only to run in SSX Online (// ONLINE:).
#ifndef OBJECT_RIGIDBODY_H
#define OBJECT_RIGIDBODY_H

#include "math/matrix.h"
#include "math/matrix3.h"
#include "math/quat.h"
#include "math/vector.h"
#include "replay/recordheader.h"

namespace ssx::online::tricky::game {
// What a rigid body writes to the replay. Size 0x90.
class cRigidBodyState : public cReplayRecordHeader {
public:
    /* 0x08 */ float InvM;
    /* 0x0C */ t3Matrix InvMOI;
    /* 0x30 */ tPose Pose;
    /* 0x50 */ t4Vector Momentum; // the velocity times the mass
    /* 0x60 */ t4Vector AngMomentum; // the angular velocity times the inertia
    /* 0x70 */ t4Vector Vel;
    /* 0x80 */ t4Vector AngVel;
};

class cRigidBody : public cRigidBodyState {
public:
    cRigidBody();
    void move(const t4Vector& offset) { translate(Pose.P, offset); }
    void setW(const t4Vector& w);
    // Bounces the body off a surface at a point with the given normal.
    void rigidImpact(float elastic, float friction, const t4Vector& hitP, const t4Vector& hitN);
    void applyImpulse(const t4Vector& pos, const t4Vector& impulse); // pos is relative to the centre of mass

    void updateImplicit(); // the velocities from the momenta
    // moves the body on by dt, with a force and a torque on it.
    void stepMotion(float dt, const t4Vector& force, const t4Vector& torque);

    void setPose(const tPose& pose) { Pose = pose; }
    void setM(float m) { InvM = 1.0f / m; }
    float getInvM() const { return InvM; }
    float getM() const { return InvM == 0.0f ? -1.0f : 1.0f / InvM; }
    float getKineticEnergy() const { return Vel * Momentum + AngVel * AngMomentum; }
    void setInvMOI(const t3Matrix& m) { InvMOI = m; }
    void setP(const t4Vector& p)
    {
        Momentum = p;
        Vel = p * InvM;
    }
    void setL(const t4Vector& l)
    {
        AngMomentum = l;
        AngVel = t4Vector(
            reinterpret_cast<const t3Vector&>(static_cast<const t4Vector&>(InvMOI * AngMomentum)), 0.0f);
    }
    void setV(const t4Vector& v)
    {
        Momentum = v / InvM;
        Vel = v;
    }
    const t3Matrix& getInvMOI() const { return InvMOI; }
    const t4Vector& getP() const { return Momentum; }
    const t4Vector& getL() const { return AngMomentum; }
    const t4Vector& getV() const { return Vel; }
    const t4Vector& getW() const { return AngVel; }
    // Descriptive name: the velocity of the body's point at p.
    t4Vector pointVelocity(const t4Vector& p) const { return Vel + AngVel % (p - Pose.P); }
};

} // namespace ssx::online::tricky::game

#endif /* OBJECT_RIGIDBODY_H */
