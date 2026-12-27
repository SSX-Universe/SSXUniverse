// Copied from SSX (2000)'s decomp (animation/boardermodel.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/sequencelist.h"
#include "math/matrix.h"
#include "math/vector.h"
#include <string.h>
#include "animation/boardermodel.h"
#include "math/eamath.h"
#include "animation/sequencenode.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// A matrix of the list for the VU0 operators (descriptive name).
static inline t4Matrix& matrixAt(tDrawMatrix* matrices, int index)
{
    return reinterpret_cast<t4Matrix&>(matrices[index]);
}
static inline float getX(const t3Vector& v) { return v.Vector.X; }
// Descriptive name: the vector without its w.
static inline const t3Vector& asT3(const t4Vector& v) { return reinterpret_cast<const t3Vector&>(v); }

// A pose's angles in radians (descriptive name).
static inline t3Vector anglesOf(const tJointAngles* pose)
{
    return t3Vector(pose->X * (6.2831855f / 16384.0f), pose->Y * (6.2831855f / 16384.0f),
                    pose->Z * (6.2831855f / 16384.0f));
}

// Descriptive name: poses a bone: its parent's matrix, then its own position and angles.
static inline void poseBone(tDrawMatrix& matrix, const tDrawMatrix& parent, const t3Vector& position,
                            const t3Vector& angles)
{
    matrix = parent;
    t4Matrix local;
    setFrameMatrix(local, position, angles);
    reinterpret_cast<t4Matrix&>(matrix) *= local;
}

static inline void poseBone(tDrawMatrix& matrix, const tDrawMatrix& parent, const t3Vector& position,
                            const tJointAngles& pose)
{
    t3Vector angles = anglesOf(&pose);
    matrix = parent;
    t4Matrix local;
    setFrameMatrix(local, position, angles);
    reinterpret_cast<t4Matrix&>(matrix) *= local;
}

void poseChildBones(cBoarderModelPart* item, int parent, const tDrawMatrix* parentMatrix);
void poseRiderBones(cBoarderModelPart*, const t4Matrix*, const t4Vector*, const t4Vector*);
void solveTwoBoneIK(cBoarderModelPart* item, int upper, int lower, int end, const t4Vector* target,
                   tDrawMatrix* matrices);

// The constructors the rider's model builds with (ai/boarder has them in line too).
inline tPartSequences::tPartSequences()
{
    ps2_ptr_cast<tSequenceNode*>(this)->initList();
}
inline tBlendedPose::tBlendedPose()
{
    Scale.set(1.0f, 1.0f, 1.0f);
    HasExtras = 0;
    Sequences = 0;
}

// Poses the bones below one, each from its parent's matrix.
void poseChildBones(cBoarderModelPart* item, int parent, const tDrawMatrix* parentMatrix)
{
    for (int i = 0; i < item->Header.NumBones; i++) {
        if (item->Bones[i].Parent == parent) {
            item->Matrices[i] = *parentMatrix;
            t4Matrix local;
            setFrameMatrix(local, item->Bones[i].Position, anglesOf(&item->Pose->Joints[i]));
            reinterpret_cast<t4Matrix&>(item->Matrices[i]) *= local;
            poseChildBones(item, i, &item->Matrices[i]);
        }
    }
}

// The vector is filled through a float pointer: only so is each component stored as it is read.
t4Vector cBoarderModelPart::transformHotSpot(int index, const t4Matrix* matrices)
{
    ASSERT(index < Header.NumHotSpots);
    t4Vector spot;
    float* out = spot.elements();
    out[0] = HotSpots[index].x;
    out[1] = HotSpots[index].y;
    out[2] = HotSpots[index].z;
    out[3] = 1.0f;
    return matrices[HotSpots[index].Bone] * spot;
}

// Poses the body: the hips, back, head and arms from their parents, and the two legs so that the feet reach two
// points.
void poseRiderBones(cBoarderModelPart* item, const t4Matrix* matrix, const t4Vector* first,
                               const t4Vector* second)
{
    ASSERT(item->Bones[0].Parent == -1);
    poseBone(item->Matrices[0], reinterpret_cast<const tDrawMatrix&>(*matrix), item->Bones[0].Position,
             item->Pose->Joints[0]);
    for (int i = 1; i < 13; i++) {
        int parent = item->Bones[i].Parent;
        ASSERT(parent < i && parent >= 0);
        poseBone(item->Matrices[i], item->Matrices[parent], item->Bones[i].Position,
                 item->Pose->Joints[i]);
    }
    solveTwoBoneIK(item, 0x10, 0x11, 0x12, first, item->Matrices);
    solveTwoBoneIK(item, 0xD, 0xE, 0xF, second, item->Matrices);
}

