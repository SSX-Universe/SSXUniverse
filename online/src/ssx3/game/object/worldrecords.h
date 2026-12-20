// The course's records as the files copied from SSX 3 use them (world/chunkresolve.h, object/instancenode.h,
// intersect/tree.h). Ours: they are made from the player's files by ../../things.cpp, with every reference checked.
#ifndef OBJECT_WORLDRECORDS_H
#define OBJECT_WORLDRECORDS_H

#include "common.h"
#include "outside.h"
#include "vector.h"
#include "intersect/worldinttypes.h"

#include <vector>

namespace ssx::online::ssx3::game {

class cInstanceNode;

// ---- Animations

struct tSegmentRecord {
    t4Vector m_fvInv; // the cubic's coefficients
    float m_fStart;
    float m_fEnd;
    tSegmentRecord() {}
};
struct tChannelRecord {
    int m_NumSegments; // at least one
    struct {
        tSegmentRecord* m_pSegment;
    } m_Segments;
};
struct tChannelID {
    tChannelRecord* m_pChannel;
};
struct tAnimRecord {
    t3Vector m_fvTranslation;
    t3Vector m_fvRotation;
    int m_ChannelMask;
    int m_NumChannels; // as many as the mask has bits
    tChannelID* m_pChannels;
};

// ---- Models

struct tMeshRecord {
    t3Vector m_fvMin;
    t3Vector m_fvMax;
};
struct tMeshHeirarchyRecord {
    int m_iParentID; // -1 or one before it
    struct {
        tMeshRecord* m_pMesh; // 0 for none
    } m_Mesh;
    struct {
        tAnimRecord* m_pAnim; // 0 for none
    } m_MeshAnim;
    struct {
        const t4Matrix* m_pMatrix;
    } m_MeshMatrix;
};
struct tModelRecord {
    int m_iNumMeshes;
    tMeshHeirarchyRecord* m_MeshHeirarchy;
    float m_fAnimTime; // seconds
};

// ---- Trees of balls

struct tSphTreeInfo {
    t3Vector centerOfMass;
    float invMomentOfInertia[9];
    t3Vector rootCenter;
    float rootRadius;
    float leafRadius;
    std::vector<t4Vector> leaves; // the smallest balls, their radius in w
};
// One put somewhere.
class bxSphereTree {
public:
    void TransformAbs(const t4Matrix& matrix, float s)
    {
        At = matrix;
        scale = s;
    }
    void MoveOffset(const t4Vector& offset) { At.setOffset(At.getOffset() + offset); }
    float GetResolution() const { return treeInfo->leafRadius * scale * 0.5f; }
    float GetRadius() const { return treeInfo->rootRadius * scale; }
    t4Vector Center() const { return At * t4Vector(treeInfo->rootCenter.x * scale, treeInfo->rootCenter.y * scale, treeInfo->rootCenter.z * scale, 1.0f); }

    const tSphTreeInfo* treeInfo;
    t4Matrix At;
    float scale;
};
class cWorldSphTree : public cWorldIntersectType {
public:
    cWorldSphTree(bxSphereTree* tree, bool isLow) : st(tree) { mPrecision = isLow ? kIntPrecision_Low : kIntPrecision_Med; }
    float GetIdealParam() const { return mPrecision != kIntPrecision_Low ? st->GetRadius() * 2.0f : -1.0f; }
    const bxSphereTree* tree() const override { return st; }

    bxSphereTree* st;
};

// ---- Placed things

struct tMeshCollideRecord {
    float Mass;
    float Elasticity;
    short Flags;
    short SurfaceType; // -1 for none
};

struct tCollideRecord {
    const tMeshCollideRecord& meshCollide(int mesh) const { return Meshes[mesh]; }

    int Method;
    std::vector<tMeshCollideRecord> Meshes; // one for each of the model's
    std::vector<bxSphereTree> Trees;        // the same, with no treeInfo where there is none
};

struct tInstanceRecord {
    int m_iFlags;
    cInstanceNode* m_pActiveNode;
    t4Matrix m_fmTransform;
    t3Vector m_fvMin;
    t3Vector m_fvMax;
    tResourceID m_RID;
    tModelRecord* m_pModel; // 0 for what is no thing of the course's
    float m_fScale;
    tCollideRecord* m_pCollideRecord;
    int Programs[6]; // when it is loaded, gets near, is hit, gets far, expires and plays: -1 for none
    bool Touched;    // no longer as it was when the race began
};

struct tSplineRecord;

class cWorld {
public:
    static cWorld* getTheWorld() { return SSXApp->World; }
    virtual ~cWorld() {}
    virtual tInstanceRecord* getInstanceResource(tResourceID id) = 0; // 0 for none
    virtual tSplineRecord* getSplineResource(tResourceID id) = 0;     // 0 for none
    virtual void run(int program) = 0;
    // What: 0 a sound once, 1 one that stays with it (or with one of its meshes), 2 no longer.
    virtual void sound(tInstanceRecord* instance, int sound, int mesh, int what) = 0;

    int Emitters = 0; // so far, to tell them apart
    cRandom Random; // the things' own
};

// The things' own random numbers: the same for everybody, and apart from the riders'.
inline float worldFrand(float lo, float hi)
{
    return lo + (hi - lo) * static_cast<float>(cWorld::getTheWorld()->Random.random() & 0x7FFFFF) / 8388608.0f;
}
inline float worldFrandScaled(float range) { return worldFrand(0.0f, 1.0f) * range; }
inline float worldRangernd(float value, float range) { return value + worldFrand(-1.0f, 1.0f) * range; }
inline unsigned int worldRand() { return cWorld::getTheWorld()->Random.random() >> 8; }

} // namespace ssx::online::ssx3::game

#endif // OBJECT_WORLDRECORDS_H
