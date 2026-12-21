// Copied from SSX 3 (the decomp's src/animation/animmodel.h).
#ifndef ANIMATION_ANIMMODEL_H
#define ANIMATION_ANIMMODEL_H

#include "common.h"
#include "vector.h"
#include "render/mdfblendedmatrix.h"

namespace ssx::online::ssx3::game {

namespace EA {
namespace Math {
// Sine and cosine at once (PSP name and signature; out of line, next to fSin/fCos).
void fSinCos(float angle, float& sine, float& cosine);
} // namespace Math
} // namespace EA

// Turns the pose by angle about axis (PSP tPose::rotate). The two quaternion locals give retail copies.
inline void tPose::rotate(const t4Vector& axis, float angle)
{
    float s;
    float c;
    EA::Math::fSinCos(angle * 0.5f, s, c);
    tquat q;
    tQuaternion turn(c, s * axis.x, s * axis.y, s * axis.z);
    q = turn;
    static_cast<tquat&>(Q) = static_cast<tquat&>(Q) * q;
}

struct tMdfBone;

// One variant of a level of detail (PSP names). Size 0x10.
struct tModelPartVariant;
class cBxReplayFrame;

// A point attached to one of a part's bones (no source name). Size 0x10.
struct tMdfHotSpot {
    /* 0x0 */ t3Vector mPos;
    /* 0xC */ int mBone; // within the part
};
struct tAnimBlendFrame;

// One level of detail of a model part. Size 0x8 (the PS2 bool is 4 bytes).
struct tModelPartData {
    /* 0x0 */ bool IsEnabled;
    /* 0x4 */ tModelPartVariant* Variants;
};

// One bone of a model part (PSP debug layout; only the name is declared). Size 0x50.
struct tMdfBone { // PSP names. Size 0x50.
    /* 0x00 */ char mName[16];
    /* 0x10 */ short mParentPartId;
    /* 0x12 */ short mParentId;
    /* 0x14 */ unsigned short mChanMask;
    /* 0x16 */ short mFlipSourceChanID;
    /* 0x18 */ unsigned char mFlipQuat[4];
    /* 0x1C */ char mPadTo16ByteAlign[4];
    /* 0x20 */ float mOffset[4];
    /* 0x30 */ float mQuaternion[4];
    /* 0x40 */ float mFlipOffsetScale[4];
};

// One part of a model, with four levels of detail. Size 0x58; PSP names.
struct tModelPartRef {
    /* 0x00 */ int PartID;
    /* 0x04 */ int PartBoneOffset;
    /* 0x08 */ int PartMorphOffset;
    /* 0x0C */ int PartMorphIndex; // the part's morph bit above TotalBones, or negative (see getGraftMask)
    /* 0x10 */ uint64_t PartMask; // 64-bit
    /* 0x18 */ tModelPartData ModelLOD[4];
    /* 0x38 */ tMdfBone* Bones;
    /* 0x3C */ tMdfHotSpot* HotSpots;
    /* 0x40 */ char* Unknown40; // the model data at the header's mOffsetVerts
    /* 0x44 */ int NumBones;
    /* 0x48 */ int NumHotSpots;
    /* 0x4C */ int NumMorphTargs;
    /* 0x50 */ int Variant;
    /* 0x54 */ char Unknown54[0x4];
};

// An animated skeletal model. Same offsets as the PSP build so far. Only the members used by decompiled code
// are declared.
class cAnimModel : public cZeroed {
public:
    cAnimModel();
    ~cAnimModel();
    tPose* getSkelPose() { return SkelPoses; }

    void init(int maxModelParts, int maxModelVariants);
    void setScale(float lengthScale, float widthScale);
    bool isPartEnabled(int partID, int lod) const;
    void addModelPart(int partID, tMdfBone* bones, int numBones, int* morphSources, int numMorphTargs); // ONLINE
    void addAnimMinPart(int partID);
    // Turns off one level of detail of a part, or all of them when lod is negative (unnamed; see
    // docs/unnamed_symbols.md).
    void disablePart(int partID, int lod); // descriptive name
    int getBoneSkelIndex(int partID, const char* boneName);
    // Turns on one level of detail of a part, or all of them when lod is negative (unnamed).
    void enablePart(int partID, int lod); // descriptive name
    void disableAllParts(); // turns off every level of detail of every part (unnamed)
    // The PSP's setModelPartVariant, by what it does; it also turns on all the part's levels of detail.
    void setModelPartVariant(int partID, int variant);
    t4Vector transformHotSpot(int partID, int hotSpot);
    float getLengthScale() const { return ScaleVect.x; } // PSP name (out of line there)
    // A bone offset, scaled by ScaleVect (PSP inline).
    t4Vector getBoneOffset(int bone) const
    {
        return t4Vector(BoneOffset[bone].x * ScaleVect.x, BoneOffset[bone].y * ScaleVect.y,
                        BoneOffset[bone].z * ScaleVect.z, BoneOffset[bone].w * ScaleVect.w);
    }
    // A bone's rest rotation (PSP name; out of line there).
    const t4Vector& getBoneQuaternion(int bone) const { return reinterpret_cast<const t4Vector*>(BoneQuaternion)[bone]; }
    // The root pose of one part in a blend frame (PSP name).
    tPose getFrameRoot(const tAnimBlendFrame& frame, int part);
    uint64_t getGraftMask(int partID, const char* names);
    void buildSkelMatrices();
    void compile(bool allowVariance);
    // Places the rider and board parts at the two poses.
    void transform(const tPose* poses);
    // Moves every bone's pose and matrices.
    void applyOffset(const t4Vector& offset);
    void blend(int numFrames, const tAnimBlendFrame* frames, bool minimalOnly);
    // Builds one bone's skeleton matrices from its pose. Real name unknown (inline in the PSP build).
    void transform(int bone, const tPose* pose); // PSP name: one bone's matrices from its pose

    /* 0x000 */ int MaxModelParts;
    /* 0x004 */ int MaxModelVariants;
    /* 0x008 */ int NumModelParts;
    /* 0x00C */ tModelPartRef* ModelRefs;
    /* 0x010 */ int TotalBones;
    /* 0x014 */ int MaxPartID;
    /* 0x018 */ bool AllowVariance; // PSP names from here to MorphChannels
    /* 0x01C */ int* PartModelOffset;
    /* 0x020 */ int* BoneChannelOffset;
    /* 0x024 */ t4Vector* BoneOffset;
    /* 0x028 */ void* BoneQuaternion; // tQuaternion* on the PSP
    /* 0x02C */ tPose* SkelPoses;
    /* 0x030 */ t4Matrix* SkelMatrices;
    /* 0x034 */ t4Matrix* SkelMatricesScaled;
    /* 0x038 */ t4Matrix* InvDefaultMatrices;
    /* 0x03C */ float* MorphChannels;
    /* 0x134 */ char Unknown134[0xC];
    /* 0x140 */ t4Vector ScaleVect;
    /* 0x150 */ uint64_t AllEnabledPartsMask; // 64-bit
    /* 0x158 */ uint64_t AnimMinPartsMask; // 64-bit
};

} // namespace ssx::online::ssx3::game

#endif /* ANIMATION_ANIMMODEL_H */