// Descriptive name.
static inline float clamp(float value, float min, float max)
{
    return value < min ? min : value > max ? max : value;
}

// Descriptive name: the angle at which two bones, their lengths given as parts of the distance, meet over that
// distance.
static inline float getBend(float first, float second)
{
    if (first + second <= 1.0f) {
        return 0.0f;
    }
    float firstSquared = first * first;
    float secondSquared = second * second;
    float difference = firstSquared - secondSquared;
    float sum = firstSquared + secondSquared;
    // How far the joint between them is from the straight line.
    float height = EA::Math::fSqrt(sum + sum - difference * difference - 1.0f) * 0.5f;
    float firstSine = height / first;
    float secondSine = height / second;
    firstSine = clamp(firstSine, -0.99999f, 0.99999f);
    secondSine = clamp(secondSine, -0.99999f, 0.99999f);
    return EA::Math::fASin(firstSine) + EA::Math::fASin(secondSine);
}

// Bends a limb of two bones so that its end, last, reaches the target: the second bone turns about z, then the first
// one so that the end lies in the target's direction.
void solveTwoBoneIK(cBoarderModelPart* item, int first, int middle, int last, const t4Vector* target,
                               tDrawMatrix* matrices)
{
    poseBone(matrices[first], matrices[item->Bones[first].Parent], item->Bones[first].Position,
             item->Pose->Joints[first]);
    ASSERT(item->Bones[middle].Parent == first);
    ASSERT(item->Bones[last].Parent == middle);
    poseBone(matrices[first], matrices[item->Bones[first].Parent], item->Bones[first].Position,
             item->Pose->Joints[first]);
    t4Vector origin = getMatrixPosition(ps2_ptr_cast<t4Matrix*>(matrices)[first]);
    t4Vector direction = *target - origin;
    float distance = ~direction;
    const tModelBone* bones = item->Bones.data();
    direction /= distance;
    float bend = getBend(bones[middle].Position.Vector.X / distance, bones[last].Position.Vector.X / distance);
    if (bend < 0.2f) { // the limb is never quite straight
        bend = 0.2f;
    }
    float sine;
    float cosine;
    fSinCos(bend, &sine, &cosine);
    // Where the end is with the second bone turned, relative to the first joint, then in the model.
    t4Vector reach(item->Bones[middle].Position.Vector.X + cosine * item->Bones[last].Position.Vector.X,
                   sine * item->Bones[last].Position.Vector.X, 0.0f, 1.0f);
    t4Vector end = ps2_ptr_cast<t4Matrix*>(matrices)[first] * reach;
    // Turns the first bone from where the end is now towards the target.
    t4Vector current = !(end - origin);
    t4Vector axis = direction % current;
    float length = ~axis;
    if (length > 0.001f) {
        axis /= length;
        length = EA::Math::fASin(length < 0.99999f ? length : 0.99999f);
        ps2_ptr_cast<t4Matrix*>(matrices)[first].preRotate(t4Vector(asT3(axis), 0.0f), length);
    }
    poseBone(matrices[middle], matrices[first], item->Bones[middle].Position, t3Vector(0.0f, 0.0f, -bend));
    poseBone(matrices[last], matrices[middle], item->Bones[last].Position, item->Pose->Joints[last]);
}

// Poses the part's bones; each parent's matrix comes from the part of the model that has the parent.
void cBoarderModelPart::poseBones(cBoarderModel* model)
{
    for (int i = 0; i < Header.NumBones; i++) {
        ASSERT(Bones[i].Part < 17);
        const cBoarderModelPart* parent = &model->Parts[model->PartMeshes[Bones[i].Part]];
        Matrices[i] = parent->Matrices[Bones[i].Parent];
        if (!IsBlended) {
            t4Matrix local;
            setFrameMatrix(local, Bones[i].Position, anglesOf(&Pose->Joints[i]));
            reinterpret_cast<t4Matrix&>(Matrices[i]) *= local;
        } else {
            t4Matrix local;
            setFrameMatrix(local, Pose->Extras[i], anglesOf(&Pose->Joints[i]));
            reinterpret_cast<t4Matrix&>(Matrices[i]) *= local;
        }
    }
}

