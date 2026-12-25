// Copied from SSX Tricky's decomp (object/rollermodifier.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "object/rigidbody.h"

namespace ssx::online::tricky::game {
cRigidBody::cRigidBody()
{
}

// Sets the angular velocity and the angular momentum that gives it: L = MOI * W.
void cRigidBody::setW(const t4Vector& w)
{
    AngVel = w;
    t3Matrix moi = InvMOI;
    moi.invert();
    AngMomentum = t4Vector(asVector3(moi * AngVel), 0.0f);
}

// The velocities from the momenta: V = P / M and W = InvMOI * L. A body spins at 7.5 pi a second at most.
void cRigidBody::updateImplicit()
{
    Vel = InvM * Momentum;
    AngVel = t4Vector(asVector3(InvMOI * AngMomentum), 0.0f);
    float spin = ~AngVel;
    if (spin > 7.5f * EA::Math::kPi) {
        float scale = 7.5f * EA::Math::kPi / spin;
        AngVel *= scale;
        AngMomentum *= scale;
    }
}

// Does not match yet, see doc/problematic_functions.md.
// Moves the body on by dt: position and rotation by the velocities, the momenta by the force and torque.
void cRigidBody::stepMotion(float dt, const t4Vector& force, const t4Vector& torque)
{
    Pose.P += Vel * dt;
    Pose.Q += Pose.Q.deriv(AngVel) * dt;
    Pose.Q.normalize();
    Momentum += force * dt;
    AngMomentum += torque * dt;
}

// An impulse against the sliding at the hit point (friction), then one along the normal that turns the approach
// speed round, scaled by elastic.
void cRigidBody::rigidImpact(float elastic, float friction, const t4Vector& hitP, const t4Vector& hitN)
{
    t4Vector arm = hitP - Pose.P;
    t4Vector velocity = pointVelocity(hitP);
    float normalSpeed = velocity * hitN;
    if (friction != 0.0f) {
        t4Vector slide = velocity - normalSpeed * hitN;
        float slideSpeed = ~slide;
        t4Vector slideDirection = slide / slideSpeed;
        float turn = slideDirection * ((getInvMOI() * (arm % slideDirection)) % arm);
        float impulse = -friction * slideSpeed / (getInvM() + turn);
        t4Vector force = impulse * slideDirection;
        applyImpulse(arm, force);
        velocity = pointVelocity(hitP);
        normalSpeed = velocity * hitN;
        if (normalSpeed > 0.0f) {
            return;
        }
    }
    float turn = hitN * ((getInvMOI() * (arm % hitN)) % arm);
    float impulse = -(elastic + 1.0f) * normalSpeed / (getInvM() + turn);
    t4Vector force = impulse * hitN;
    applyImpulse(arm, force);
}

// Adds an impulse at pos (relative to the centre of mass) to the momenta and brings the velocities up to date.
void cRigidBody::applyImpulse(const t4Vector& pos, const t4Vector& impulse)
{
    Momentum += impulse;
    AngMomentum += pos % impulse;
    Vel = InvM * Momentum;
    AngVel = t4Vector(asVector3(InvMOI * AngMomentum), 0.0f);
}

} // namespace ssx::online::tricky::game
