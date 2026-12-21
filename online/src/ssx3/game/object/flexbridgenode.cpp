// Copied from SSX 3 (the decomp's src/object/flexbridgenode.cpp).
#include "common.h"
#include "object/flexbridgenode.h"
#include "object/flagnode.h"
#include "intersect/intersectinfo.h"
#include "intersect/worldinttypes.h"
#include "world/chunkresolve.h"
#include "intersect/bxnash.h"
#include "outside.h"
#include "render/graphicsman.h"
#include "util/objectinterface.h"
#include "argb.h"
#include "eamath.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

// Sizes the spring strip from the first edge of the instance's first quad, builds the grid and lays the
// spring nodes along it.
cFlexBridgeNode::cFlexBridgeNode(const int id, tInstanceRecord* instance, tMakeFlexBridgeData* data)
    : cInstanceNode(id, ATYPE_FLEXBRIDGE, instance)
{
    TextureId = 12;
    RailHeight = 100.0f;
    t3Vector verts[4];
    t2Vector uvs[4];
    tARGB colours[4];
    GrMan->GetMeshQuad(Instance, 0, verts, uvs, colours);
    t3Vector edge = verts[1] - verts[0];
    Mesh.setupSpring(data, ~edge);
    setupGrid();
    initSpringNodes();
    updateGrid();
    Instance->m_iFlags = (Instance->m_iFlags & ~2u) | 4;
    Instance->m_iFlags = (Instance->m_iFlags & ~0x20u) | 0x40;
}

// Frees the grid and puts the instance back in the collision tree at its own bounds.
cFlexBridgeNode::~cFlexBridgeNode()
{
    delete[] Faces;
    delete[] FaceNorms;
    delete[] Verts;
    GrMan->DeleteGridMesh(GridMesh);
    tBoundBox oldBox = BoundBox;
    tInstanceRecord* instance = Instance;
    BoundBox.MinPoint = t4Vector(instance->m_fvMin, 1.0f);
    BoundBox.MaxPoint = t4Vector(instance->m_fvMax, 1.0f);
    nash::Node* node = reinterpret_cast<nash::Node*>(instance); // starts with the node's links
    cObjectInterface::getNash()->movenode(nash::instance, node, BoundBox, oldBox);
}

// Builds a two-row grid across the instance's first quad: each row runs from one corner to the next, with
// the UVs and colours spread the same way, then pads the bounds and lists two triangles per grid cell.
// 99.74%: four spill slots are rotated (see docs/problematic_functions.md).
void cFlexBridgeNode::setupGrid()
{
    cGraphicsMan* graphicsMan = GrMan;
    int width = Mesh.Width;
    int numFaces = (width - 1) * 2;
    int numVerts = width * 2;
    GridMesh = graphicsMan->CreateGridMesh(width, 2, 0x20000000);
    Verts = new t4Vector[numVerts];
    FaceNorms = new t4Vector[numVerts];
    Faces = new unsigned char[numFaces * 3];
    t3Vector verts[4];
    t2Vector uvs[4];
    tARGB colours[4];
    t2Vector* gridUVs = new t2Vector[numVerts];
    tARGB* gridColours = new tARGB[numVerts];
    graphicsMan->GetMeshQuad(Instance, 0, verts, uvs, colours);
    for (int i = 0; i < width; i++) {
        float f = static_cast<float>(i);
        float step = 1.0f / static_cast<float>(width - 1);
        Verts[i] = t4Vector(verts[0] + (verts[1] - verts[0]) * f * step, 1.0f);
        Verts[width + i] = t4Vector(verts[2] + (verts[3] - verts[2]) * f * step, 1.0f);
        gridUVs[i] = uvs[0] + (uvs[1] - uvs[0]) * f * step;
        gridUVs[width + i] = uvs[2] + (uvs[3] - uvs[2]) * f * step;
        gridColours[i].A = 1.0f;
        gridColours[i].R = colours[0].R + (colours[1].R - colours[0].R) * f * step;
        gridColours[i].G = colours[0].G + (colours[1].G - colours[0].G) * f * step;
        gridColours[i].B = colours[0].B + (colours[1].B - colours[0].B) * f * step;
        gridColours[width + i].A = 1.0f;
        gridColours[width + i].R = colours[2].R + (colours[3].R - colours[2].R) * f * step;
        gridColours[width + i].G = colours[2].G + (colours[3].G - colours[2].G) * f * step;
        gridColours[width + i].B = colours[2].B + (colours[3].B - colours[2].B) * f * step;
    }
    GridMesh->Update(verts, gridColours, gridUVs);
    delete[] gridUVs;
    delete[] gridColours;
    tInstanceRecord* instance = Instance;
    BoundBox.MinPoint = t4Vector(instance->m_fvMin, 1.0f);
    BoundBox.MaxPoint = t4Vector(instance->m_fvMax, 1.0f);
    tBoundBox oldBox = BoundBox;
    t4Vector pad(100.0f, 100.0f, 100.0f, 0.0f);
    BoundBox.MinPoint -= pad;
    BoundBox.MaxPoint += pad;
    nash::Node* node = reinterpret_cast<nash::Node*>(Instance); // starts with the node's links
    cObjectInterface::getNash()->movenode(nash::instance, node, BoundBox, oldBox);
    int vert = 0;
    int index = 0;
    for (int face = 0; face < numFaces - 1; face += 2) {
        Faces[index + 0] = vert;
        Faces[index + 1] = vert + width;
        Faces[index + 2] = vert + 1;
        Faces[index + 3] = vert + width;
        Faces[index + 4] = vert + width + 1;
        Faces[index + 5] = vert + 1;
        index += 6;
        vert++;
    }
}

