// Copied from SSX 3 (the decomp's src/animation/animmodel.cpp).
#include "common.h"
#include "animation/animmodel.h"
#include "animation/mdfarchive.h"
#include "animation/animdatabase.h"
#include "animation/animsequencer.h"
#include "ai/rideranim.h"
#include "outside.h"
#include <string.h>
#include <stdlib.h>

namespace ssx::online::ssx3::game {

cAnimModel::cAnimModel()
{
    ScaleVect = t4Vector(1.0f, 1.0f, 1.0f, 1.0f);
    InvDefaultMatrices = 0;
    SkelMatrices = 0;
    SkelMatricesScaled = 0;
    SkelPoses = 0;
    ModelRefs = 0;
    PartModelOffset = 0;
    MorphChannels = 0;
    NumModelParts = 0;
    BoneOffset = 0;
    BoneQuaternion = 0;
    BoneChannelOffset = 0;
}

cAnimModel::~cAnimModel()
{
    delete[] InvDefaultMatrices;
    delete[] SkelMatrices;
    delete[] SkelMatricesScaled;
    delete[] SkelPoses;
    delete[] ModelRefs;
    delete[] PartModelOffset;
    delete[] MorphChannels;
    delete[] BoneOffset;
    delete[] static_cast<tQuaternion*>(BoneQuaternion);
    delete[] BoneChannelOffset;
}

void cAnimModel::init(int maxModelParts, int maxModelVariants)
{
    MaxModelParts = maxModelParts;
    MaxModelVariants = maxModelVariants;
    ModelRefs = new tModelPartRef[MaxModelParts];
    MEM_fill(ModelRefs, 0, MaxModelParts * sizeof(tModelPartRef));
    NumModelParts = 0;
}

// Adds a part of the model: its bones and morph targets. ONLINE: addModelPartLOD, given what it needs of the model's
// file, which is read outside.
void cAnimModel::addModelPart(int partID, tMdfBone* bones, int numBones, int* morphSources, int numMorphTargs)
{
    tModelPartRef* ref = &ModelRefs[NumModelParts++];
    ref->PartID = partID;
    for (int lod = 0; lod < 4; lod++) {
        ref->ModelLOD[lod].IsEnabled = 1;
    }
    ref->Bones = bones;
    ref->Unknown40 = reinterpret_cast<char*>(morphSources);
    ref->NumBones = numBones;
    ref->NumMorphTargs = numMorphTargs;
}

// Orders two records by their first word (a sort callback).
int compareInts(const void* a, const void* b)
{
    return *static_cast<const int*>(a) - *static_cast<const int*>(b);
}

void cAnimModel::setScale(float lengthScale, float widthScale)
{
    t4Vector scale;
    scale.x = lengthScale;
    scale.y = widthScale;
    scale.z = widthScale;
    scale.w = 1.0f;
    ScaleVect = scale;
}

// Finishes the model once its parts are added: trims ModelRefs to the parts in use and sorts them by part ID, lays
// the parts' bones and morph targets out one after another, allocates the skeleton arrays, resolves each level of
// detail's blended matrices (one table per variant when allowVariance is set, else one per level of detail),
// builds the inverse rest matrices and takes a copy of the graphics manager's texture references. From the PSP
// cAnimModel::compile(bool); retail does the pose and matrix math inline on VU0.
// 99.62% with register and spill differences. See docs/problematic_functions.md.
void cAnimModel::compile(bool allowVariance)
{
    AllowVariance = allowVariance;
    if (NumModelParts < MaxModelParts) {
        tModelPartRef* old = ModelRefs;
        ModelRefs = new tModelPartRef[NumModelParts];
        for (int i = 0; i < NumModelParts; i++) {
            ModelRefs[i] = old[i];
        }
        MaxModelParts = NumModelParts;
        if (old) {
            delete[] old;
        }
    }

    int numBones = 0;
    qsort(ModelRefs, NumModelParts, sizeof(tModelPartRef), compareInts);
    int numMorphs = 0;
    MaxPartID = ModelRefs[NumModelParts - 1].PartID;
    int* partBoneOffset = new int[MaxPartID + 1];
    MEM_fill(partBoneOffset, 0xFFFFFFFF, (MaxPartID + 1) * sizeof(int));
    PartModelOffset = new int[MaxPartID + 1];
    MEM_fill(PartModelOffset, 0xFFFFFFFF, (MaxPartID + 1) * sizeof(int));

    int morphIndex = 0;
    for (int i = 0; i < NumModelParts; i++) {
        int count = ModelRefs[i].NumBones;
        ModelRefs[i].PartMask = ((~0ULL << (64 - count - numBones)) >> (64 - count)) << numBones;
        ModelRefs[i].PartBoneOffset = numBones;
        ModelRefs[i].PartMorphOffset = numMorphs;
        partBoneOffset[ModelRefs[i].PartID] = numBones;
        numBones += count;
        PartModelOffset[ModelRefs[i].PartID] = i;
        numMorphs += ModelRefs[i].NumMorphTargs;
        if (ModelRefs[i].NumMorphTargs > 0) {
            ModelRefs[i].PartMorphIndex = morphIndex++;
        } else {
            ModelRefs[i].PartMorphIndex = -1;
        }
    }

    AllEnabledPartsMask = 0;
    for (int i = 0; i < NumModelParts; i++) {
        if (ModelRefs[i].NumMorphTargs) {
            ModelRefs[i].PartMask |= 1ULL << (numBones + ModelRefs[i].PartMorphIndex);
        }
        AllEnabledPartsMask |= ModelRefs[i].PartMask;
    }
    AnimMinPartsMask = 0;

    TotalBones = numBones;
    SkelMatrices = new t4Matrix[numBones];
    SkelMatricesScaled = new t4Matrix[numBones];
    SkelPoses = new tPose[numBones];
    for (int bone = 0; bone < numBones; bone++) {
        SkelMatrices[bone] = t4Matrix::Identity;
        SkelMatricesScaled[bone] = t4Matrix::Identity;
        SkelPoses[bone] = tPose::Identity;
    }
    BoneOffset = new t4Vector[numBones];
    BoneQuaternion = new tQuaternion[numBones];
    BoneChannelOffset = new int[numBones];

    int channel = 0;
    for (int i = 0; i < NumModelParts; i++) {
        int count = ModelRefs[i].NumBones;
        tMdfBone* bones = ModelRefs[i].Bones;
        for (int j = 0; j < count; j++) {
            BoneChannelOffset[ModelRefs[i].PartBoneOffset + j] = channel;
            unsigned short mask = bones[j].mChanMask;
            if (mask & 1) {
                channel += 3;
            }
            if (mask & 2) {
                channel += 3;
            }
        }
    }
    if (numMorphs) {
        MorphChannels = new float[numMorphs];
    }

    // ONLINE: cPS2GraphicsMan::ResolveCharModel, which makes a bone's parent one of the whole skeleton's.
    for (int i = 0; i < NumModelParts; i++) {
        for (int j = 0; j < ModelRefs[i].NumBones; j++) {
            tMdfBone& bone = ModelRefs[i].Bones[j];
            if (bone.mParentId >= 0) {
                bone.mParentId += partBoneOffset[bone.mParentPartId];
            }
        }
    }
    if (partBoneOffset) {
        delete[] partBoneOffset;
    }

    InvDefaultMatrices = new t4Matrix[numBones];
    for (int i = 0; i < NumModelParts; i++) {
        tMdfBone* bones = ModelRefs[i].Bones;
        for (int j = 0; j < ModelRefs[i].NumBones; j++) {
            tPose pose(as4Vector(bones[j].mOffset), asQuaternion(bones[j].mQuaternion));
            t4Matrix rest;
            pose.matrix(rest);
            if (bones[j].mParentId >= 0) {
                int index = ModelRefs[i].PartBoneOffset + j;
                t4Matrix m = rest * InvDefaultMatrices[bones[j].mParentId];
                InvDefaultMatrices[index] = m;
            } else {
                InvDefaultMatrices[ModelRefs[i].PartBoneOffset + j] = rest;
            }
        }
    }
    for (int b = 0; b < numBones; b++) {
        InvDefaultMatrices[b].transposeInverse();
    }

}

void cAnimModel::enablePart(int partID, int lod)
{
    int index;
    if (partID > MaxPartID || PartModelOffset == 0 || (index = PartModelOffset[partID]) < 0) {
        return;
    }
    tModelPartRef* ref = &ModelRefs[index];
    AllEnabledPartsMask |= ref->PartMask;
    if (lod < 0) {
        for (int i = 0; i < 4; i++) {
            ref->ModelLOD[i].IsEnabled = 1;
        }
        return;
    }
    ref->ModelLOD[lod].IsEnabled = 1;
}

void cAnimModel::disablePart(int partID, int lod)
{
    int index;
    if (partID > MaxPartID || PartModelOffset == 0 || (index = PartModelOffset[partID]) < 0) {
        return;
    }
    tModelPartRef* ref = &ModelRefs[index];
    AllEnabledPartsMask &= ~ref->PartMask;
    if (lod < 0) {
        for (int i = 0; i < 4; i++) {
            ref->ModelLOD[i].IsEnabled = 0;
        }
        return;
    }
    ref->ModelLOD[lod].IsEnabled = 0;
    for (int i = 0; i < 4; i++) {
        if (ref->ModelLOD[i].IsEnabled) {
            AllEnabledPartsMask |= ref->PartMask;
            break;
        }
    }
}

void cAnimModel::disableAllParts()
{
    for (int i = 0; i < NumModelParts; i++) {
        for (int j = 0; j < 4; j++) {
            ModelRefs[i].ModelLOD[j].IsEnabled = 0;
        }
    }
    AllEnabledPartsMask = 0;
}

// Whether the part is drawn at the given level of detail; parts that don't exist are never enabled.
bool cAnimModel::isPartEnabled(int partID, int lod) const
{
    int index;
    if (partID > MaxPartID || PartModelOffset == 0 || (index = PartModelOffset[partID]) < 0) {
        return false;
    }
    return ModelRefs[index].ModelLOD[lod].IsEnabled;
}

void cAnimModel::setModelPartVariant(int partID, int variant)
{
    int index;
    if (partID > MaxPartID || PartModelOffset == 0 || (index = PartModelOffset[partID]) < 0) {
        return;
    }
    tModelPartRef* ref = &ModelRefs[index];
    ref->Variant = variant;
    AllEnabledPartsMask |= ref->PartMask;
    for (int i = 0; i < 4; i++) {
        ref->ModelLOD[i].IsEnabled = 1;
    }
}

void cAnimModel::addAnimMinPart(int partID)
{
    tModelPartRef* ref = &ModelRefs[PartModelOffset[partID]];
    AnimMinPartsMask |= ref->PartMask;
}

// Unpacks a rotation stored as three floats (the PSP's DecodeQuat, out of line there). Each of x, y and z is
// rounded to an int n (truncated, one less when the value is <= 0) whose low bit picks the component's sign and
// whose second bit picks which component the remaining fraction belongs to; the remaining fraction u = v - 2(n >> 1)
// gives a scale term +-u(2 - u) in a and the square root of 1 - (u(u - 2))^2, signed by n + 1, in b. The quaternion
// is built from them.
static inline void DecodeQuat(tQuaternion* q, const float* data)
{
    // Read y and z first: retail loads them before x (getFrameRoot, 99.90% -> 99.96%).
    float y = data[1];
    float z = data[2];
    float x = data[0];
    t4Vector v(x, y, z, 0.0f);
    t4Vector a;
    t4Vector b;
    const float* vv = &v.x;
    float* va = &a.x;
    float* vb = &b.x;
    for (int k = 0; k < 3; k++) {
        float f = vv[k];
        int n = static_cast<int>(f); // truncates towards zero
        if (f + fabsf(f) == 0.0f) { // f <= 0
            n -= 1;
        }
        float h = static_cast<float>(n >> 1);
        float u = (f - h) - h;
        float s = ((u - 1.0f) - 1.0f) * u; // u(u - 2)
        float neg = 0.0f - s;
        va[k] = (n & 2) == 0 ? neg : s;
        // The EE's sqrt.s takes the root of the magnitude.
        float root = sqrtf(fabsf(neg * s + 1.0f));
        vb[k] = ((n + 1) & 2) == 0 ? root : 0.0f - root;
    }
    a.w = 0.0f; // unused
    b.w = 0.0f; // unused
    float ax = a.x;
    float ab = ax * a.y;
    float qw = ab * a.z;
    float qy = ab * b.z;
    float qz = ax * b.y;
    q->x = b.x;
    q->y = qy;
    q->z = qz;
    q->w = qw;
}

// One component of a rotation for the mirrored skeleton: index 0-3 picks x, y, z or w, 4-7 the same negated. Written
// out in place (an inline function's parameter copies change which address the loop pass hoists).
#define FLIP_QUAT_COMPONENT(q, index) ((index) < 4 ? (q)[index] : -(q)[(index) - 4])

// 99.96%: same code; only two stores of the copy of the three rotation floats into DecodeQuat's input are swapped
// (retail stores y, z, x; ours y, x, z). See docs/problematic_functions.md.
// Finds the part in the frame's animation, reads its root position and rotation channels, mirrors them for a
// flipped frame and, for a part with no parent, places them in the frame's orientation offset.
tPose cAnimModel::getFrameRoot(const tAnimBlendFrame& frame, int part)
{
    const tAnimSourceFrame& sf = frame.SourceFrame;
    int numParts = cAnimDataBase::getAnimDataBase()->getNumFrameParts(sf.AnimID);
    for (int i = 0; i < numParts; i++) {
        if (cAnimDataBase::getAnimDataBase()->getFramePartID(sf.AnimID, i) != part) {
            continue;
        }
        tModelPartRef* ref = &ModelRefs[PartModelOffset[part]];
        int boneOffset = ref->PartBoneOffset;
        tMdfBone* bone = ref->Bones;
        int chan;
        if (frame.IsFlipped) {
            chan = BoneChannelOffset[bone->mFlipSourceChanID + boneOffset];
        } else {
            chan = BoneChannelOffset[boneOffset];
        }
        chan -= BoneChannelOffset[boneOffset];

        tPose pose;
        float pos[3] = {};
        cAnimDataBase::getAnimDataBase()->getFramePartData(pos, &sf, i, chan, 3);
        pose.P = t4Vector(pos[0], pos[1], pos[2], 1.0f);
        if (frame.IsFlipped) {
            pose.P = pose.P.scale(as4Vector(bone->mFlipOffsetScale));
        }
        if (bone->mParentPartId == -1) {
            pose.P = frame.OrientationOffset.xform(pose.P);
        }

        float rot[3] = {};
        cAnimDataBase::getAnimDataBase()->getFramePartData(rot, &sf, i, chan + 3, 3);
        DecodeQuat(static_cast<tQuaternion*>(&pose.Q), rot);
        if (frame.IsFlipped) {
            pose.Q = tQuaternion(FLIP_QUAT_COMPONENT(pose.Q, bone->mFlipQuat[3]),
                                 FLIP_QUAT_COMPONENT(pose.Q, bone->mFlipQuat[0]),
                                 FLIP_QUAT_COMPONENT(pose.Q, bone->mFlipQuat[1]),
                                 FLIP_QUAT_COMPONENT(pose.Q, bone->mFlipQuat[2]));
        }
        if (bone->mParentPartId == -1) {
            pose.Q = static_cast<const tquat&>(frame.OrientationOffset.Q) * pose.Q;
        }
        return pose;
    }
    return tPose::Identity;
}

// Moves offset toward target by t (the PSP's OffsetBlend; EA hand-written VU0 code, inline on the PS2):
// offset * 1 - offset * t + target * t, all four components.
static inline void OffsetBlend(t4Vector& offset, const t4Vector& target, float t)
{
    offset = t4Vector(offset.x - offset.x * t + target.x * t, offset.y - offset.y * t + target.y * t,
                      offset.z - offset.z * t + target.z * t, offset.w - offset.w * t + target.w * t);
}

// Turns rotation toward target by t (the PSP's QuaternionBlend; EA hand-written VU0 and MMI code, inline on the
// PS2): target is negated when the two point apart (the sign bit of their four-component dot product), then the
// linear blend is normalised over all four components.
static inline void QuaternionBlend(tQuaternion& rotation, const tQuaternion& target, float t)
{
    t4Vector r = rotation;
    t4Vector tg = target;
    float dot = r.x * tg.x + r.y * tg.y + r.z * tg.z + r.w * tg.w;
    if (signbit(dot)) {
        tg = t4Vector(-tg.x, -tg.y, -tg.z, -tg.w);
    }
    t4Vector blend(r.x - r.x * t + tg.x * t, r.y - r.y * t + tg.y * t, r.z - r.z * t + tg.z * t,
                   r.w - r.w * t + tg.w * t);
    float scale = 1.0f / sqrtf(t4LengthSquared4(blend));
    *static_cast<t4Vector*>(&rotation) = blend * scale;
}

// The bones and morph targets that the frames so far blend the same way (no source name; a local of
// cAnimModel::blend). Size 0x110.
struct tChanMask {
    /* 0x000 */ uint64_t Mask; // 64-bit
    /* 0x008 */ float Weights[64]; // each frame's share
    /* 0x108 */ float Total; // the weight given at higher priorities
    /* 0x10C */ float Pending; // the weight of the current priority so far
};

// 99.86%: same logic and calls; a few registers and DecodeQuat's input copy order differ
// (see docs/problematic_functions.md).
// Splits the bones into levels that the frames cover alike and gives each frame its share in each level (a lower
// priority only gets what the higher ones left), then reads every frame's channels and blends them into the bone
// offsets, rotations and morph weights. Bones no frame set go back to their rest pose.
void cAnimModel::blend(int numFrames, const tAnimBlendFrame* frames, bool minimalOnly)
{
    cAnimDataBase* db = cAnimDataBase::TheAnimDataBase;
    t4Vector offset;
    tQuaternion rotation;
    float morphs[128];
    float flipMorphs[128] = {};
    float channels[128] = {}; // ONLINE: 0 where an animation has fewer
    int rotationSet[64];
    int offsetSet[64];
    int morphSet[8];
    tChanMask levels[64];

    MEM_fill(rotationSet, 0, sizeof(rotationSet));
    int numLevels = 1;
    MEM_fill(offsetSet, 0, sizeof(offsetSet));
    MEM_fill(morphSet, 0, sizeof(morphSet));
    levels[0].Mask = ~0ULL;
    levels[0].Total = 0.0f;
    levels[0].Pending = 0.0f;
    int priority = frames[0].Priority;
    for (int f = 0; f < numFrames; f++) {
        const tAnimBlendFrame& frame = frames[f];
        if (frame.Weight < 0.03f) {
            for (int l = 0; l < numLevels; l++) {
                levels[l].Weights[f] = 0.0f;
            }
            continue;
        }
        if (frame.Priority < priority) {
            for (int l = 0; l < numLevels; l++) {
                levels[l].Total += (1.0f - levels[l].Total) * levels[l].Pending;
                if (levels[l].Total > 1.0f) {
                    levels[l].Total = 1.0f;
                }
                levels[l].Pending = 0.0f;
            }
            priority = frame.Priority;
        }

        uint64_t mask = 0;
        int numParts = db->getNumFrameParts(frame.SourceFrame.AnimID);
        for (int p = 0; p < numParts; p++) {
            int partID = db->getFramePartID(frame.SourceFrame.AnimID, p);
            if (partID > MaxPartID) {
                continue;
            }
            int ref = PartModelOffset[partID];
            if (ref >= 0) {
                tModelPartRef* part = &ModelRefs[ref];
                mask |= part->PartMask;
            }
        }
        mask &= AllEnabledPartsMask;
        mask &= frame.Mask;
        if (minimalOnly) {
            mask &= AnimMinPartsMask;
        }

        int count = numLevels;
        for (int l = 0; l < count; l++) {
            uint64_t in = levels[l].Mask & mask;
            uint64_t out = levels[l].Mask & ~mask;
            if (in == 0) {
                levels[l].Mask = out;
                levels[l].Weights[f] = 0.0f;
                continue;
            }
            if (out != 0) {
                levels[numLevels].Mask = out;
                levels[numLevels].Total = levels[l].Total;
                levels[numLevels].Pending = levels[l].Pending;
                levels[numLevels].Weights[f] = 0.0f;
                if (f != 0) {
                    MEM_copy(levels[numLevels].Weights, levels[l].Weights, f * sizeof(float));
                }
                numLevels++;
            }
            levels[l].Mask = in;
            levels[l].Pending += frame.Weight;
            float weight = (1.0f - levels[l].Total) * frame.Weight / levels[l].Pending;
            if (weight < 0.03f) {
                weight = 0.0f;
            } else if (weight >= 0.97f) {
                weight = 1.0f;
            }
            levels[l].Weights[f] = weight;
        }
    }

    for (int l = 0; l < numLevels; l++) {
        for (int f = 0; f < numFrames; f++) {
            float w = levels[l].Weights[f];
            if (w == 0.0f) {
                continue;
            }
            const tAnimBlendFrame& frame = frames[f];
            const tAnimSourceFrame& sf = frame.SourceFrame;
            int numParts = db->getNumFrameParts(sf.AnimID);
            for (int p = 0; p < numParts; p++) {
                int partID = db->getFramePartID(sf.AnimID, p);
                if (partID > MaxPartID) {
                    continue;
                }
                int refIndex = PartModelOffset[partID];
                if (refIndex < 0) {
                    continue;
                }
                tModelPartRef* ref = &ModelRefs[refIndex];
                uint64_t levelMask = levels[l].Mask;
                if ((ref->PartMask & levelMask) == 0) {
                    continue;
                }
                int numMorphs = ref->NumMorphTargs;
                int morphIndex = ref->PartMorphIndex;
                if (numMorphs != 0 && ((levelMask >> (TotalBones + morphIndex)) & 1)) {
                    int morphOffset = ref->PartMorphOffset;
                    float* morph;
                    if (w == 1.0f) {
                        morph = &MorphChannels[morphOffset];
                    } else {
                        morph = &morphs[morphOffset];
                    }
                    if (frame.IsFlipped) {
                        db->getFramePartData(flipMorphs, &sf, p, 0, numMorphs);
                        for (int k = 0; k < numMorphs; k++) {
                            morph[k] = flipMorphs[reinterpret_cast<const int*>(ref->Unknown40)[k]];
                        }
                    } else {
                        db->getFramePartData(morph, &sf, p, 0, numMorphs);
                    }
                    if (w == 1.0f) {
                        morphSet[morphIndex] = 1;
                    } else {
                        float* out = &MorphChannels[morphOffset];
                        float invW = 1.0f - w;
                        for (int k = 0; k < numMorphs; k++) {
                            out[k] = invW * out[k] + w * morph[k];
                        }
                    }
                }

                if (ref->NumBones > 0) {
                    db->getFramePartData(channels, &sf, p, 0, 128);
                }
                int first = ref->PartBoneOffset;
                tMdfBone* bone = ref->Bones;
                for (int b = first; b < first + ref->NumBones; b++, bone++) {
                    if (((levels[l].Mask >> b) & 1) == 0) {
                        continue;
                    }
                    int chan;
                    if (frame.IsFlipped) {
                        chan = BoneChannelOffset[bone->mFlipSourceChanID + first];
                    } else {
                        chan = BoneChannelOffset[b];
                    }
                    chan -= BoneChannelOffset[first];
                    if (bone->mChanMask & 1) {
                        t4Vector* target = (w == 1.0f) ? &BoneOffset[b] : &offset;
                        target->x = channels[chan];
                        target->y = channels[chan + 1];
                        target->z = channels[chan + 2];
                        target->w = 1.0f;
                        chan += 3;
                        if (frame.IsFlipped) {
                            *target = target->scale(as4Vector(bone->mFlipOffsetScale));
                        }
                        if (bone->mParentPartId == -1) {
                            *target = frame.OrientationOffset.xform(*target);
                        }
                        if (w == 1.0f) {
                            offsetSet[b] = 1;
                        } else {
                            OffsetBlend(BoneOffset[b], *target, w);
                        }
                    }
                    if (bone->mChanMask & 2) {
                        tQuaternion* target = (w == 1.0f) ? &reinterpret_cast<tQuaternion*>(BoneQuaternion)[b] : &rotation;
                        const float* rot = &channels[chan];
                        DecodeQuat(target, rot);
                        if (frame.IsFlipped) {
                            *target = tQuaternion(FLIP_QUAT_COMPONENT(*target, bone->mFlipQuat[3]),
                                                  FLIP_QUAT_COMPONENT(*target, bone->mFlipQuat[0]),
                                                  FLIP_QUAT_COMPONENT(*target, bone->mFlipQuat[1]),
                                                  FLIP_QUAT_COMPONENT(*target, bone->mFlipQuat[2]));
                        }
                        if (bone->mParentPartId == -1) {
                            // Assigned as a tquat, as the PSP does: no tQuaternion(const tquat&) copy.
                            static_cast<tquat&>(*target) =
                                static_cast<const tquat&>(frame.OrientationOffset.Q) * *target;
                        }
                        if (w == 1.0f) {
                            rotationSet[b] = 1;
                        } else {
                            QuaternionBlend(reinterpret_cast<tQuaternion*>(BoneQuaternion)[b], *target, w);
                        }
                    }
                }
            }
        }
    }

    for (int i = 0; i < NumModelParts; i++) {
        tMdfBone* bones = ModelRefs[i].Bones;
        for (int k = 0; k < ModelRefs[i].NumBones; k++) {
            int b = k + ModelRefs[i].PartBoneOffset;
            if (!offsetSet[b]) {
                BoneOffset[b] = as4Vector(bones[k].mOffset);
            }
            if (!rotationSet[b]) {
                reinterpret_cast<tQuaternion*>(BoneQuaternion)[b] = asQuaternion(bones[k].mQuaternion);
            }
        }
        if (ModelRefs[i].PartMorphIndex >= 0 && !morphSet[ModelRefs[i].PartMorphIndex]) {
            MEM_fill(&MorphChannels[ModelRefs[i].PartMorphOffset], 0, ModelRefs[i].NumMorphTargs * sizeof(float));
        }
    }
}

// Retail scales straight into SkelMatricesScaled[bone] with no temporary, which only the out-parameter
// scale() gives (a returned t4Matrix is always copied: 59.82%, or 80.32% with a placement new).
void cAnimModel::transform(int bone, const tPose* pose)
{
    pose->matrix(SkelMatrices[bone]);
    SkelMatrices[bone].scale(ScaleVect, SkelMatricesScaled[bone]);
}

// Builds every part's bone poses from its parent's: a part's root bones take the next of the given poses.
void cAnimModel::transform(const tPose* poses)
{
    for (int part = 0; part < NumModelParts; part++) {
        tMdfBone* bones = ModelRefs[part].Bones;
        for (int i = 0; i < ModelRefs[part].NumBones; i++) {
            int bone = i + ModelRefs[part].PartBoneOffset;
            tMdfBone* boneInfo = &bones[i];
            const tPose* parent;
            short parentId = boneInfo->mParentId;
            if (parentId < 0) {
                parent = poses++;
            } else {
                parent = &SkelPoses[parentId];
            }
            tPose local;
            local.P = getBoneOffset(bone);
            local.Q = static_cast<t4Vector*>(BoneQuaternion)[bone];
            SkelPoses[bone] = *parent * local;
        }
    }
}

void cAnimModel::buildSkelMatrices()
{
    for (int bone = 0; bone < TotalBones; bone++) {
        transform(bone, &SkelPoses[bone]);
    }
}

t4Vector cAnimModel::transformHotSpot(int partID, int hotSpot)
{
    for (int i = 0; i < NumModelParts; i++) {
        if (ModelRefs[i].PartID == partID) {
            return SkelMatricesScaled[ModelRefs[i].HotSpots[hotSpot].mBone + ModelRefs[i].PartBoneOffset] *
                   t4Vector(ModelRefs[i].HotSpots[hotSpot].mPos, 1.0f);
        }
    }
    return t4Vector::Origin;
}

void cAnimModel::applyOffset(const t4Vector& offset)
{
    for (int i = 0; i < NumModelParts; i++) {
        for (int j = 0; j < ModelRefs[i].NumBones; j++) {
            int bone = j + ModelRefs[i].PartBoneOffset;
            SkelPoses[bone].P += offset;
            SkelMatrices[bone].setOffset(SkelMatrices[bone].getOffset() + offset);
            SkelMatricesScaled[bone].setOffset(SkelMatricesScaled[bone].getOffset() + offset);
        }
    }
}

// The skeleton index of the part's bone with this name, or -1.
int cAnimModel::getBoneSkelIndex(int partID, const char* boneName)
{
    tModelPartRef& part = ModelRefs[PartModelOffset[partID]];
    const tMdfBone* bones = part.Bones;
    for (int i = 0; i < part.NumBones; i++) {
        if (strcmp(bones[i].mName, boneName) == 0) {
            return part.PartBoneOffset + i;
        }
    }
    return -1;
}

// A bit for each bone of the part named in the comma-separated list. A name that starts "morph" instead sets
// the part's morph bit, above the skeleton's bones, if the part has one.
uint64_t cAnimModel::getGraftMask(int partID, const char* names)
{
    if (partID > MaxPartID || PartModelOffset == 0 || PartModelOffset[partID] < 0) {
        return 0;
    }
    const char* token = names;
    tModelPartRef* part = &ModelRefs[PartModelOffset[partID]];
    uint64_t mask = 0;
    while (*token) {
        const char* end = token;
        while (*end && *end != ',') {
            end++;
        }
        int length = end - token;
        if (part->PartMorphIndex >= 0 && strncmp(token, "morph", length) == 0) {
            mask |= 1ULL << (part->PartMorphIndex + TotalBones);
        } else {
            const tMdfBone* bones = part->Bones;
            for (int i = 0; i < part->NumBones; i++) {
                if (strncmp(bones[i].mName, token, length) == 0 && bones[i].mName[length] == 0) {
                    mask |= 1ULL << (part->PartBoneOffset + i);
                    break;
                }
            }
        }
        token = end + (*end == ',');
    }
    return mask;
}

} // namespace ssx::online::ssx3::game
