// Copied from SSX 3 (the decomp's src/intersect/riderspheretree.h).
#ifndef INTERSECT_RIDERSPHERETREE_H
#define INTERSECT_RIDERSPHERETREE_H

#include "common.h"
#include "vector.h"

namespace ssx::online::ssx3::game {

struct tPose;

// One collision sphere: its centre in bone space, radius and bone. Size 0x20.
// The PSP build's t4Vector has an empty constructor, so tSphereList has one too. The cRiderSphereTree
// constructor's empty array-constructor loop is removed by the vec_mark peephole (scripts/patch_vecmark.py),
// leaving only its counter setup, as in retail.
struct tSphereList {
    tSphereList() {}

    /* 0x00 */ t4Vector cen;
    /* 0x10 */ float rad;
    /* 0x14 */ int bone;
};

// A rider's (or board's) collision spheres on its bone poses, with a bounding sphere and a mask of
// active spheres. Names from the PSP build. Size 0x2B0.
class cRiderSphereTree : public cZeroed {
public:
    void Update(); // PSP name
    void GetMaskBoundBox(t4Vector& min, t4Vector& max) const; // PSP name
    void Draw() const; // PSP name; empty in retail
    // The box around every sphere, ignoring the mask (no callers in retail).
    void GetBoundBox(tBoundBox& box) const;
    cRiderSphereTree();
    cRiderSphereTree(const cRiderSphereTree& other);
    ~cRiderSphereTree();
    const cRiderSphereTree& operator=(const cRiderSphereTree& other);
    void Init(float cursorRadius);
    void Init(const tPose* poses, int numSpheres, const int* bones, const float* radii, int bone, float radius);
    // Sets the spheres from a list of centres and radii, not attached to bones (PSP name).
    void Update(int numSpheres, const t4Vector* centres, const float* radii, const t4Vector& center, float radius);
    // Moves the bounding sphere and every collision sphere by an offset.
    void ApplyOffset(const t4Vector& offset);
    // Moves the spheres by a matrix and scales them (PSP name; defined in intersect/worldrider.cpp).
    void ApplyTransform(const t4Matrix& m, float scale);
    void SetSphereMask(unsigned int mask) { sphMask = mask; }
    void ClearSphereMask() { sphMask = 0xFFFFFFFF; }
    // True when the two trees touch; fills the contact vector and position (PSP signature).
    bool IsRiderCollision(const cRiderSphereTree& other, t4Vector& direction, t4Vector& position);

    /* 0x000 */ const tPose* bonePoses;
    /* 0x010 */ t4Vector boundCen;
    /* 0x020 */ float boundRad;
    /* 0x024 */ int boundBone;
    /* 0x028 */ unsigned int sphMask;
    /* 0x02C */ int listLen;
    /* 0x030 */ tSphereList sphList[20];
};

// The collision sphere mask for a rider on the ground (PSP name).
extern unsigned int kOnGroundSphereMask;
// The collision sphere mask for a rider in the air (3, in ai.sdata; name from the symbol list).
extern unsigned int kInAirSphereMask;

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_RIDERSPHERETREE_H */
