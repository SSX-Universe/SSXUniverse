// Copied from SSX (2000)'s decomp (object/splinepathnode.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "object/splinepathnode.h"
#include "object/animobject.h"
#include "ps2/tick.h"

#include <cmath>

namespace ssx::online::ssx1::game {
bool cSplinePathNode::canMake(const tSplinePathData* data)
{
    enum { kMostPoses = 1024 };
    if (data->NumPoses < 1 || data->NumPoses > kMostPoses || !std::isfinite(data->Speed) || !std::isfinite(data->HeadingOffset)) {
        return false;
    }
    cSplineCursor path;
    return path.init(data->Path.Index) && path.getLength() > 1.0f && path.getLength() < 1e8f;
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
    Path.init(data->Path.Index);
    IsDone = 0;
    Speed = data->Speed * 100.0f / 60.0f;
    Spacing = Path.getLength() / NumPoses;
    Distance = 0.0f;
    for (int i = 0; i < NumPoses; i++) {
        Poses[i].Position = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
        Poses[i].Rotation = t3Vector(0.0f, 0.0f, 0.0f);
    }
    if (NumPoses == 1 && activeNode(Instance) && (Instance->m_iFlags & INST_SOLID)) {
        activeNode(Instance)->makeBounds();
    }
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
    t4Vector direction(0.0f, 0.0f, 0.0f, 0.0f);
    updatePoses(&direction); // ONLINE: the game does it when it draws one that isn't solid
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
    } else if (EndMode == kSplinePathEnd_Stop) {
        updateSpeed(&direction); // it keeps ahead of the leading player
    }
    if (NumPoses == 1 && activeNode(Instance) && (Instance->m_iFlags & INST_SOLID)) {
        activeNode(Instance)->setPosition(Poses[0].Position, Poses[0].Rotation);
    }
    if (!activeNode(Instance)) {
        delete this;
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

void cSplinePathNode::pose(std::vector<t4Matrix>* meshes) const
{
    const size_t count = static_cast<size_t>(getModel(Instance)->NumMeshes);
    meshes->resize(count * static_cast<size_t>(NumPoses));
    for (int i = 0; i < NumPoses; i++) {
        t4Matrix transform;
        placeUpright(Poses[i].Position, Poses[i].Rotation, &transform);
        t4Matrix* own = meshes->data() + count * static_cast<size_t>(i);
        cControllerNode* node = activeNode(Instance);
        if (node && node->isAnimObject()) {
            static_cast<cAnimObjectNode*>(node)->drawInstance(&transform, own);
        } else {
            stillPose(Instance, transform, own);
        }
    }
}

} // namespace ssx::online::ssx1::game
