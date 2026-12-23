// Copied from SSX 3 (the decomp's src/main/gamerender.cpp).
#include <new>
#include "common.h"
#include "main/frustum.h"
#include "eamath.h"
#include "ai/riderhandler.h"
#include "visualfx/boardtrailfx.h"
#include "outside.h"
#include "intersect/nash.h"
#include "main/occlude.h"
#include "render/ps2graphicsman.h"
#include "object/flexrailnode.h"
#include "object/instancenode.h"
#include "world/worldcache.h"
#include "vu0micro.h"
#include "world/chunkresolve.h"
#include "visualfx/fogparticleman.h"
#include "visualfx/lensfx.h"
#include "visualfx/visualeffectsman.h"
#include "render/graphicsman.h"
#include "intersect/bxnash.h"
#include "render/rendertoggles.h"
#include "bx/math3d.h"
#include "object/skybox.h"
#include "object/crowdman3d.h"
#include "object/particlenode.h"
#include "main/crowdman2d.h"
#include "wscript/wscriptman.h"
#include "render/bezierman.h"
#include "render/depthfog.h"
#include "object/objnode.h"

namespace ssx::online::ssx3::game {

// Sets VU0 up for the frustum tests with the clip and guard band matrices (unnamed).
void loadClipMatrices(const t4Matrix& clipmatrix, const t4Matrix& guardbandmat);
// Empty on the PS2; called with the camera box (unnamed).
void func_00229F80(const tBoundBox& box);

// The corners of a nash cell's box in cell units, grown by 0.2 of a cell on each side: two vectors for
// vu0Micro570Cell, kept as plain floats so the table can be initialised (t4Vector has constructors).
float kFrustumCellBounds[2][4] = {
    { -0.2f, -0.2f, -0.2f, -0.2f },
    { 1.2f, 1.2f, 1.2f, 1.2f },
};

// Hands the clip and guard band matrices to the frustum tests. On the PS2 this copied them to VU0 data memory
// (from quadword 0x40 on) for the VU0 micro programs; the port's versions (vu0micro.h) read them in place.
void loadClipMatrices(const t4Matrix& clipmatrix, const t4Matrix& guardbandmat)
{
    gVu0Cull.clip = &clipmatrix;
    gVu0Cull.guardband = &guardbandmat;
}

void func_00229F80(const tBoundBox& box) {}

// Hands a vis curtain's planes to the occlusion tests. On the PS2 this copied them to VU0 data memory (five quadwords
// per slot from 0x50 on) for the VU0 micro programs; the port's versions (vu0micro.h) read them in place: the four
// edge planes (the matrix) follow the curtain's own in its record.
void loadOcclusionSlot(int slot, const t4Vector& vector, const t4Matrix& matrix)
{
    (void)matrix;
    if (slot >= 0 && slot < 2) {
        gVu0Cull.curtains[slot] = &vector;
    }
}

// Whether the instance can be drawn: both low flag bits set and its section and hull page loaded (PSP name).
inline bool FrustumIntersector::instancetest(tInstanceRecord* instance)
{
    if ((instance->m_iFlags & 3) != 3) {
        return false;
    }
    return world->isValid(instance);
}

// Starts the frustum test of an instance and sorts the previous one by the code its test left behind: the
// VU0 micro program runs while the next record is fetched. Called with no record to sort the last one.
void FrustumIntersector::crossinginstance(tInstanceRecord* instance, unsigned int visMask)
{
    int code;
    if (instance) {
        if (!instancetest(instance)) {
            return;
        }
        t4Vector min(instance->m_fvMin, 1.0f);
        t4Vector max(instance->m_fvMax, 1.0f);
        code = vu0MicroDB8Result();
        vu0MicroDB8(min, max, instance->m_fvBSphere, visMask);
    } else {
        code = vu0MicroDB8Result();
    }
    switch (code) {
    case 0:
    case 3:
        if (lastinstance) {
            frustumPush(instancesinside, numinstancesinside, lastinstance);
        }
        break;
    case 4:
        if (lastinstance) {
            frustumPush(instancescrossing, numinstancescrossing, lastinstance);
        }
        break;
    case 1:
    case 2:
        break;
    }
    lastinstance = instance;
}

// Starts the frustum test of a patch and sorts the previous one by the code its test left behind: the
// VU0 micro program runs while the next record is fetched. Called with no record to sort the last one.
void FrustumIntersector::crossingpatch(tPatchRecord* patch, unsigned int visMask)
{
    int code;
    if (patch) {
        if (!world->isValid(patch)) {
            return;
        }
        t4Vector min(patch->m_fvMin, 1.0f);
        t4Vector max(patch->m_fvMax, 1.0f);
        code = vu0MicroDB8Result();
        vu0MicroDB8(min, max, patch->m_fvBSphere, visMask);
    } else {
        code = vu0MicroDB8Result();
    }
    switch (code) {
    case 0:
    case 3:
        if (lastpatch) {
            frustumPush(patchesinside, numpatchesinside, lastpatch);
        }
        break;
    case 4:
        if (lastpatch) {
            frustumPush(patchescrossing, numpatchescrossing, lastpatch);
        }
        break;
    case 1:
    case 2:
        break;
    }
    lastpatch = patch;
}

// Starts the frustum test of a fog volume and sorts the previous one by the code its test left behind: the
// VU0 micro program runs while the next record is fetched. Called with no record to sort the last one.
void FrustumIntersector::crossingfogvolume(tParticleInstanceRecord* volume, unsigned int visMask)
{
    int code;
    if (volume) {
        t4Vector min(volume->m_fvMin, 1.0f);
        t4Vector max(volume->m_fvMax, 1.0f);
        code = vu0MicroDB8Result();
        vu0MicroDB8(min, max, *reinterpret_cast<const t4Vector*>(volume->m_fvBSphere), visMask);
    } else {
        code = vu0MicroDB8Result();
    }
    switch (code) {
    case 0:
    case 3:
        if (lastfogvolume) {
            frustumPush(fogvolumesinside, numfogvolumesinside, lastfogvolume);
        }
        break;
    case 4:
        if (lastfogvolume) {
            frustumPush(fogvolumescrossing, numfogvolumescrossing, lastfogvolume);
        }
        break;
    case 1:
    case 2:
        break;
    }
    lastfogvolume = volume;
}

// Tests every instance in the crossing cells, then flushes the last one (crossinginstance with no instance).
void FrustumIntersector::AddAllInstancesCrossing(CellClipT* cells, int count)
{
    for (; count > 0; count--, cells++) {
        for (nash::Node* node = cells->pCell->nodesinside[0].head; node; node = node->next) {
            crossinginstance(reinterpret_cast<tInstanceRecord*>(node), cells->uVisMask);
        }
    }
    if (lastinstance) {
        crossinginstance(0, 0);
    }
}

// Tests every patch in the crossing cells, then flushes the last one (crossingpatch with no patch).
void FrustumIntersector::AddAllPatchesCrossing(CellClipT* cells, int count)
{
    for (; count > 0; count--, cells++) {
        for (nash::Node* node = cells->pCell->nodesinside[1].head; node; node = node->next) {
            crossingpatch(reinterpret_cast<tPatchRecord*>(node), cells->uVisMask);
        }
    }
    if (lastpatch) {
        crossingpatch(0, 0);
    }
}

// Tests every fog volume and light halo in the crossing cells, then flushes the last fog volume (crossingfogvolume
// with no volume).
void FrustumIntersector::AddAllTypedCrossing(CellClipT* cells, int count)
{
    for (; count > 0; count--, cells++) {
        for (nash::Node* node = cells->pCell->nodesinside[2].head; node; node = node->next) {
            cTypedSpaceNode* typed = static_cast<cTypedSpaceNode*>(node);
            if (typed->type == kSNT_FogVol) {
                crossingfogvolume(reinterpret_cast<tParticleInstanceRecord*>(typed), cells->uVisMask);
            } else if (typed->type == kSNT_Halo) {
                crossinglighthalo(reinterpret_cast<tHaloRecord*>(typed));
            }
        }
    }
    if (lastfogvolume) {
        crossingfogvolume(0, 0);
    }
}

// Adds a drawable instance to the inside list unless its bounding sphere falls outside one of the planes in
// visMask (PSP: cOcclusionMan::isSphereOccluded; VU0 micro subroutine 0xEF0 on the PS2).
inline void FrustumIntersector::insideinstance(tInstanceRecord* instance, unsigned int visMask)
{
    if (!instancetest(instance)) {
        return;
    }
    if (visMask != 0 && vu0MicroEF0(instance->m_fvBSphere, visMask) == 2) {
        return;
    }
    frustumPush(instancesinside, numinstancesinside, instance);
}

// Adds every drawable instance in the inside cells.
void FrustumIntersector::AddAllInstancesInside(CellClipT* cells, int count)
{
    for (; count > 0; count--, cells++) {
        for (nash::Node* node = cells->pCell->nodesinside[0].head; node; node = node->next) {
            insideinstance(reinterpret_cast<tInstanceRecord*>(node), cells->uVisMask);
        }
    }
}

// Adds a loaded patch to the inside list unless its bounding sphere (PSP m_fvBSphere, at 0x140) falls outside one
// of the planes in visMask (PSP: cOcclusionMan::isSphereOccluded; VU0 micro subroutine 0xEF0 on the PS2).
inline void FrustumIntersector::insidepatch(tPatchRecord* patch, unsigned int visMask)
{
    if (!world->isValid(patch)) {
        return;
    }
    if (visMask != 0 && vu0MicroEF0(patch->m_fvBSphere, visMask) == 2) {
        return;
    }
    frustumPush(patchesinside, numpatchesinside, patch);
}

// Adds every loaded patch in the inside cells.
void FrustumIntersector::AddAllPatchesInside(CellClipT* cells, int count)
{
    for (; count > 0; count--, cells++) {
        for (nash::Node* node = cells->pCell->nodesinside[1].head; node; node = node->next) {
            insidepatch(reinterpret_cast<tPatchRecord*>(node), cells->uVisMask);
        }
    }
}

// Adds a fog volume to the inside list unless its bounding sphere (PSP m_fvBSphere, at 0x50) falls outside one of
// the planes in visMask (PSP: cOcclusionMan::isSphereOccluded; VU0 micro subroutine 0xEF0 on the PS2).
inline void FrustumIntersector::insidefogvolume(tParticleInstanceRecord* volume, unsigned int visMask)
{
    if (visMask != 0 && vu0MicroEF0(*reinterpret_cast<const t4Vector*>(volume->m_fvBSphere), visMask) == 2) {
        return;
    }
    frustumPush(fogvolumesinside, numfogvolumesinside, volume);
}

// Adds every fog volume and light halo in the inside cells.
void FrustumIntersector::AddAllTypedInside(CellClipT* cells, int count)
{
    for (; count > 0; count--, cells++) {
        for (nash::Node* node = cells->pCell->nodesinside[2].head; node; node = node->next) {
            cTypedSpaceNode* typed = static_cast<cTypedSpaceNode*>(node);
            if (typed->type == kSNT_FogVol) {
                insidefogvolume(reinterpret_cast<tParticleInstanceRecord*>(typed), cells->uVisMask);
            } else if (typed->type == kSNT_Halo) {
                insidelighthalo(reinterpret_cast<tHaloRecord*>(typed));
            }
        }
    }
}

// A cell's bounding sphere: its middle, with a radius of 0.7 * sqrt(3) cell sizes.
static inline void cellSphere(t4Vector& sphere, const nash::CellKey& key)
{
    t4Vector s;
    float size = ipow2f(key.level);
    s.w = size * 1.2124355f;
    s.x = (key.x + 0.5f) * size;
    s.y = (key.y + 0.5f) * size;
    s.z = (key.z + 0.5f) * size;
    sphere = s;
}

// The box clip code from the codes vu0Micro570Cell left: 1 outside, 2 crossing, 0 inside.
static inline void clipResult(int& clip)
{
    int vi1;
    int vi2;
    vu0Micro570Result(vi1, vi2);
    if (vi2 != 0) {
        clip = 1;
    } else if (vi1 != 0) {
        clip = 2;
    } else {
        clip = 0;
    }
}

// Sorts a cell's sphere against the curtains in mask: 0 when a curtain hides it, 2 when it crosses one, else 1.
// Curtains the sphere is wholly clear of are dropped from mask.
static inline int curtainTest(cOcclusionMan& om, unsigned int& mask, const t4Vector& sphere)
{
    int result = 1;
    for (int i = 0; i < om.m_iNumActive; i++) {
        unsigned int bit = 1 << i;
        if (mask & bit) {
            int code = vu0Micro948(om.m_InView[i].pVis->Unknown50, sphere);
            if (code == 0) {
                return 0;
            }
            if (code == 2) {
                result = 2;
            } else {
                mask &= ~bit;
            }
        }
    }
    return result;
}

// Sorts one cell against the view (DevvyDont FrustumCallback_operatorCall): unless its parent was wholly inside,
// the cell's box goes through the VU0 frustum clip (0 inside, 1 outside, 2 crossing), and with curtains in the
// mask its sphere is tested against them. Inside cells go to the frustum intersector's inside list and their
// children are all inside; crossing cells go to the crossing list and their children are tested again.
void FrustumCallback::operator()(const nash::Cell& cell, const nash::CellKey& key) const
{
    int box[4];
    t4Vector sphere;
    unsigned int mask = vismask;
    int clip;
    if (unknown) {
        clip = 0;
        if (mask != 0) {
            cellSphere(sphere, key);
        }
    } else {
        box[0] = key.x;
        box[1] = key.y;
        box[2] = key.z;
        box[3] = (key.level + 127) << 23;
        vu0Micro570Cell(box, reinterpret_cast<const t4Vector*>(kFrustumCellBounds), frustumintersector.clipmatrix);
        if (mask != 0) {
            cellSphere(sphere, key);
        }
        clipResult(clip);
    }
    bool outside = clip == 1;
    if (outside) {
        return;
    }
    if (mask != 0 && curtainTest(occlusionman, mask, sphere) == 0) {
        return;
    }
    if (clip == 0) {
        if (frustumintersector.numcellsinside >= (int)(sizeof(frustumintersector.cellsinside) / sizeof(CellClipT))) {
            return; // PORT: the list is full
        }
        frustumintersector.cellsinside[frustumintersector.numcellsinside].pCell = &cell;
        frustumintersector.cellsinside[frustumintersector.numcellsinside].uVisMask = mask;
        frustumintersector.numcellsinside++;
        cell.traverse(FrustumCallback(frustumintersector, occlusionman, mask, true), key);
    } else if (clip == 2) {
        if (frustumintersector.numcellscrossing >= (int)(sizeof(frustumintersector.cellscrossing) / sizeof(CellClipT))) {
            return; // PORT: the list is full
        }
        frustumintersector.cellscrossing[frustumintersector.numcellscrossing].pCell = &cell;
        frustumintersector.cellscrossing[frustumintersector.numcellscrossing].uVisMask = mask;
        frustumintersector.numcellscrossing++;
        cell.traverse(FrustumCallback(frustumintersector, occlusionman, mask, false), key);
    }
}

// Sorts the world's cells, then their patches, instances and typed nodes, into inside and crossing the view
// frustum (PSP name and parameters).
FrustumIntersector::FrustumIntersector(nash::Nash* nash, cOcclusionMan& om, const tBoundBox& b, cWorld* w)
    : occlusionman(om), camerabox(b), world(w)
{
    numcellsinside = 0;
    numcellscrossing = 0;
    numinstancesinside = 0;
    numinstancescrossing = 0;
    numpatchesinside = 0;
    numpatchescrossing = 0;
    numfogvolumesinside = 0;
    numfogvolumescrossing = 0;
    numlighthalosinside = 0;
    numlighthaloscrossing = 0;
    lastinstance = 0;
    lastpatch = 0;
    lastfogvolume = 0;
    clipmatrix = cGraphicsMan::TheGraphicsMan->GetNetMatrix();
    guardbandmat = static_cast<cPS2GraphicsMan*>(cGraphicsMan::TheGraphicsMan)->GuardBandMatrix;
    occlusionman.updateView(camerabox);
    loadClipMatrices(clipmatrix, guardbandmat);
    func_00229F80(camerabox);
    nash->traverse(FrustumCallback(*this, occlusionman, occlusionman.getVisMask(), false));
    AddAllPatchesInside(cellsinside, numcellsinside);
    AddAllInstancesInside(cellsinside, numcellsinside);
    AddAllTypedInside(cellsinside, numcellsinside);
    AddAllPatchesCrossing(cellscrossing, numcellscrossing);
    AddAllInstancesCrossing(cellscrossing, numcellscrossing);
    AddAllTypedCrossing(cellscrossing, numcellscrossing);
}

// The box around the view frustum between nearPlane and farPlane: the eight corners of the inverse view's
// axes at the two distances (PSP name; out of line in the PSP build).
static inline void calcboundboxfromfrustum(tBoundBox& box, const t4Matrix& view, float nearPlane, float farPlane)
{
    t4Matrix inverse(view);
    reinterpret_cast<t4mat*>(&inverse)->invert();
    // The rows of the inverse, read in place.
    const t4Vector& x = static_cast<const t4Vector&>(inverse.Rows.XAxis);
    const t4Vector& y = static_cast<const t4Vector&>(inverse.Rows.YAxis);
    const t4Vector& z = static_cast<const t4Vector&>(inverse.Rows.ZAxis);
    const t4Vector& offset = static_cast<const t4Vector&>(inverse.Rows.Offset);
    t4Vector corner;
    corner = nearPlane * (offset - z + x + y);
    corner.w = 1.0f;
    box.MinPoint = corner;
    box.MaxPoint = corner;
    corner = nearPlane * (offset - z + x - y);
    corner.w = 1.0f;
    box.add(corner);
    corner = nearPlane * (offset - z - x + y);
    corner.w = 1.0f;
    box.add(corner);
    corner = nearPlane * (offset - z - x - y);
    corner.w = 1.0f;
    box.add(corner);
    corner = farPlane * (offset + z - x - y);
    corner.w = 1.0f;
    box.add(corner);
    corner = farPlane * (offset + z - x + y);
    corner.w = 1.0f;
    box.add(corner);
    corner = farPlane * (offset + z + x - y);
    corner.w = 1.0f;
    box.add(corner);
    corner = farPlane * (offset + z + x + y);
    corner.w = 1.0f;
    box.add(corner);
}

// Draws the instances the frustum test found, with the camera's specular texture; flag 0x20 marks the ones
// crossing the frustum.
void cGame::renderModels(const FrustumIntersector& frustum)
{
    cGraphicsMan::TheGraphicsMan->SetTexture(
        cGraphicsMan::TheGraphicsMan->getEffectTexMap(cGraphicsMan::TheGraphicsMan->m_SpecularTextureId[eRSCamera0]), 1);
    cGraphicsMan::TheGraphicsMan->CurrentDrawState()->Unknown0[1] =
        (cGraphicsMan::TheGraphicsMan->CurrentDrawState()->Unknown0[1] & ~0xF80) | 0x880;
    cGraphicsMan::TheGraphicsMan->CurrentDrawState()->Unknown0[0] |= 0x30;

    int flags = ViewMan->getNumView() >= 2 ? 0x400 : 0xC00;
    int count;
    tInstanceRecord* const* instances = frustum.getinstancesinside(count);
    for (int i = 0; i < count; i++) {
        cGraphicsMan::TheGraphicsMan->RenderModel(instances[i], 0, 0, flags);
    }
    instances = frustum.getinstancescrossing(count);
    for (int j = 0; j < count; j++) {
        cGraphicsMan::TheGraphicsMan->RenderModel(instances[j], 0, 0, flags | 0x20);
    }
}

// The terrain patch pass of one view (PS2 only, no known name): empties the Bezier manager's patch lists, takes each
// visible patch with a level of detail for its four edges, and draws them all when it goes out of scope.
class cTerrainPatchPass {
public:
    cTerrainPatchPass();
    ~cTerrainPatchPass();
    void addPatch(tPatchRecord* patch, bool crossing);

