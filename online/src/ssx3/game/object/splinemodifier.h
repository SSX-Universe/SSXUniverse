// Copied from SSX 3 (the decomp's src/object/splinemodifier.h).
#ifndef OBJECT_SPLINEMODIFIER_H
#define OBJECT_SPLINEMODIFIER_H

#include "common.h"
#include "object/transformmodifier.h"
#include "object/spline3d.h"
#include "object/instancenode.h"
#include "argb.h"
#include "wscript/wscriptnulltype.h"

namespace ssx::online::ssx3::game {

struct tInstanceRecord;
struct tIntersectInfo;
class cBxReplayFrame;

// The part of a spline modifier saved in replays (PSP layout; PS2 bools are 4 bytes). Size 0x50.
struct cSplineModifierState {
    /* 0x00 */ tBoundBox BoundBox;
    /* 0x20 */ int SequenceType;
    /* 0x24 */ int OrientType;
    /* 0x28 */ float HeadTweak;
    /* 0x2C */ float OffsetDistance;
    /* 0x30 */ float Force;
    /* 0x34 */ float ForceTime;
    /* 0x38 */ float Velocity;
    /* 0x3C */ float Radius;
    /* 0x40 */ bool Complete;
    /* 0x44 */ bool Start;
    /* 0x48 */ bool RootTransformDirty;

    float getVelocity() const { return Velocity; }
};

// What a script asks for to move a model along a spline (AddSplineFunc; PSP layout). Size 0x30.
struct tAddSplineData {
    tAddSplineData()
    {
        InstId.m_ID = 0xFFFFFFFF;
        SplineId.m_ID = 0xFFFFFFFF;
    }
    tAddSplineData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        SplineId.m_ID = 0xFFFFFFFF;
        Sequence = 1;
        Orient = 3;
        Speed = 20.0f;
        Heading = unknownDefaultFloat(0.0f);
        StartDistance = unknownDefaultFloat(0.0f);
        RandomDistance = unknownDefaultFloat(0.0f);
        Start = 1;
        Force = unknownDefaultFloat(0.0f);
        ForceTime = unknownDefaultFloat(0.0f);
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ tResourceID SplineId;
    /* 0x08 */ int Sequence;
    /* 0x0C */ int Orient;
    /* 0x10 */ float Speed;
    /* 0x14 */ float Heading;
    /* 0x18 */ float StartDistance;
    /* 0x1C */ float RandomDistance;
    /* 0x20 */ int Start;
    /* 0x24 */ float Force;
    /* 0x28 */ float ForceTime;
    /* 0x2C */ WScriptNullType Null;
};

// What a script asks for to move copies of a model along a spline (PSP layout). Size 0x34.
struct tAddMultiSplineData {
    tAddMultiSplineData()
    {
        InstId.m_ID = 0xFFFFFFFF;
        SplineId.m_ID = 0xFFFFFFFF;
    }
    tAddMultiSplineData(const WScriptNullType& null)
    {
        InstId.m_ID = 0xFFFFFFFF;
        SplineId.m_ID = 0xFFFFFFFF;
        Orient = 3;
        Speed = 20.0f;
        Heading = unknownDefaultFloat(0.0f);
        StartDistance = unknownDefaultFloat(0.0f);
        ColourA = 1.0f;
        ColourR = unknownDefaultFloat(0.0f);
        ColourG = unknownDefaultFloat(0.0f);
        ColourB = unknownDefaultFloat(0.0f);
        DrawSpline = 1;
        NumModels = 2;
        Null = null;
    }

    /* 0x00 */ tResourceID InstId;
    /* 0x04 */ tResourceID SplineId;
    /* 0x08 */ int Orient;
    /* 0x0C */ float Speed;
    /* 0x10 */ float Heading; // degrees
    /* 0x14 */ float StartDistance;
    /* 0x18 */ float ColourA;
    /* 0x1C */ float ColourR;
    /* 0x20 */ float ColourG;
    /* 0x24 */ float ColourB;
    /* 0x28 */ int DrawSpline;
    /* 0x2C */ int NumModels;
    /* 0x30 */ WScriptNullType Null;
};

// One copy's place on a multi-spline modifier's spline (PSP layout). Size 0x60.
struct tMultiNode {
    /* 0x00 */ t4Vector Pos;
    /* 0x10 */ t4Vector Dir;
    /* 0x20 */ t4Vector DDir;
    /* 0x30 */ tBoundBox BoundBox;
    /* 0x50 */ float X2;
    /* 0x54 */ float Y2;
};

// The saved part of a multi-spline modifier (PSP name; the PSP build has it at 0x10). Only the members used by
// decompiled code are declared. Offsets are from the start of cMultiSplineModifier.
class cMultiSplineModifierState {
public:
    /* 0x04 */ int NumModels;
    /* 0x08 */ int OrientType;
    /* 0x0C */ float HeadTweak;
    /* 0x10 */ float OffsetDistance; // how far along the spline the first model is
    /* 0x14 */ float Velocity;
    /* 0x18 */ float Radius; // of the model, from its bounding box
    /* 0x1C */ bool DrawPath;
    /* 0x20 */ tARGB Colour;
    /* 0x30 */ bool RootTransformDirty;
    /* 0x34 */ int FocusCount;
};

// Moves copies of a model along a spline. Size 0x58; only the members used by decompiled code are declared.
class cMultiSplineModifier : public cTransformModifier, public cMultiSplineModifierState {
public:
    cMultiSplineModifier(const tAddMultiSplineData& data, tInstanceRecord* instance);
    virtual ~cMultiSplineModifier();
    virtual const t4Matrix* getRootTransform(); // the first copy's
    const t4Matrix* getRootTransform(tInstanceRecord* instance);
    const t4Matrix* getAnimMats(tInstanceRecord* instance);
    int incFocusCount(tInstanceRecord* instance); // the new count
    int decFocusCount(tInstanceRecord* instance); // the new count
    int getFocusCount() const { return FocusCount; }
    virtual void updateRootTransform();
    virtual float getRadius() const;
    virtual void setRadius(float radius);
    void restoreOverlapSystem();
    virtual void updateOverlapSystem();
    virtual const tBoundBox* getBoundBox() const; // the first copy's
    virtual int getTransformType() const;
    virtual void setBoundBox(const tBoundBox& box);
    virtual void updateIntersectInfo(tIntersectInfo& info); // slot 22
    void update();
    void render();
    void updateNodes();
    void postUpdate();
    void allocInstances();
    void allocNodes();
    void setupNodes();
    void setupOverlapSystem();
    void setSpeed(float speed);

