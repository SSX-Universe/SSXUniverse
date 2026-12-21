// Copied from SSX 3 (the decomp's src/object/conveyornode.cpp).
#include "common.h"
#include "outside.h"
#include "wscript/wscriptargs.h"
#include "object/conveyornode.h"
#include "render/graphicsman.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "world/chunkresolve.h"
#include "intersect/intersectinfo.h"
#include "eamath.h"

namespace ssx::online::ssx3::game {

cConveyorNode::cConveyorNode(const int id, tInstanceRecord* instance, tMakeConveyorData* data)
    : cInstanceNode(id, ATYPE_CONVEYOR, instance)
{
    Vel = data->Vel;
    UVScroll = t2Vector(data->UScroll, data->VScroll);
    UV.x = 0.0f;
    UV.y = 0.0f;
    for (int i = 0; i < 8; i++) {
        Rotate[i] = (&data->Rotate0)[i];
    }
    Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
}

// Adds the belt's motion at the hit to the hit information: a rotating mesh spins about the hit normal at Vel over
// the arm's length; a straight one moves at Vel across its y axis.
void cConveyorNode::updateIntersectInfo(tIntersectInfo& info)
{
    if (info.Mesh >= 0) {
        const t4Matrix* root = getRootTransform();
        tMeshHeirarchyRecord* meshes = ps2_ptr_cast<tMeshHeirarchyRecord*>(Instance->m_pModel->m_MeshHeirarchy);
        t4Matrix transform = *meshes[info.Mesh].m_MeshMatrix.m_pMatrix;
        for (int parent = meshes[info.Mesh].m_iParentID; parent != -1; parent = meshes[parent].m_iParentID) {
            transform = transform * *meshes[parent].m_MeshMatrix.m_pMatrix;
        }
        transform = transform * *root;
        if (Rotate[info.Mesh]) {
            t4Vector arm = info.Ipos - transform.getOffset();
            t4Vector angVel = info.Inorm * (Vel / ~arm);
            info.Ivel += arm % angVel;
            info.Iangvel += angVel;
        } else {
            t4Vector dir = !(transform * t4Vector::YAxis);
            info.Ivel += (dir % info.Inorm) * Vel;
        }
    }
}

// Scrolls the belt texture, keeping each coordinate within -1 to 1.
void cConveyorNode::update()
{
    UV += UVScroll * tickStep(1.0f);
    if (UV.x > 1.0f) {
        UV.x -= 1.0f;
    } else if (UV.x < -1.0f) {
        UV.x += 1.0f;
    }
    if (UV.y > 1.0f) {
        UV.y -= 1.0f;
    } else if (UV.y < -1.0f) {
        UV.y += 1.0f;
    }
}

// Draws the belt with its texture offset by the scroll, unless its box is off screen.
void cConveyorNode::render()
{
    if (!cWorld::getTheWorld()->isValid(Instance)) {
        return;
    }
    cGraphicsMan* graphics = GrMan;
    if (graphics->ClipBoundBox(t4Vector(Instance->m_fvMin, 1.0f), t4Vector(Instance->m_fvMax, 1.0f),
                               graphics->GetNetMatrix()) == 1) {
        return;
    }
    t4Matrix textureMat;
    textureMat.setIdentity();
    textureMat.Matrix.M[3][0] = UV.x;
    textureMat.Matrix.M[3][1] = UV.y;
    graphics->RenderModel(Instance, 0, &textureMat, 2);
}

} // namespace ssx::online::ssx3::game
