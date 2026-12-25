// Copied from SSX Tricky's decomp (animation/boardermodel.cpp): changed only to run in SSX Online (// ONLINE:); the posing only.
#include "ai/boardercache.h"
#include "ai/boardermodel.h"
#include "math/eamath.h"
#include "bx/math3d.h"

namespace ssx::online::tricky::ride {
static inline t3vect& operator*=(t3vect& v, float scale)
{
    v.x() *= scale;
    v.y() *= scale;
    v.z() *= scale;
    return v;
}

static inline void setFrameMatrix(t4Matrix& matrix, const t3Vector& position, const t3Vector& angles)
{
    float sinX;
    float cosX;
    float sinY;
    float cosY;
    float sinZ;
    float cosZ;
    fSinCos(angles.Vector.X, &sinX, &cosX);
    fSinCos(angles.Vector.Y, &sinY, &cosY);
    fSinCos(angles.Vector.Z, &sinZ, &cosZ);
    float sinXsinY = sinX * sinY;
    float cosXsinZ = cosX * sinZ;
    matrix.Rows[0].Vector.X = cosY * cosZ;
    matrix.Rows[0].Vector.Y = -cosY * sinZ;
    matrix.Rows[0].Vector.Z = sinY;
    matrix.Rows[0].Vector.W = 0.0f;
    matrix.Rows[1].Vector.X = sinXsinY * cosZ + cosXsinZ;
    matrix.Rows[1].Vector.Y = cosX * cosZ - sinXsinY * sinZ;
    matrix.Rows[1].Vector.Z = -sinX * cosY;
    matrix.Rows[1].Vector.W = 0.0f;
    matrix.Rows[2].Vector.X = sinX * sinZ - cosX * sinY * cosZ;
    matrix.Rows[2].Vector.Y = cosXsinZ * sinY + sinX * cosZ;
    matrix.Rows[2].Vector.Z = cosX * cosY;
    matrix.Rows[2].Vector.W = 0.0f;
    matrix.Rows[3].Vector.X = position.Vector.X;
    matrix.Rows[3].Vector.Y = position.Vector.Y;
    matrix.Rows[3].Vector.Z = position.Vector.Z;
    matrix.Rows[3].Vector.W = 1.0f;
}

// Descriptive name: poses a joint: its parent's matrix, then its own position and angles.
static inline void poseJoint(t4Matrix& joint, const t4Matrix& parent, const t3Vector& position, const t3Vector& angles)
{
    joint = parent;
    t4Matrix local;
    setFrameMatrix(local, position, angles);
    joint *= local;
}

t4Matrix gBoneMatrices[kMaxBones];

void cBoarderModelPart::poseChildren(int parent, t4Matrix* matrix)
{
    for (int i = 0; i < NumJoints; i++) {
        if (Joints[i].ParentJoint == parent) {
            poseJoint(Matrices[i], *matrix, Skeleton->JointPositions[i], Skeleton->JointAngles[i]);
            poseChildren(i, &Matrices[i]);
        }
    }
}

t4Vector cBoarderModelPart::transformHotSpot(int index, t4Matrix* matrices)
{
    return matrices[HotSpots[index].Joint] * t4Vector(HotSpots[index].Position, 1.0f);
}

void cBoarderModelPart::poseWithIK(t4Matrix* matrix, const t4Vector* foot1, const t4Vector* foot0)
{
    poseJoint(Matrices[0], *matrix, Skeleton->JointPositions[0], Skeleton->JointAngles[0]);
    // The hips, knees and feet come last.
    for (int i = 1; i < kRiderJoint_Hip0; i++) {
        poseJoint(Matrices[i], Matrices[Joints[i].ParentJoint], Skeleton->JointPositions[i], Skeleton->JointAngles[i]);
    }
    solveTwoBoneIK(kRiderJoint_Hip1, kRiderJoint_Knee1, kRiderJoint_Foot1, foot1, Matrices);
    solveTwoBoneIK(kRiderJoint_Hip0, kRiderJoint_Knee0, kRiderJoint_Foot0, foot0, Matrices);
}

// Sets the rotation by an angle about an axis.
static inline void setRotation(t4Matrix& m, const t4Vector& axis, float angle)
{
    float s;
    float c;
    fSinCos(angle, &s, &c);
    float t = 1.0f - c;
    float tx = t * axis.Vector.X;
    float ty = t * axis.Vector.Y;
    float tz = t * axis.Vector.Z;
    float sx = s * axis.Vector.X;
    float sy = s * axis.Vector.Y;
    float sz = s * axis.Vector.Z;
    m.Rows[0].x() = tx * axis.Vector.X + c;
    m.Rows[1].x() = tx * axis.Vector.Y + sz;
    m.Rows[2].x() = tx * axis.Vector.Z - sy;
    m.Rows[3].x() = 0.0f;
    m.Rows[0].y() = ty * axis.Vector.X - sz;
    m.Rows[1].y() = ty * axis.Vector.Y + c;
    m.Rows[2].y() = ty * axis.Vector.Z + sx;
    m.Rows[3].y() = 0.0f;
    m.Rows[0].z() = tz * axis.Vector.X + sy;
    m.Rows[1].z() = tz * axis.Vector.Y - sx;
    m.Rows[2].z() = tz * axis.Vector.Z + c;
    m.Rows[3].z() = 0.0f;
    m.Rows[0].w() = 0.0f;
    m.Rows[1].w() = 0.0f;
    m.Rows[2].w() = 0.0f;
    m.Rows[3].w() = 1.0f;
}

// Rotates about an axis before the matrix, which keeps its position.
static inline void preRotate(t4Matrix& m, const t4Vector& axis, float angle)
{
    t4Matrix old(m);
    t4Vector offset = getRow(old, 3);
    old.Rows[3] = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    setRotation(m, axis, angle);
    m.Rows[3] = offset;
    m *= old;
}

// Descriptive name.
static inline float clamp(float value, float min, float max)
{
    return value < min ? min : value > max ? max : value;
}

// Descriptive name: the angle at which two bones, their lengths given as parts of the distance, meet over that distance.
static inline float getBend(float first, float second)
{
    if (first + second <= 1.0f) {
        return 0.0f;
    }
    // How far the joint between them is from the straight line.
    float firstSquared = first * first;
    float secondSquared = second * second;
    float difference = firstSquared - secondSquared;
    float sum = firstSquared + secondSquared;
    float height = sum + sum - difference * difference - 1.0f;
    if (height < 0.0f) {
        return 0.0f;
    }
    height = EA::Math::fSqrt(height) * 0.5f;
    float firstSine = height / first;
    float secondSine = height / second;
    firstSine = clamp(firstSine, -0.99999f, 0.99999f);
    secondSine = clamp(secondSine, -0.99999f, 0.99999f);
    return EA::Math::fASin(firstSine) + EA::Math::fASin(secondSine);
}

// Descriptive name.
static inline float getX(const t3Vector& v)
{
    return v.Vector.X;
}

// Descriptive name: the vector without its w.
static inline const t3Vector& asT3(const t4Vector& v)
{
    return reinterpret_cast<const t3Vector&>(v);
}

// Bends a limb of two bones so that its end, last, reaches the target: the second bone turns about z, then the first one
// so that the end lies in the target's direction.
void cBoarderModelPart::solveTwoBoneIK(int first, int middle, int last, const t4Vector* target, t4Matrix* matrices)
{
    poseJoint(matrices[first], matrices[Joints[first].ParentJoint], Joints[first].StartPosition,
              Skeleton->JointAngles[first]);
    t4Vector origin = getRow(matrices[first], 3);
    t4Vector direction = *target - origin;
    float inverse = 1.0f / ~direction;
    direction *= inverse;
    float bend = getBend(getX(Joints[middle].StartPosition) * inverse, getX(Joints[last].StartPosition) * inverse);
    if (bend < 0.2f) { // the limb is never quite straight
        bend = 0.2f;
    }
    float sine;
    float cosine;
    fSinCos(bend, &sine, &cosine);
    // Where the end is with the second bone turned, relative to the first joint, then in the model.
    t4Vector reach(getX(Joints[middle].StartPosition) + cosine * getX(Joints[last].StartPosition),
                   sine * getX(Joints[last].StartPosition), 0.0f, 1.0f);
    t4Vector end = matrices[first] * reach;
    // Turns the first bone from where the end is now towards the target.
    t4Vector current = !(end - origin);
    t4Vector axis = direction % current;
    float length = ~axis;
    if (length > 0.001f) {
        axis /= length;
        float angle = EA::Math::fASin(length < 0.99999f ? length : 0.99999f);
        preRotate(matrices[first], t4Vector(asT3(axis), 0.0f), angle);
    }
    poseJoint(matrices[middle], matrices[first], Joints[middle].StartPosition, t3Vector(0.0f, 0.0f, -bend));
    matrices[last].Rows[3] = matrices[middle] * t4Vector(Joints[last].StartPosition, 1.0f);
}

// Poses every joint from its parent, which may be in another part.
void cBoarderModelPart::poseFromParts(cBoarderModelPart** parts)
{
    for (int i = 0; i < NumJoints; i++) {
        Matrices[i] = parts[Joints[i].ParentPartId]->Matrices[Joints[i].ParentJoint];
        t4Matrix local;
        setFrameMatrix(local, Skeleton->JointPositions[i], Skeleton->JointAngles[i]);
        Matrices[i] *= local;
    }
}

cBoarderModel::cBoarderModel() : NumSkeletons(0), Parts(), BoneMatrices(0), Loaded(0), Joints(0), HotSpots(0)
{
    reset();
}

cBoarderModel::~cBoarderModel()
{
    reset();
}

void cBoarderModel::reset()
{
    NumSkeletons = 0;
    Loaded = 0;
    delete[] Joints;
    delete[] HotSpots;
    Joints = 0;
    HotSpots = 0;
    for (int i = 0; i < kMaxParts; i++) {
        Parts[i] = 0;
        PartSkeletons[i] = -1;
    }
}

// ONLINE: setupParts for one model, with setScale's scaling (cBoarderModelPart::setScale) on copies of the joints.
void cBoarderModel::load(const tPartJoints* parts, int count, t4Matrix* matrices, float scale)
{
    reset();
    BoneMatrices = matrices;
    int numJoints = 0, numHotSpots = 0;
    for (int i = 0; i < count; i++) {
        numJoints += parts[i].NumJoints;
        numHotSpots += parts[i].NumHotSpots;
    }
    Joints = new tAnimJoint[numJoints];
    HotSpots = new tModelHotSpot[numHotSpots];
    int joint = 0, hotSpot = 0;
    for (int i = 0; i < count; i++) {
        const tPartJoints& from = parts[i];
        cBoarderModelPart& part = AllParts[NumSkeletons];
        cBoarderSkeleton& skeleton = Skeletons[NumSkeletons];
        part = cBoarderModelPart();
        part.Skeleton = &skeleton;
        part.Matrices = matrices + joint;
        part.Joints = Joints + joint;
        part.NumJoints = from.NumJoints;
        part.HotSpots = HotSpots + hotSpot;
        for (int j = 0; j < from.NumJoints; j++) {
            Joints[joint + j] = from.Joints[j];
            Joints[joint + j].StartPosition *= scale;
        }
        for (int j = 0; j < from.NumHotSpots; j++) {
            HotSpots[hotSpot + j] = from.HotSpots[j];
            HotSpots[hotSpot + j].Position *= scale;
        }
        skeleton.PartId = from.Id;
        skeleton.Scale = scale;
        skeleton.Joints = from.NumMorphs ? 0 : part.Joints;
        skeleton.NumJoints = from.NumMorphs ? from.NumMorphs : from.NumJoints;
        skeleton.FirstMaskBit = joint;
        Parts[from.Id] = &part;
        PartSkeletons[from.Id] = NumSkeletons;
        NumSkeletons++;
        joint += from.NumJoints;
        hotSpot += from.NumHotSpots;
    }
    Loaded = 1;
}

t4Vector cBoarderModel::transformHotSpot(int part, int index, t4Matrix* matrices)
{
    return Parts[part]->transformHotSpot(index, matrices);
}

void cBoarderModel::poseBoard(t4Matrix* matrix)
{
    Parts[kModelPart_Board]->poseChildren(-1, matrix);
}

void cBoarderModel::poseBody(t4Matrix* matrix)
{
    Parts[kModelPart_Body]->poseChildren(-1, matrix);
}

void cBoarderModel::poseBodyWithIK(t4Matrix* matrix, const t4Vector* foot1, const t4Vector* foot0)
{
    Parts[kModelPart_Body]->poseWithIK(matrix, foot1, foot0);
}

// Poses the parts behind the board, whose joints hang on other parts'.
void cBoarderModel::poseOtherParts()
{
    for (int i = kModelPart_Board + 1; i < kMaxParts; i++) {
        if (Parts[i]) {
            Parts[i]->poseFromParts(Parts);
        }
    }
}

} // namespace ssx::online::tricky::ride