// Starts each spring node halfway between the matching vertices of the first two grid rows, then records
// the two bottom corners relative to the first node.
void cFlexBridgeNode::initSpringNodes()
{
    int width = Mesh.Width;
    tSpringNode* node = Mesh.Nodes;
    for (int i = 0; i < Mesh.Width; i++) {
        node->P = Verts[i] + (Verts[width + i] - Verts[i]) * 0.5f;
        node++;
    }
    node = Mesh.Nodes;
    BottomRightOffset = Verts[0] - node->P;
    BottomLeftOffset = Verts[width] - node->P;
}

// Pushes the spring node under the hit face (one node per two faces): the force, in the bridge's own space,
// moves it, and the force along the face normal twists it by the hit's distance across the bridge.
void cFlexBridgeNode::applyForce(const tIntersectInfo& info, const t4Vector& force)
{
    if (info.Face >= 0) {
        const t4Matrix& xform = *getRootTransform();
        t4Vector relPos = info.Ipos - xform.getOffset();
        t4Vector across = xform * !BottomRightOffset;
        t4Vector normal = xform * FaceNorms[info.Face];
        float offset = relPos * across;
        int index = info.Face / 2;
        // The node addresses are added up as integers to steer codegen (index first, then the array; one for each
        // statement): plain indexing computes the address once. To clean up later.
        tSpringNode* nodes = Mesh.Nodes;
        (*ps2_ptr_cast<tSpringNode*>(index * sizeof(tSpringNode) + ps2_ptr_cast<int>(nodes))).F += Mesh.ForceScale * xform.invMult(force);
        (*ps2_ptr_cast<tSpringNode*>(index * sizeof(tSpringNode) + ps2_ptr_cast<int>(nodes))).T += Mesh.TorqueScale * (normal * force) * offset;
    }
}

// Adds the motion of the bridge at the point that was hit: each spring node (one per two faces) turns about
// the bridge's x axis.
void cFlexBridgeNode::updateIntersectInfo(tIntersectInfo& info)
{
    if (info.Face >= 0) {
        int index = info.Face / 2;
        const tSpringNode* nodes = Mesh.Nodes;
        const t4Matrix& xform = *getRootTransform();
        // The address is added up as an integer to steer codegen (index first, then the array); nodes[index]
        // keeps the result in the other register. To clean up later.
        const tSpringNode& node =
            *ps2_ptr_cast<const tSpringNode*>(index * sizeof(tSpringNode) + ps2_ptr_cast<int>(nodes));
        t4Vector angVel = xform * (t4Vector::XAxis * node.W);
        t4Vector arm = info.Ipos - xform * node.P;
        t4Vector velocity = xform * node.V + arm % angVel;
        info.Ivel += velocity;
        info.Iangvel += angVel;
    }
}

// Tests the grid as a collision mesh in the bridge's own space, then moves the hits back into the world.
int cFlexBridgeNode::intersect(cWorldIntersectType& type, tIntersectInfo* info, int max, int flags)
{
    if (!(flags & 2)) {
        return 0;
    }
    tPolyModelMesh mesh;
    int width = Mesh.Width;
    mesh.NumFaces = (width - 1) * 2;
    mesh.NumVertices = width * 2;
    mesh.Face = Faces;
    mesh.Vertex = Verts;
    mesh.Normal = FaceNorms;
    const t4Matrix* xform = getRootTransform();
    t4Matrix inverse(*xform);
    inverse.transposeInverse();
    type.Transform(inverse, 1.0f / Instance->m_fScale);
    int numHits = type.IsMeshInt(&mesh, true, info, max);
    type.UnTransform();
    for (int i = 0; i < numHits; i++) {
        info[i].Init();
        float scale = Instance->m_fScale;
        info[i].Ipos = *xform * info[i].Ipos.scale(t4Vector(scale, scale, scale, 1.0f));
        info[i].Inorm = *xform * info[i].Inorm;
        info[i].HitType = kHITTYPE_MODEL;
        info[i].Inst = Instance;
        info[i].Mesh = Instance->m_pModel->m_iNumMeshes - 1;
        info[i].SphTree = 0;
        info[i].Ivel = t4Vector::Zero;
        info[i].Iangvel = t4Vector::Zero;
        info[i].Stype = Instance->m_pCollideRecord->meshCollide(info[i].Mesh).SurfaceType;
    }
    return numHits;
}