cBoarderModel::cBoarderModel()
{
    InUse = 0;
    NumParts = 0;
    for (int i = 0; i < 17; i++) {
        Poses[i].setSequences(&Sequences[i]);
    }
    MEM_fill(MeshParts, -1, sizeof(MeshParts));
    MEM_fill(PartMeshes, -1, sizeof(PartMeshes));
    Scale.Vector.X = Scale.Vector.Y = Scale.Vector.Z = 1.0f;
}

// Empties it.
void cBoarderModel::reset()
{
    NumParts = 0;
    InUse = 0;
    Parts.clear();
}

// Gives the first five parts their poses.
void cBoarderModel::linkPoses()
{
    for (size_t j = 0; j < 5 && j < Parts.size(); j++) {
        Parts[j].Pose = &Poses[j];
    }
}

// Starts a new blend of every part.
void cBoarderModel::resetPoses()
{
    for (int i = 0; i < 17; i++) {
        Poses[i].clearBlend();
    }
}

// Ends the blend of every part.
void cBoarderModel::applyPoseBlends()
{
    for (int i = 0; i < 17; i++) {
        Poses[i].applyBlend();
    }
}

// Sets where the bones' matrices are, and shares them out (tCharModel::setMatrixBuffers).
void cBoarderModel::setMatrixData(t4Matrix* data)
{
    for (cBoarderModelPart& part : Parts) {
        part.Matrices = reinterpret_cast<tDrawMatrix*>(data);
        data += part.Header.NumBones;
    }
}

// Scales the skeleton and the poses. ONLINE: the smaller alpine board is only the menus' (kLoad_SmallAlpineBoard).
void cBoarderModel::setScale(float scale)
{
    Scale.Vector.X = Scale.Vector.Y = Scale.Vector.Z = scale;
    for (int i = 0; i < NumParts; i++) {
        Poses[i].Scale.set(scale, scale, scale);
    }
    for (cBoarderModelPart& part : Parts) { // cBoarderModelPart::scaleModel
        for (tModelBone& bone : part.Bones) {
            bone.Position *= scale;
        }
        for (tHotSpot& spot : part.HotSpots) {
            spot.x *= scale;
            spot.y *= scale;
            spot.z *= scale;
        }
    }
}

// The position of a hot spot of a part.
t4Vector cBoarderModel::transformHotSpot(int item, int index, const t4Matrix* matrices)
{
    return Parts[item].transformHotSpot(index, matrices);
}

// Poses the board: its bones hang on the board's matrix.
void cBoarderModel::poseBoard(const t4Matrix* matrix)
{
    poseChildBones(&Parts[1], -1, reinterpret_cast<const tDrawMatrix*>(matrix));
}

// Poses the body: its bones hang on the rider's matrix.
void cBoarderModel::poseBody(const t4Matrix* matrix)
{
    poseChildBones(&Parts[0], -1, reinterpret_cast<const tDrawMatrix*>(matrix));
}

// Poses the body with the feet at two points.
void cBoarderModel::poseRider(const t4Matrix* matrix, const t4Vector* first, const t4Vector* second)
{
    poseRiderBones(&Parts[0], matrix, first, second);
}

// Poses the parts from this one on, which hang on others.
void cBoarderModel::poseMeshes(int i)
{
    for (; i < static_cast<int>(Parts.size()); i++) {
        if (Parts[i].Pose) { // ONLINE: as linkPoses only gives five one
            Parts[i].poseBones(this);
        }
    }
}

void cBoarderModel::load(const std::vector<cBoarderModelPart>& parts, t4Matrix* matrices, float scale)
{
    Parts = parts;
    NumParts = static_cast<int>(Parts.size()); // more poses than the game scales, which the others never look at
    for (int i = 0; i < NumParts; i++) {
        MeshParts[i] = Parts[i].Header.PartId;
        PartMeshes[MeshParts[i]] = i;
    }
    linkPoses();
    setMatrixData(matrices);
    setScale(scale);
    InUse = 1;
}

} // namespace ssx::online::ssx1::ride
