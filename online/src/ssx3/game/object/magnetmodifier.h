// Copied from SSX 3 (the decomp's src/object/magnetmodifier.h).
#ifndef OBJECT_MAGNETMODIFIER_H
#define OBJECT_MAGNETMODIFIER_H

#include "common.h"
#include "object/transformmodifier.h"

namespace ssx::online::ssx3::game {

// Names and layout from the PSP build; the PS2 bools are 4 bytes. Size 0x50.
class cMagnetModifierState {
public:
    /* 0x00 */ t4Vector Offset;
    /* 0x10 */ tBoundBox BoundBox;
    /* 0x30 */ float Radius;
    /* 0x34 */ int Being;
    /* 0x38 */ float Speed;
    /* 0x3C */ float Time;
    /* 0x40 */ bool RootTransformDirty;
    /* 0x44 */ bool AllowCollide; // PSP 0x41
};

// Pulls riders towards an instance. Size 0xB0.
class cMagnetModifier : public cTransformModifier, public cMagnetModifierState {
public:
    cMagnetModifier(tInstanceRecord* instance, const t4Matrix& transform, float radius, float strength);
    virtual ~cMagnetModifier();
    virtual void setRadius(float radius);
    virtual void updateRootTransform();
    virtual const t4Matrix* getRootTransform();
    virtual bool isRootTransformDirty() const;
    virtual bool hasIntersect() const;
    virtual const tBoundBox* getBoundBox() const;
    virtual void setBoundBox(const tBoundBox& box);
    virtual float getRadius() const;
    virtual int getTransformType() const;
    virtual bool runCollide(int index);
    virtual void update();
    virtual int intersect(cWorldIntersectType& type, tIntersectInfo* info, int maxHits, int flags);

    /* 0x60 */ t4Matrix Transform;
    /* 0xA0 */ tInstanceRecord* Instance;
};

// Inline bodies (their out-of-line copies are in inline/magnetmodifier_3619E0).
inline cMagnetModifier::~cMagnetModifier() {}

inline bool cMagnetModifier::isRootTransformDirty() const
{
    return RootTransformDirty != 0;
}

inline bool cMagnetModifier::hasIntersect() const
{
    return true;
}

inline const tBoundBox* cMagnetModifier::getBoundBox() const
{
    return &BoundBox;
}

inline void cMagnetModifier::setBoundBox(const tBoundBox& box)
{
    BoundBox = box;
}

inline float cMagnetModifier::getRadius() const
{
    return Radius;
}

inline void cMagnetModifier::setRadius(float radius)
{
}

inline int cMagnetModifier::getTransformType() const
{
    return 6;
}

inline const t4Matrix* cMagnetModifier::getRootTransform()
{
    if (RootTransformDirty) {
        updateRootTransform();
    }
    return &Transform;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_MAGNETMODIFIER_H */