void cFlexBridgeNode::update()
{
    Mesh.update();
    updateGrid();
}

// t4vect::x(), y() and z() in the PSP build: value-returning element accessors.
static inline float vecX(const t4Vector& v) { return v.x; }
static inline float vecY(const t4Vector& v) { return v.y; }
static inline float vecZ(const t4Vector& v) { return v.z; }

// Turns each grid row about its spring node by the node's angle, recomputes the two face normals of each grid
// cell, refits the bounds to the moved vertices and hands them to the grid mesh.
void cFlexBridgeNode::updateGrid()
{
    int width = Mesh.Width;
    t4Vector rightUp = t4Vector::ZAxis * ~BottomRightOffset;
    t4Vector leftUp = t4Vector::ZAxis * ~BottomLeftOffset;
    int numVerts = width * 2;
    int numFaces = (width - 1) * 2;
    tSpringNode* node = Mesh.Nodes;
    for (int i = 0; i < width; i++) {
        float sine, cosine;
        EA::Math::fSinCos(node->O, sine, cosine);
        Verts[i] = node->P + cosine * BottomRightOffset + sine * rightUp;
        Verts[width + i] = node->P + cosine * BottomLeftOffset - sine * leftUp;
        node++;
    }
    for (int face = 0, row = 0; face < numFaces; face += 2, row++) {
        FaceNorms[face] = !((Verts[width + row + 1] - Verts[row]) % (Verts[width + row] - Verts[row]));
        FaceNorms[face + 1] = !((Verts[row + 1] - Verts[row]) % (Verts[width + row + 1] - Verts[row]));
    }
    t3Vector gridVerts[32];
    float minX = 1e10f, minY = 1e10f, minZ = 1e10f;
    float maxX = -1e10f, maxY = -1e10f, maxZ = -1e10f;
    const t4Matrix& xform = *getRootTransform();
    for (int i = 0; i < numVerts; i++) {
        gridVerts[i] = Verts[i];
        t4Vector pos = xform * Verts[i];
        minX = vecX(pos) < minX ? vecX(pos) : minX;
        maxX = maxX < vecX(pos) ? vecX(pos) : maxX;
        minY = vecY(pos) < minY ? vecY(pos) : minY;
        maxY = maxY < vecY(pos) ? vecY(pos) : maxY;
        minZ = vecZ(pos) < minZ ? vecZ(pos) : minZ;
        maxZ = maxZ < vecZ(pos) ? vecZ(pos) : maxZ;
    }
    tBoundBox oldBox = BoundBox;
    BoundBox.MinPoint = t4Vector(minX, minY, minZ, 1.0f);
    BoundBox.MaxPoint = t4Vector(maxX, maxY, maxZ, 1.0f);
    nash::Node* instance = reinterpret_cast<nash::Node*>(Instance); // starts with the node's links
    cObjectInterface::getNash()->movenode(nash::instance, instance, BoundBox, oldBox);
    GridMesh->Update(gridVerts);
}

// Draws the bridge's grid mesh, or the instance's own model without one, unless its box is off screen.
void cFlexBridgeNode::render()
{
    if (!cWorld::getTheWorld()->isValid(Instance)) {
        return;
    }
    cGraphicsMan* graphics = GrMan;
    if (graphics->ClipBoundBox(BoundBox.MinPoint, BoundBox.MaxPoint, graphics->GetNetMatrix()) == 1) {
        return;
    }
    const t4Matrix* transform = getRootTransform();
    graphics->PushDrawState();
    graphics->SetBlendMode(5);
    if (GridMesh != 0) {
        GridMesh->Render(transform, ps2_ptr_cast<const tMaterialBlockRecord*>(Instance->m_MaterialBlock), 0);
    } else {
        graphics->RenderModel(Instance, 0, 0, 0);
    }
    graphics->PopDrawState();
}

} // namespace ssx::online::ssx3::game
