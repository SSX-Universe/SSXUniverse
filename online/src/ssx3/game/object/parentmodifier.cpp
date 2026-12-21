// Copied from SSX 3 (the decomp's src/object/parentmodifier.cpp).
#include "common.h"
#include "intersect/worldinttypes.h"
#include "object/parentmodifier.h"
#include "object/avasplinemodifier.h"
#include "outside.h"
#include "object/magnetmodifier.h"
#include "object/instancenode.h"
#include "intersect/intersectinfo.h"
#include "ai/being.h"
#include "util/objectinterface.h"

namespace ssx::online::ssx3::game {

cParentModifier::cParentModifier(tInstanceRecord* parent, int mesh, const t4Vector& offset)
    : cPositionModifier(offset)
{
    ParentInst = parent;
    Mesh = mesh;
}

// Moves the object with the parent's mesh: the mesh's matrix, with the offset applied in its space.
void cParentModifier::updateRootTransform()
{
    cInstanceNode* node = ParentInst->m_pActiveNode;
    if (node != 0) {
        if (node->hasAnimMats()) {
            Transform = *node->getAnimMat(Mesh);
        } else {
            cInstanceNode::buildMeshMat(ParentInst, Mesh, Transform);
        }
        // Reading the translation row through t4Matrix::getOffset loads it from a different base register.
        t4Vector position = t4Vector(static_cast<t4Vector&>(Transform.Rows.Offset)) + Transform * Offset;
        Transform.Rows.Offset = position;
    }
    RootTransformDirty = false;
}

// Lets the parent's node fill in the hit, as a hit on the parent's mesh.
void cParentModifier::updateIntersectInfo(tIntersectInfo& info)
{
    if (ParentInst != 0) {
        cInstanceNode* node = ParentInst->m_pActiveNode;
        if (node != 0) {
            int mesh = info.Mesh;
            info.Mesh = Mesh;
            node->updateIntersectInfo(info);
            info.Mesh = mesh;
        }
    }
}

cMagnetModifier::cMagnetModifier(tInstanceRecord* instance, const t4Matrix& transform, float radius,
                                 float strength)
{
    Instance = instance;
    Radius = radius;
    Speed = strength * (100.0f / 3.6f); // km/h to cm/s
    Being = -1;
    Time = 0.0f;
    AllowCollide = false;
    Transform = transform;
    // The translation row; getOffset() itself loads through a different base register here.
    t4Vector offset = static_cast<const t4Vector&>(Transform.Rows.Offset);
    Offset = offset;
    RootTransformDirty = true;
}

// Moves towards the rider that took the magnet, faster the longer it has been moving. Close enough (or when
// the step would overshoot), it lets the rider collide with it.
void cMagnetModifier::update()
{
    if (Being >= 0) {
        Time += cObjectInterface::getUpdateTime();
        t4Vector delta = cObjectInterface::getPosition(Being) - Offset;
        float distance = ~delta;
        if (distance < 50.0f) {
            AllowCollide = true;
        } else {
            t4Vector step = delta * (tickStep(Speed) / distance * Time);
            if (~step > distance) {
                AllowCollide = true;
                step = delta;
            }
            Offset += step;
        }
        RootTransformDirty = true;
    }
}

void cMagnetModifier::updateRootTransform()
{
    Transform.setOffset(Offset);
    RootTransformDirty = false;
}

// Hits against the magnet's bounding box, reported as hits on its instance.
// 97.43%: loop registers differ (see docs/problematic_functions.md).
int cMagnetModifier::intersect(cWorldIntersectType& type, tIntersectInfo* info, int maxHits, int flags)
{
    int count = 0;
    if (flags & 1) {
        count = type.IsBoxInt(t3Vector(BoundBox.MinPoint), t3Vector(BoundBox.MaxPoint), info, maxHits);
        for (int i = 0; i < count; i++) {
            tIntersectInfo& hit = info[i];
            hit.Init();
            hit.HitType = kHITTYPE_MODEL;
            hit.Inst = Instance;
            hit.Mesh = 0;
            hit.SphTree = 0;
            hit.Ivel = t4Vector::Zero;
            hit.Iangvel = t4Vector::Zero;
        }
    }
    return count;
}

// The first human to collide takes the magnet; only that being collides with it afterwards.
bool cMagnetModifier::runCollide(int index)
{
    if (Being < 0) {
        if (cObjectInterface::getBeing(index)->isHuman()) {
            Being = index;
        }
    } else if (Being == index) {
        return AllowCollide;
    }
    return false;
}

cAvaSplineModifier::cAvaSplineModifier(tInstanceRecord* instance)
{
    Instance = instance;
    Radius = 0.0f;
    Transform = instance->m_fmTransform;
}

void cAvaSplineModifier::update()
{
    cObjectInterface::getAvaSplineTransform(Instance, Transform);
}

} // namespace ssx::online::ssx3::game
