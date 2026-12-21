// Copied from SSX 3 (the decomp's src/object/fencenode.cpp).
#include "common.h"
#include "object/fencenode.h"
#include "outside.h"
#include "render/graphicsman.h"
#include "argb.h"
#include "eamath.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

// .data
// Half a sine wave sampled across the eight grid columns (sin 0 to sin 180 degrees, skipping the peak). PSP name:
// cFenceNode::updateGrid's function-local static "bendtable" there, with the same values.
float bendtable[8] = {0.0f, 0.38266998529434204f, 0.707099974155426f, 0.9238700270652771f, 0.9238700270652771f, 0.707099974155426f, 0.38266998529434204f, 0.0f};

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A4018[] = "Fence";

cFenceNode::cFenceNode(const int id, tInstanceRecord* instance, tMakeFenceData* data, const tCollideInfo* collide)
    : cInstanceNode(id, ATYPE_FENCE, instance)
{
    FenceData = *data;
    FenceData.InstId.m_ID = 0xFFFFFFFF;
    ForceMax = 0.0f;
    Force = 0.0f;
    ForceStep = 0.0f;
    setupFence();
    NextPropTime = 0;
    PrevPropTime = 0;
    float force;
    if (GridMesh) {
        t4Vector axis = !(Instance->m_fmTransform * t4Vector::XAxis);
        force = axis * collide->Direct;
        float speed = EA::Math::fAbs(collide->Vel);
        force = speed * (force * 0.001f);
    } else {
        force = collide->Reflect * collide->Direct;
        force = force * 0.001f * EA::Math::fAbs(collide->Vel);
    }
    setForce(force);
    if (NextInstance) {
        makeNeighbour(NextInstance, true);
    }
    if (PrevInstance) {
        makeNeighbour(PrevInstance, false);
    }
}

cFenceNode::cFenceNode(const int id, tInstanceRecord* instance, tMakeFenceData* data, bool next, float force)
    : cInstanceNode(id, ATYPE_FENCE, instance)
{
    FenceData = *data;
    FenceData.InstId.m_ID = 0xFFFFFFFF;
    ForceMax = 0.0f;
    Force = 0.0f;
    ForceStep = 0.0f;
    setupFence();
    setForce(force);
    NextPropTime = 4;
    PrevPropTime = 4;
}

cFenceNode::~cFenceNode()
{
    if (GridMesh) {
        GrMan->DeleteGridMesh(GridMesh);
    }
}

// Passes the wave on to the fence beside this one, creating its node if it has none.
void cFenceNode::makeNeighbour(tInstanceRecord* instance, bool next)
{
    if (GridMesh && instance) {
        float force;
        if (ForceStep < 0.0f) {
            force = ForceMax * 0.4f;
        } else {
            force = ForceMax * -0.4f;
        }
        cInstanceNode* node = instance->m_pActiveNode;
        if (node) {
            if (node->isType(9) && EA::Math::fAbs(force) >= 0.25f) {
                if (next) {
                    if (NextInstance && NextInstance->m_pActiveNode) {
                        static_cast<cFenceNode*>(NextInstance->m_pActiveNode.get())->neighbourCollide(next, force);
                    }
                } else {
                    if (PrevInstance && PrevInstance->m_pActiveNode) {
                        static_cast<cFenceNode*>(PrevInstance->m_pActiveNode.get())->neighbourCollide(false, force);
                    }
                }
            }
        } else if (EA::Math::fAbs(force) >= 0.25f) {
            new cFenceNode(1, instance, &FenceData, next, force);
        }
    }
}

void cFenceNode::neighbourCollide(bool next, float force)
{
    setForce(force);
    if (next) {
        if (!NextPropTime) {
            NextPropTime = 4;
        }
    } else {
        if (!PrevPropTime) {
            PrevPropTime = 4;
        }
    }
}

void cFenceNode::update()
{
    if (tickFrame60() && NextPropTime > 0 && --NextPropTime == 0) {
        makeNeighbour(NextInstance, true);
    }
    if (tickFrame60() && PrevPropTime > 0 && --PrevPropTime == 0) {
        makeNeighbour(PrevInstance, false);
    }
    Force += tickStep(ForceStep);
    if (ForceMax < 0.01f && EA::Math::fAbs(Force) < 0.01f) {
        expire(true);
        return;
    }
    if (ForceStep >= 0.0f) {
        if (Force >= ForceMax) {
            Force = ForceMax;
            ForceMax *= 0.5f;
            ForceStep = -ForceMax * 0.1f;
        }
    } else {
        if (Force <= -ForceMax) {
            Force = -ForceMax;
            ForceMax *= 0.5f;
            ForceStep = ForceMax * 0.1f;
        }
    }
    updateGrid();
}