    /* 0x38 */ t4Matrix* AnimMats;  // PSP 0x50
    /* 0x3C */ tMultiNode* Nodes;   // PSP 0x54
    /* 0x40 */ tInstanceRecord* Instance; // PSP 0x58
    /* 0x44 */ tInstanceRecord** NodeInst; // PSP 0x5C
    /* 0x48 */ cSpline Spline; // PSP 0x60
};

// Moves an instance along one spline. Only the members used by decompiled code are declared; the PSP build
// also derives it from cSplineModifierState.
class cSplineModifier : public cTransformModifier {
public:
    cSplineModifier(const tAddSplineData& data);
    virtual ~cSplineModifier();
    virtual bool isComplete();
    virtual void clearComplete();
    virtual const tBoundBox* getBoundBox() const;
    virtual void setBoundBox(const tBoundBox& box);
    virtual float getRadius() const;
    virtual const t4Matrix* getRootTransform();
    virtual void setRadius(float radius);
    virtual bool isRootTransformDirty() const;
    virtual void updateRootTransform();
    virtual int getTransformType() const;
    void update();
    void signal(int signal, float value);
    void setSpeed(float speed);
    void updateIntersectInfo(tIntersectInfo& info);

    /* 0x04 */ char Unknown04[0xC];
    /* 0x10 */ cSplineModifierState State;
    /* 0x60 */ t4Matrix Transform;
    /* 0xA0 */ t4Vector Pos;
    /* 0xB0 */ t4Vector Dir;
    /* 0xC0 */ t4Vector DDir;
    /* 0xD0 */ float X2;
    /* 0xD4 */ float Y2;
    /* 0xD8 */ cSpline Spline;
};

// Inline bodies (their out-of-line copies are in inline/splinemodifier_361B18).
inline cSplineModifier::~cSplineModifier()
{
}

inline bool cSplineModifier::isComplete()
{
    return State.Complete;
}

inline void cSplineModifier::clearComplete()
{
    State.Complete = false;
}

inline const tBoundBox* cSplineModifier::getBoundBox() const
{
    return &State.BoundBox;
}

inline void cSplineModifier::setBoundBox(const tBoundBox& box)
{
    State.BoundBox = box;
}

inline float cSplineModifier::getRadius() const
{
    return State.Radius;
}

inline void cSplineModifier::setRadius(float radius)
{
    State.Radius = radius;
}

inline bool cSplineModifier::isRootTransformDirty() const
{
    return State.RootTransformDirty;
}

inline const t4Matrix* cSplineModifier::getRootTransform()
{
    if (State.RootTransformDirty) {
        updateRootTransform();
    }
    return &Transform;
}

inline int cSplineModifier::getTransformType() const
{
    return 1;
}

// Inline bodies (their out-of-line copies are in inline/splinemodifier_361B18).
inline const tBoundBox* cMultiSplineModifier::getBoundBox() const
{
    return &Nodes[0].BoundBox;
}

inline void cMultiSplineModifier::setBoundBox(const tBoundBox& box)
{
    Nodes->BoundBox = box;
}

inline float cMultiSplineModifier::getRadius() const
{
    return Radius;
}

inline void cMultiSplineModifier::setRadius(float radius)
{
    Radius = radius;
}

inline const t4Matrix* cMultiSplineModifier::getRootTransform()
{
    if (RootTransformDirty) {
        updateRootTransform();
    }
    return &NodeInst[0]->m_fmTransform;
}

inline int cMultiSplineModifier::getTransformType() const
{
    return 2;
}

} // namespace ssx::online::ssx3::game

#endif /* OBJECT_SPLINEMODIFIER_H */
