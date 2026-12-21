// Copied from SSX 3 (the decomp's src/object/transformmodifier.h).
#ifndef OBJECT_TRANSFORMMODIFIER_H
#define OBJECT_TRANSFORMMODIFIER_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct tCollideInfo;
struct tIntersectInfo;
class cWorldIntersectType;
struct tInstanceRecord;
class cMoveNode;
class cBxReplayFrame;

// The abstract base of every root-transform modifier a cMoveNode owns. Size 0x4 (vptr only). Virtual order
// from the retail vtable (27 slots, the same order as the PSP build).
class cTransformModifier {
public:
    virtual ~cTransformModifier() {}
    virtual void update();
    virtual void updateRootTransform();
    virtual void postUpdate();
    virtual void signal(int, float);
    virtual bool isComplete();
    virtual void clearComplete();
    virtual bool shouldRebound();
    virtual bool runCollide(int);
    virtual void collide(const tCollideInfo *, const tIntersectInfo *);
    virtual void render();
    virtual const tBoundBox* getBoundBox() const;
    virtual void setBoundBox(const tBoundBox& box);
    virtual float getRadius() const;
    virtual void setRadius(float radius);
    virtual int getMesh() const;
    virtual bool isRootTransformDirty() const;
    virtual const t4Matrix* getRootTransform();
    virtual const t4Matrix* getRootTransform(tInstanceRecord* instance);
    virtual bool hasIntersect() const;
    virtual int intersect(cWorldIntersectType& type, tIntersectInfo* info, int mesh, int flags);
    virtual void updateIntersectInfo(tIntersectInfo &);
    virtual const t4Matrix* getAnimMats(tInstanceRecord* instance);
    virtual void updateOverlapSystem();
    virtual cMoveNode* getParent() const;
    virtual int getTransformType() const;
};

// Inline bodies (their out-of-line copies are in inline/transformmodifier_360B00).
inline void cTransformModifier::update()
{
}

inline void cTransformModifier::updateRootTransform()
{
}

inline void cTransformModifier::postUpdate() {}

inline void cTransformModifier::signal(int, float) {}

inline bool cTransformModifier::isComplete()
{
    return false;
}

inline void cTransformModifier::clearComplete() {}

inline bool cTransformModifier::shouldRebound()
{
    return true;
}

inline bool cTransformModifier::runCollide(int)
{
    return true;
}

inline void cTransformModifier::collide(const tCollideInfo *, const tIntersectInfo *) {}

inline void cTransformModifier::render() {}

inline const tBoundBox* cTransformModifier::getBoundBox() const
{
    return 0;
}

inline void cTransformModifier::setBoundBox(const tBoundBox& box)
{
}

inline float cTransformModifier::getRadius() const
{
    return 0.0f;
}

inline void cTransformModifier::setRadius(float radius)
{
}

inline int cTransformModifier::getMesh() const
{
    return 0;
}

inline bool cTransformModifier::isRootTransformDirty() const
{
    return false;
}

inline const t4Matrix* cTransformModifier::getRootTransform()
{
    return 0;
}

inline const t4Matrix* cTransformModifier::getRootTransform(tInstanceRecord* instance)
{
    return 0;
}

inline bool cTransformModifier::hasIntersect() const
{
    return false;
}

inline int cTransformModifier::intersect(cWorldIntersectType& type, tIntersectInfo* info, int mesh, int flags)
{
    return 0;
}

inline void cTransformModifier::updateIntersectInfo(tIntersectInfo &) {}

inline const t4Matrix* cTransformModifier::getAnimMats(tInstanceRecord* instance)
{
    return 0;
}

inline void cTransformModifier::updateOverlapSystem() {}

inline cMoveNode* cTransformModifier::getParent() const
{
    return 0;
}

inline int cTransformModifier::getTransformType() const
{
    return 0;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_TRANSFORMMODIFIER_H */