// Bends the grid into a half sine wave across its eight columns, scaled by the force and the fence's flexibility.
// A type 1 fence moves both rows; any other moves only the first (the second stays fixed).
void cFenceNode::updateGrid()
{
    if (GridMesh) {
        t4Vector amplitude(200.0f, 0.0f, 0.0f, 0.0f);
        amplitude *= Force * FenceData.Flexibility;
        t4Vector offsets[8];
        t4Vector* offset = offsets;
        for (int i = 0; i < 8; i++) {
            *offset++ = amplitude * bendtable[i];
        }
        t3Vector verts[16];
        if (FenceData.Type == 1) {
            for (int i = 0; i < 8; i++) {
                verts[i] = Verts[i] + reinterpret_cast<const t3Vector&>(offsets[i]);
                verts[i + 8] = Verts[i + 8] + reinterpret_cast<const t3Vector&>(offsets[i]);
            }
        } else {
            for (int i = 0; i < 8; i++) {
                verts[i] = Verts[i] + reinterpret_cast<const t3Vector&>(offsets[i]);
                verts[i + 8] = Verts[i + 8];
            }
        }
        GridMesh->Update(verts);
    }
}

// Builds the fence's 8 by 2 grid from the instance's first quad.
void cFenceNode::setupFence()
{
    NextInstance = 0;
    PrevInstance = 0;
    Instance->m_iFlags = (Instance->m_iFlags & 0xFFFFFFFD) | 4;
    cGraphicsMan* gfx = GrMan;
    GridMesh = gfx->CreateGridMesh(8, 2, 0x60000000);
    t3Vector pos[4];
    t2Vector quv[4];
    tARGB qcol[4];
    gfx->GetMeshQuad(Instance, 0, pos, quv, qcol);
    t2Vector uv[16];
    tARGB col[16];
    for (int column = 0; column < 8; column++) {
        Verts[column] = pos[0] + (pos[1] - pos[0]) * static_cast<float>(column) * (1.0f / 7.0f);
        Verts[column + 8] = pos[2] + (pos[3] - pos[2]) * static_cast<float>(column) * (1.0f / 7.0f);
        uv[column] = quv[0] + (quv[1] - quv[0]) * static_cast<float>(column) * (1.0f / 7.0f);
        uv[column + 8] = quv[2] + (quv[3] - quv[2]) * static_cast<float>(column) * (1.0f / 7.0f);
        col[column].A = 1.0f;
        col[column].R = qcol[0].R + (qcol[1].R - qcol[0].R) * static_cast<float>(column) * (1.0f / 7.0f);
        col[column].G = qcol[0].G + (qcol[1].G - qcol[0].G) * static_cast<float>(column) * (1.0f / 7.0f);
        col[column].B = qcol[0].B + (qcol[1].B - qcol[0].B) * static_cast<float>(column) * (1.0f / 7.0f);
        col[column + 8].A = 1.0f;
        col[column + 8].R = qcol[2].R + (qcol[3].R - qcol[2].R) * static_cast<float>(column) * (1.0f / 7.0f);
        col[column + 8].G = qcol[2].G + (qcol[3].G - qcol[2].G) * static_cast<float>(column) * (1.0f / 7.0f);
        col[column + 8].B = qcol[2].B + (qcol[3].B - qcol[2].B) * static_cast<float>(column) * (1.0f / 7.0f);
    }
    // The positions passed are the four corners; updateGrid follows.
    GridMesh->Update(pos, col, uv);
    updateGrid();
}

void cFenceNode::onCollide(const tCollideInfo* collide, const tIntersectInfo* intersect, cBeing* being)
{
    if (ForceMax >= 1.0f) {
        return;
    }
    setForce(collide->Reflect * collide->Direct * 0.001f * collide->Vel);
    if (!NextPropTime) {
        NextPropTime = 4;
    }
    if (!PrevPropTime) {
        PrevPropTime = 4;
    }
}

void cFenceNode::setForce(float force)
{
    ForceMax += EA::Math::fAbs(force);
    if (ForceMax > 1.0f) {
        ForceMax = 1.0f;
    }
    if (ForceStep == 0.0f) {
        if (force < 0.0f) {
            ForceStep = ForceMax * -0.1f;
        } else {
            ForceStep = ForceMax * 0.1f;
        }
    } else if (ForceStep < 0.0f) {
        ForceStep = ForceMax * -0.1f;
    } else {
        ForceStep = ForceMax * 0.1f;
    }
}

// Draws the fence grid mesh, or the instance model without one, unless its box is off screen.
void cFenceNode::render()
{
    if (!cWorld::getTheWorld()->isValid(Instance)) {
        return;
    }
    cGraphicsMan* graphics = GrMan;
    if (graphics->ClipBoundBox(t4Vector(Instance->m_fvMin, 1.0f), t4Vector(Instance->m_fvMax, 1.0f),
                               graphics->GetNetMatrix()) == 1) {
        return;
    }
    graphics->PushDrawState();
    graphics->SetBlendMode(5);
    tInstanceRecord* instance = Instance;
    const t4Matrix* transform = &instance->m_fmTransform;
    if (GridMesh != 0) {
        GridMesh->Render(transform, ps2_ptr_cast<const tMaterialBlockRecord*>(instance->m_MaterialBlock),
                         0);
    } else {
        graphics->RenderModel(instance, 0, 0, 0);
    }
    graphics->PopDrawState();
}

} // namespace ssx::online::ssx3::game
