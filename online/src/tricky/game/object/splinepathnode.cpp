// Copied from SSX Tricky's decomp (object/splinepathnode.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "object/splinepathnode.h"
#include "object/animobject.h"
#include "ps2/tick.h"

namespace ssx::online::tricky::game {
bool cSplinePathNode::canMake(const tSplinePathData* data)
{
    enum { kMostPoses = 1024 };
    const cCourseRefMan& man = gCourseData.Resolver.RefMan;
    if (data->Path < 0 || data->Path >= man.Header->NumSplines || data->NumPoses < 1 || data->NumPoses > kMostPoses) {
        return false;
    }
    const tSplineRecord& spline = man.Header->Splines[data->Path];
    if (!spline.mpStartSegment || spline.mpStartSegment->mpSpline != &spline) {
        return false;
    }
    cSplineCursor path;
    path.init(data->Path);
    return path.getLength() > 1.0f && path.getLength() < 1e8f;
}

cSplinePathNode::cSplinePathNode(int bucket, tInstanceRecord* inst, const tSplinePathData* data)
    : cBxSortObjNode(bucket, ATYPE_SPLINEPATH)
{
    Instance = inst;
    NumPoses = data->NumPoses;
    EndMode = data->EndMode;
    TurnMode = data->TurnMode;
    HeadingOffset = data->HeadingOffset;
    Poses.resize(NumPoses);
    Path.init(data->Path);
    IsDone = 0;
    Speed = data->Speed * 100.0f / 60.0f;
    Spacing = Path.getLength() / NumPoses;
    Distance = 0.0f;
    for (int i = 0; i < NumPoses; i++) {
        Poses[i].Position = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
        Poses[i].Rotation = t3Vector(0.0f, 0.0f, 0.0f);
    }
    // Copies can't be hit, only a single object can.
    // ONLINE: an animated one is hit by its own shapes, which go where it is, not by a cube around it (makeBounds).
    Instance->m_iFlags &= ~(INST_DRAWN_BY_COURSE | INST_DRAWN_BY_NODE);
}

cSplinePathNode::~cSplinePathNode()
{
}

void cSplinePathNode::update()
{
    if (IsDone) {
        return;
    }
    if (!activeNode(Instance) || (Instance->m_iFlags & INST_STOPPED)) {
        delete this;
        return;
    }
    t4Vector direction(0.0f, 0.0f, 0.0f, 0.0f);
    updatePoses(&direction);
    Distance += tickStep(Speed);
    if (Distance < 0.0f) {
        Distance = 0.0f;
        if (EndMode == kSplinePathEnd_TurnBack) {
            Speed = -Speed;
        }
    }
    if (Distance >= Path.getLength()) {
        if (EndMode == kSplinePathEnd_Done) {
            IsDone = 1;
        } else if (EndMode == kSplinePathEnd_Stop) {
            Speed = 0.0f;
        } else if (EndMode == kSplinePathEnd_TurnBack) {
            Speed = -Speed;
        } else {
            Distance -= Path.getLength();
        }
    } else if ((Instance->m_iFlags & INST_SOLID) && EndMode == kSplinePathEnd_Stop) {
        updateSpeed(&direction); // it keeps ahead of the leading player
    }
}

void cSplinePathNode::updatePoses(t4Vector* direction)
{
    float distance = Distance;

    for (int i = 0; i < NumPoses; i++) {
        updatePose(i, direction, distance);
        distance += Spacing;
        if (distance >= Path.getLength()) {
            distance -= Path.getLength();
        }
    }
}

void cSplinePathNode::updatePose(int index, t4Vector* direction, float distance)
{
    float pitch = 0.0f;
    float roll = 0.0f; // always 0: a node on a path never leans

    Path.getPos(&Poses[index].Position, direction, distance);
    float heading = HeadingOffset + EA::Math::kPi / 2.0f;
    if (EndMode == kSplinePathEnd_TurnBack && Speed < 0.0f) {
        heading += EA::Math::kPi;
    }
    if (TurnMode != kSplinePathTurn_Pitch && TurnMode != kSplinePathTurn_None) {
        heading -= EA::Math::fATan2(direction->Vector.Y, direction->Vector.X);
    }
    if (TurnMode != kSplinePathTurn_Heading && TurnMode != kSplinePathTurn_None) {
        if (Speed < 0.0f) {
            pitch = roll + direction->Vector.Z;
        } else {
            pitch = roll - direction->Vector.Z;
        }
    }
    Poses[index].Rotation = t3Vector(pitch, roll, heading);
}

void cSplinePathNode::updateSpeed(t4Vector* direction)
{
    // ONLINE: the player who is furthest along this way, rather than the first in the ranking.
    const cBoarder* leader = 0;
    for (const cBoarder& rider : cCoursePlay::Playing->Riders) {
        if (rider.IsKnown && !rider.IsComputer && (!leader || rider.Position * *direction > leader->Position * *direction)) {
            leader = &rider;
        }
    }
    if (!leader) {
        return;
    }
    float distance = Poses[0].Position * *direction;
    float target = leader->Position * *direction + 6000.0f; // 60 m on
    Speed = (distance - target) / -10.0f;
}

// Descriptive name: turns a matrix by an angle about an axis.
static inline void rotateMatrix(t4Matrix& matrix, const t4Vector& axis, float angle)
{
    t4Matrix rotation;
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
    rotation.Rows[0].Vector.X = tx * axis.Vector.X + c;
    rotation.Rows[1].Vector.X = tx * axis.Vector.Y + sz;
    rotation.Rows[2].Vector.X = tx * axis.Vector.Z - sy;
    rotation.Rows[3].Vector.X = 0.0f;
    rotation.Rows[0].Vector.Y = ty * axis.Vector.X - sz;
    rotation.Rows[1].Vector.Y = ty * axis.Vector.Y + c;
    rotation.Rows[2].Vector.Y = ty * axis.Vector.Z + sx;
    rotation.Rows[3].Vector.Y = 0.0f;
    rotation.Rows[0].Vector.Z = tz * axis.Vector.X + sy;
    rotation.Rows[1].Vector.Z = tz * axis.Vector.Y - sx;
    rotation.Rows[2].Vector.Z = tz * axis.Vector.Z + c;
    rotation.Rows[3].Vector.Z = 0.0f;
    rotation.Rows[0].Vector.W = 0.0f;
    rotation.Rows[1].Vector.W = 0.0f;
    rotation.Rows[2].Vector.W = 0.0f;
    rotation.Rows[3].Vector.W = 1.0f;
    matrix *= rotation;
}

void cSplinePathNode::pose(std::vector<t4Matrix>* meshes) const
{
    const size_t count = static_cast<size_t>(Instance->m_Model->m_iNumMeshes);
    meshes->resize(count * static_cast<size_t>(NumPoses));
    for (int i = 0; i < NumPoses; i++) {
        t4Matrix transform = t4Matrix::Identity;
        rotateMatrix(transform, t4Vector(0.0f, 0.0f, 1.0f, 0.0f), Poses[i].Rotation.Vector.Z);
        rotateMatrix(transform, t4Vector(0.0f, 1.0f, 0.0f, 0.0f), Poses[i].Rotation.Vector.Y);
        rotateMatrix(transform, t4Vector(1.0f, 0.0f, 0.0f, 0.0f), Poses[i].Rotation.Vector.X);
        transform.Rows[3] = Poses[i].Position;
        t4Matrix* own = meshes->data() + count * static_cast<size_t>(i);
        cControllerNode* node = activeNode(Instance);
        if (node && node->isAnimObject()) {
            static_cast<cAnimObjectNode*>(node)->drawInstance(&transform, own);
        } else {
            stillPose(Instance, transform, own);
        }
    }
}

} // namespace ssx::online::tricky::game
