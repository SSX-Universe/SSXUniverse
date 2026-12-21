// Copied from SSX 3 (the decomp's src/object/avasplinemodifier.h).
#ifndef OBJECT_AVASPLINEMODIFIER_H
#define OBJECT_AVASPLINEMODIFIER_H

#include "common.h"
#include "object/transformmodifier.h"

namespace ssx::online::ssx3::game {

// A root-transform modifier that follows an avalanche spline. The bound box starts the PSP build's
// cAvaSplineModifierState. Only what decompiled code uses is declared.
class cAvaSplineModifier : public cTransformModifier {
public:
    cAvaSplineModifier(tInstanceRecord* instance);
    virtual ~cAvaSplineModifier() {}
    virtual void update();
    virtual const tBoundBox* getBoundBox() const { return &BoundBox; }
    virtual void setBoundBox(const tBoundBox& box) { BoundBox = box; }
    virtual float getRadius() const { return Radius; }
    virtual void setRadius(float radius) { Radius = radius; }
    virtual int getTransformType() const { return 7; }
    virtual const t4Matrix* getRootTransform() { return &Transform; }

    /* 0x10 */ tBoundBox BoundBox;
    /* 0x30 */ float Radius; // PSP name (getRadius/setRadius)
    /* 0x34 */ char Unknown34[0xC];
    /* 0x40 */ t4Matrix Transform;
    /* 0x80 */ tInstanceRecord* Instance;
};

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_AVASPLINEMODIFIER_H */
