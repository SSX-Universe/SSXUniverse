// Copied from SSX 3 (the decomp's src/object/rollermodifier.h).
#ifndef OBJECT_ROLLERMODIFIER_H
#define OBJECT_ROLLERMODIFIER_H

#include "common.h"
#include "object/worldrecords.h"
#include "vector.h"
#include "object/transformmodifier.h"
#include "animation/animmodel.h"
#include "outside.h"
#include "intersect/worldinttypes.h"

namespace ssx::online::ssx3::game {

struct tInstanceRecord;
struct tCollideInfo;
struct tIntersectInfo;
struct tAddRollerData;

// PSP names. Size 0x28.
struct cRollerNodeState {
    /* 0x00 */ float mKineticEnergy;
    /* 0x04 */ float mMass;
    /* 0x08 */ float mElast;
    /* 0x0C */ float ViscousDrag;
    /* 0x10 */ float ContactElastic;
    /* 0x14 */ float ContactFriction;
    /* 0x18 */ float StopContactSpeed;
    /* 0x1C */ float Life;
    /* 0x20 */ float Radius;
    /* 0x24 */ float HitFrequency;
};

// PSP names. Size 0x50.
struct cRigidBodyState {
    /* 0x00 */ tPose Pose;
    /* 0x20 */ t4Vector P;
    /* 0x30 */ t4Vector L;
    /* 0x40 */ float InvM;
};

// Only the members used by decompiled code are declared. Size 0xA0.
class cRigidBody : public cRigidBodyState {
public:
    cRigidBody(); // out of line and empty on the PS2
    void updateImplicit(); // PSP name
    // Moves the body on by dt: position and rotation by the velocities, momentum and angular momentum by the force
    // and torque (PSP name).
    void stepMotion(float dt, const t4Vector& force, const t4Vector& torque);
    void setW(const t4Vector& w); // PSP name
    // Bounces the body off a surface at pos with the given normal (PSP name).
    void rigidImpact(const t4Vector& pos, const t4Vector& normal, float elastic, float friction);
    void applyImpulse(const t4Vector& pos, const t4Vector& impulse); // PSP name

    // PSP names; inline on the PS2.
    const tPose& getPose() const { return Pose; }
    void setPose(const tPose& pose) { Pose = pose; }
    void setM(float m) { InvM = 1.0f / m; }
    float getInvM() const { return InvM; }
    float getM() const { return InvM == 0.0f ? -1.0f : 1.0f / InvM; }
    const t4Vector& getP() const { return P; }
    void setP(const t4Vector& p)
    {
        P = p;
        V = InvM * p;
    }
    void setInvMOI(const t3Matrix& m) { InvMOI = m; }
    const t4Vector& getL() const { return L; }
    const t4Vector& getV() const { return V; }
    void setL(const t4Vector& l)
    {
        L = l;
        W = InvMOI * L;
    }
    void setV(const t4Vector& v)
    {
        P = v / InvM;
        V = v;
    }
    float getKineticEnergy() const { return V * P + W * L; }
    // The velocity of the body's point at p.
    t4Vector pointVelocity(const t4Vector& p) const { return V + W % (p - Pose.P); }

    /* 0x50 */ t3Matrix InvMOI; // PSP name
    /* 0x74 */ char Unknown74[0xC];
    /* 0x80 */ t4Vector V;
    /* 0x90 */ t4Vector W;
};

// Derives from cTransformModifier (0x0), cRollerNodeState (0x4) and cRigidBody (0x30). Size 0x2D0.
class cRollerModifier : public cTransformModifier, public cRollerNodeState, public cRigidBody {
public:
    cRollerModifier(const tAddRollerData& data, const tIntersectInfo* intersect, const tCollideInfo* collide);
    ~cRollerModifier();
    void collide(const tCollideInfo* info, const tIntersectInfo* intersect);
    void collide(); // PSP name: keeps the roller out of the terrain
    void Collision(const tCollideInfo* info, const tIntersectInfo* intersect);
    void update();
    void updateRootTransform();
    bool shouldRebound();
    bool isComplete();
    bool runCollide(int);
    void setBoundBox(const tBoundBox& box);
    const tBoundBox* getBoundBox() const;
    float getRadius() const;
    void setRadius(float radius);
    const t4Matrix* getRootTransform();
    const t4Matrix* getRootTransform(tInstanceRecord*);
    int getTransformType() const;
    // Moves the body and its sphere tree by offset (PSP name).
    void translateMe(const t4Vector& offset);
    tPose getBodyPose() const; // PSP name
    void updateMOI();          // PSP name

    /* 0x0D0 */ tInstanceRecord* m_pInstance;
    /* 0x0D4 */ char Unknown0D4[0xC];
    /* 0x0E0 */ bxSphereTree SphTree; // PSP name
    /* 0x220 */ tBoundBox boundbox;
    /* 0x240 */ t4Matrix Transform;
    /* 0x280 */ t3Matrix InvBodyMOI; // PSP name
    /* 0x2A4 */ char Unknown2A4[0xC];
    /* 0x2B0 */ t4Vector COMOffset;  // PSP name
    /* 0x2C0 */ tIntHint RollerHint; // PSP name
};

// Inline bodies (their out-of-line copies are in inline/rollermodifier_361C78).
inline cRollerModifier::~cRollerModifier()
{
}

inline bool cRollerModifier::shouldRebound()
{
    return false;
}

inline bool cRollerModifier::isComplete()
{
    return Life >= 17.0f;
}

inline void cRollerModifier::collide(const tCollideInfo* info, const tIntersectInfo* intersect)
{
    Life = 0.0f;
    Collision(info, intersect);
}

inline bool cRollerModifier::runCollide(int)
{
    return false;
}

inline void cRollerModifier::setBoundBox(const tBoundBox& box)
{
    boundbox = box;
}

inline const tBoundBox* cRollerModifier::getBoundBox() const
{
    return &boundbox;
}

inline float cRollerModifier::getRadius() const
{
    return Radius;
}

inline void cRollerModifier::setRadius(float radius)
{
    Radius = radius;
}

inline const t4Matrix* cRollerModifier::getRootTransform()
{
    return &Transform;
}

inline const t4Matrix* cRollerModifier::getRootTransform(tInstanceRecord*)
{
    return &Transform;
}

inline int cRollerModifier::getTransformType() const
{
    return 5;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_ROLLERMODIFIER_H */
