// Copied from SSX 3 (the decomp's src/object/modifierblock.h).
#ifndef OBJECT_MODIFIERBLOCK_H
#define OBJECT_MODIFIERBLOCK_H

#include "common.h"
#include "object/transformmodifier.h"
#include "object/effectmodifier.h"
#include "object/railmodifier.h"
#include "object/physicsmodifier.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// The modifiers attached to a moving object. Names from the PSP build. Only the members used by decompiled
// code are declared.
struct tIntersectInfo;

struct tModifierBlock : public cZeroed {
    tModifierBlock();
    ~tModifierBlock();
    void preUpdate();
    cTransformModifier* getTransformModifier() { return RootTransform; }
    cMoveNode* getParent()
    {
        if (RootTransform != 0) {
            return RootTransform->getParent();
        }
        return 0;
    }
    void applyForce(const tIntersectInfo& info, const t4Vector& force);
    void postUpdate();
    void updateRootTransform();
    bool isComplete();
    void signal(int signal, float value);
    void clearComplete();
    void updateIntersectInfo(tIntersectInfo& info);
    void setBoundBox(const tBoundBox& boundbox);
    void setRadius(float radius);
    float getRadius() const;
    const tBoundBox* getBoundBox() const;
    bool isRootTransformDirty() const;
    void remTransformModifier();
    bool findRail(tResourceID splineId);
    void remRailModifier(tResourceID splineId);
    void remPhysicsModifier();
    void fadeEffectModifier();
    void transferEffectModifier(cEffectLink& effect);
    void remEffectModifier();
    void remHaloModifier();

    /* 0x00 */ cTransformModifier* RootTransform;
    /* 0x0C */ cPhysicsModifier* Physics;
    /* 0x10 */ cEffectLink Effect;
    /* 0x1C */ cRailLink Rail;
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_MODIFIERBLOCK_H */