    /* 0x00 */ cBezierMan* Unknown00;  // the Bezier manager
    /* 0x10 */ t4Vector Unknown10;     // the camera position
    /* 0x20 */ float Unknown20;        // level scale: level = this * (the two corners' squared distances) + Unknown24
    /* 0x24 */ float Unknown24;        // level bias
    /* 0x28 */ float Unknown28;        // the lowest level
    /* 0x2C */ float Unknown2C;        // the highest level
};

// The edge level of detail for each whole level (unnamed).
extern const unsigned char kPatchLODLevels[4];

// The camera position from the view matrix, and the linear map from two corners' squared distances to a level: 3 at
// the near distance, 1 at the far one.
cTerrainPatchPass::cTerrainPatchPass() : Unknown00(cBezierMan::TheBezierMan)
{
    Unknown10 = -cGraphicsMan::TheGraphicsMan->GetView().getOffset();
    const t4Matrix& view = cGraphicsMan::TheGraphicsMan->GetView();
    Unknown10 = t4Vector(
        Unknown10.x * view.Matrix.M[0][0] + Unknown10.y * view.Matrix.M[0][1] +
            Unknown10.z * view.Matrix.M[0][2] + Unknown10.w * view.Matrix.M[0][3],
        Unknown10.x * view.Matrix.M[1][0] + Unknown10.y * view.Matrix.M[1][1] +
            Unknown10.z * view.Matrix.M[1][2] + Unknown10.w * view.Matrix.M[1][3],
        Unknown10.x * view.Matrix.M[2][0] + Unknown10.y * view.Matrix.M[2][1] +
            Unknown10.z * view.Matrix.M[2][2] + Unknown10.w * view.Matrix.M[2][3],
        Unknown10.x * view.Matrix.M[3][0] + Unknown10.y * view.Matrix.M[3][1] +
            Unknown10.z * view.Matrix.M[3][2] + Unknown10.w * view.Matrix.M[3][3]);
    Unknown10.w = 1.0f;
    Unknown28 = 1.0f;
    Unknown2C = 3.0f;
    float nearLOD = Unknown00->GetNearLOD();
    float farLOD = Unknown00->GetFarLOD();
    nearLOD = 2.0f * (nearLOD * nearLOD);
    farLOD = 2.0f * (farLOD * farLOD);
    Unknown20 = (Unknown28 - Unknown2C) / (farLOD - nearLOD);
    Unknown24 = Unknown2C - Unknown20 * nearLOD;
    Unknown00->ClearPatches();
}

cTerrainPatchPass::~cTerrainPatchPass()
{
    Unknown00->DrawPatches();
}

// Adds a patch with a level of detail for each edge, from the distances of the edge's two corners.
void cTerrainPatchPass::addPatch(tPatchRecord* patch, bool crossing)
{
    const t3Vector* corners = reinterpret_cast<const t3Vector*>(patch->Unknown170);
    float x;
    float y;
    float z;
    x = Unknown10.x - corners[0].x;
    y = Unknown10.y - corners[0].y;
    z = Unknown10.z - corners[0].z;
    float dist0 = x * x + y * y + z * z;
    x = Unknown10.x - corners[1].x;
    y = Unknown10.y - corners[1].y;
    z = Unknown10.z - corners[1].z;
    float dist1 = x * x + y * y + z * z;
    x = Unknown10.x - corners[2].x;
    y = Unknown10.y - corners[2].y;
    z = Unknown10.z - corners[2].z;
    float dist2 = x * x + y * y + z * z;
    x = Unknown10.x - corners[3].x;
    y = Unknown10.y - corners[3].y;
    z = Unknown10.z - corners[3].z;
    float dist3 = x * x + y * y + z * z;
    float level0 = Unknown24 + Unknown20 * (dist0 + dist1);
    float level1 = Unknown24 + Unknown20 * (dist2 + dist3);
    float level2 = Unknown24 + Unknown20 * (dist0 + dist2);
    float level3 = Unknown24 + Unknown20 * (dist1 + dist3);
    level0 = bracket(Unknown28, level0, Unknown2C);
    level1 = bracket(Unknown28, level1, Unknown2C);
    level2 = bracket(Unknown28, level2, Unknown2C);
    level3 = bracket(Unknown28, level3, Unknown2C);
    unsigned char lod[4];
    lod[0] = kPatchLODLevels[static_cast<int>(level0)];
    lod[1] = kPatchLODLevels[static_cast<int>(level1)];
    lod[2] = kPatchLODLevels[static_cast<int>(level2)];
    lod[3] = kPatchLODLevels[static_cast<int>(level3)];
    int indices[2];
    indices[0] = patch->m_sTextures[0];
    indices[1] = patch->m_sTextures[1];
    Unknown00->AddPatch(patch, lod, indices, crossing);
}

void cGame::renderPatches(const FrustumIntersector& frustum)
{
    cTerrainPatchPass pass;
    int count;
    tPatchRecord* const* patches = frustum.getpatchesinside(count);
    for (int i = 0; i < count; i++) {
        pass.addPatch(patches[i], false);
    }
    patches = frustum.getpatchescrossing(count);
    for (int j = 0; j < count; j++) {
        pass.addPatch(patches[j], true);
    }
    if (ViewMan->m_uiCurrentView == 0) {
        cBezierMan::TheBezierMan->UpdatePatchesCache();
    }
}

void cGame::renderFogVolumes(const FrustumIntersector& frustum)
{
    int count;
    tParticleInstanceRecord* const* volumes = frustum.getfogvolumesinside(count);
    if (count) {
        FogMan->addFogInstance(const_cast<const tParticleInstanceRecord**>(volumes), count, GM_CLIPCODE_INSIDE);
    }
    volumes = frustum.getfogvolumescrossing(count);
    if (count) {
        FogMan->addFogInstance(const_cast<const tParticleInstanceRecord**>(volumes), count, GM_CLIPCODE_CROSSING);
    }
    FogMan->render();
}

void cGame::renderLightHalos(const FrustumIntersector& frustum, int view)
{
    LensFxMan->mbLocked = 1;
    LensFxMan->Reset(view);
    int count;
    tHaloRecord* const* halos = frustum.gethalorecordsinside(count);
    if (count) {
        LensFxMan->AddLightHalos(const_cast<const tHaloRecord**>(halos), count, GM_CLIPCODE_INSIDE, view);
    }
    halos = frustum.gethalorecordscrossing(count);
    if (count) {
        LensFxMan->AddLightHalos(const_cast<const tHaloRecord**>(halos), count, GM_CLIPCODE_CROSSING, view);
    }
    LensFxMan->render(view);
    LensFxMan->mbLocked = 0;
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
const unsigned char kPatchLODLevels[4] = {4, 4, 6, 8};

// ONLINE: cGame::render for the one view of a picture of the course: the sky, the things in the buckets, the particles, the
// models and the patches, then the frame (DrawFrame hands it on: port/port_game.h). camMat, view, nearPlane and farPlane
// are the camera's (camera/camera.h: CamMat, View, Near, Far). Riders, the HUD and menus are drawn by SSX Online.
void cGame::renderView(const t4Matrix& camMat, float view, float nearPlane, float farPlane)
{
    if (!cGraphicsMan::TheGraphicsMan->IsRenderReady()) {
        return;
    }
    cGraphicsMan::TheGraphicsMan->RenderFullScreenEffects(-1);
    cGarbageMan::Update();
    cGraphicsMan* gfx = cGraphicsMan::TheGraphicsMan;
    gfx->mSpecTexID = gfx->getEffectTexMap(gfx->m_SpecularTextureId[eRSCamera0]);
    gfx->mPatchSpecTexID = gfx->getEffectTexMap(gfx->m_PatchSpecularTextureId[eRSCamera0]);
    LensFxMan->mNumViews = 1;
    gfx->mNumViews = 1;
    {
        const unsigned int view0 = 0;
        cGraphicsMan::TheGraphicsMan->mViewIndex = view0;
        cGraphicsMan::TheGraphicsMan->ClearProjTextures();
        ViewMan->m_uiCurrentView = view0;
        cGraphicsMan::TheGraphicsMan->SetViewportWindow(0.0f, 0.0f, (float)cGraphicsMan::TheGraphicsMan->GetScreenWidth(),
                                                        (float)cGraphicsMan::TheGraphicsMan->GetScreenHeight(), true);
        cGraphicsMan::TheGraphicsMan->SetView(camMat);
        cGraphicsMan::TheGraphicsMan->SetViewportPerspective(view, 1.0f, farPlane);
        cGraphicsMan::TheGraphicsMan->SetPixelTest(1, 3, 0xD);
        SkyBox->render();
        cGraphicsMan::TheGraphicsMan->SetViewportPerspective(view, nearPlane, farPlane);
        cGraphicsMan::TheGraphicsMan->RenderFullScreenEffects(view0);
        cGraphicsMan::TheGraphicsMan->SetDrawLayer(4);
        cGraphicsMan::TheGraphicsMan->SetTexture(
            cGraphicsMan::TheGraphicsMan->getEffectTexMap(cGraphicsMan::TheGraphicsMan->m_SpecularTextureId[eRSCamera0]), 1);
        cGraphicsMan::TheGraphicsMan->CurrentDrawState()->blendMode(7, 1);
        cGraphicsMan::TheGraphicsMan->CurrentDrawState()->clampMode(3, 1);
        cGraphicsMan::TheGraphicsMan->SetPixelTest(1, 3, 0xD);
        cGraphicsMan::TheGraphicsMan->SetDrawLayer(4);
        tBoundBox box;
        calcboundboxfromfrustum(box, cGraphicsMan::TheGraphicsMan->GetNetMatrix(), nearPlane, farPlane);
        // PORT: the enlarged lists are too big for the stack; one frame's intersector at a time.
        alignas(16) static char frustumStorage[sizeof(FrustumIntersector)];
        FrustumIntersector& frustum = *new (frustumStorage) FrustumIntersector(Nash, *OcclusionMan, box, World);
        static const int kRenderBuckets[6] = {1, 5, 6, 2, 3, 4}; // main/game.cpp's gRenderBuckets (renderBuckets)
        for (int i = 0; i < 6; i++) {
            SSXApp->Buckets->renderBucket(kRenderBuckets[i]);
        }
        if (gVisualEffectsMan) { // bucket 3's cVisualEffectsObjNode
            gVisualEffectsMan->render();
        }
        // The 2D crowds' camera flashes and the 3D crowds, as cGame::render draws them after the buckets.
        if (TheCrowdMan2d) {
            TheCrowdMan2d->renderFlashes();
        }
        if (TheCrowdMan3d) {
            TheCrowdMan3d->render();
        }
        if (cMultiParticleMan::TheMultiParticleMan) {
            cMultiParticleMan::TheMultiParticleMan->render();
        }
        cGraphicsMan::TheGraphicsMan->SetDrawLayer(4);
        renderModels(frustum);
        renderFogVolumes(frustum);
        renderLightHalos(frustum, view0);
        // ONLINE: the riders' board trails, as cAI::render draws them after the riders (who are SSX Online's to draw).
        {
            cBoardTrailFX* trails[PORT_MAX_RIDERS];
            int count = 0;
            for (int i = 0; i < AI->getNumRiders() && count < PORT_MAX_RIDERS; i++) {
                if (cRider* rider = AI->getRider(i)) {
                    trails[count++] = rider->RiderHandler;
                }
            }
            renderBoardTrails(trails, count);
        }
        cGraphicsMan::TheGraphicsMan->SetDrawLayer(2);
        renderPatches(frustum);
    }
    cGraphicsMan::TheGraphicsMan->SetViewportWindow(0.0f, 0.0f, (float)cGraphicsMan::TheGraphicsMan->GetScreenWidth(),
                                                    (float)cGraphicsMan::TheGraphicsMan->GetScreenHeight(), true);
    cGraphicsMan::TheGraphicsMan->SetViewportOrthographic(0.0f, 0.0f, 640.0f, 480.0f, 0.0f, 1.0f, false, false);
    cGraphicsMan::TheGraphicsMan->SetView(t4Matrix::Identity);
    cGraphicsMan::TheGraphicsMan->SetDefaultDrawState();
    cGraphicsMan::TheGraphicsMan->DrawFrame();
}

} // namespace ssx::online::ssx3::game
