// Copied from SSX Universe's SSX 3 port (games/ssx3/port/game/graphics_3d.cpp): changed only to run in SSX Online (// ONLINE:).
// cPS2GraphicsMan's 3D drawing, natively: for now the CPU-side work only.
//
// On the PS2 every one of these built VIF packets for a VU1 microprogram (models, characters and their shadows,
// particles, snow, board trails and wakes, grid meshes) or GS passes (depth fog, light glow, screen tint). Those
// programs aren't part of the decomp, so each drawing method here keeps the manager's state as retail left it and
// draws nothing yet, logging once. The CPU-side work they did is kept: resolving a character model's offsets and
// texture names, building blended matrices, reading a mesh's corner quad, the projected texture list, the
// full-screen effect settings.
#include "port/sys_alloc.h"
#include "common.h"
#include "render/ps2graphicsman.h"
#include "render/depthfog.h"
#include "render/screentint.h"
#include "visualfx/lightglow.h"
#include <string.h>
#include <vector>
#include "animation/animmodel.h"
#include "animation/mdfarchive.h"
#include "bx/bxvertex.h"
#include "visualfx/boardtrailfx.h"
#include "visualfx/boardwakefx.h"
#include "outside.h"
#include "object/flagnode.h"
#include "object/instancenode.h"
#include "render/mdfblendedmatrix.h"
#include "world/chunkresolve.h"
#include "port/log.h"
#include "port/graphics_man_internal.h"

namespace ssx::online::ssx3::game {

// Logs the first call of a method that does not draw natively yet.
#define PORT_GFX_NOT_DRAWN(what)                                                             \
    do {                                                                                     \
        static bool logged_ = false;                                                         \
        if (!logged_) {                                                                      \
            logged_ = true;                                                                  \
            PORT_LOGW("renderer: %s is not drawn natively yet (PORT TODO)", what);           \
        }                                                                                    \
    } while (0)

// ---- models and characters ---------------------------------------------------------------------------------

// RenderModel: port/game/graphics_model.cpp.

// DrawCharModel: port/game/graphics_char.cpp.

// Gives the matrix the id of an equal blended matrix in the table, adding it when there is none.
static inline void resolveBlendedMatrixId(tMdfBlendedMatrix* matrix, tMdfBlendedMatrix* blendedMats, int& numParts)
{
    for (int k = 0;; k++) {
        if (k == numParts) {
            blendedMats[numParts].m_iNumMatrices = matrix->m_iNumMatrices;
            blendedMats[numParts].m_matrixList = matrix->m_matrixList;
            blendedMats[numParts].m_iMatrixId = numParts;
            matrix->m_iMatrixId = numParts;
            numParts++;
            return;
        }
        if (isSameBlendedMatrix(matrix, &blendedMats[k], 0, 0, 0)) {
            matrix->m_iMatrixId = k;
            return;
        }
    }
}

// Fixes up a loaded character model (retail's code): the header's offsets into pointers into data, the materials'
// texture names (and their alpha and environment map flags), the bones' parents and the blended matrices' bones
// rebased by the parts' bone offsets, and the blended matrices shared through blendedMats.
void cPS2GraphicsMan::ResolveCharModel(tMdfModelHeader* header, char* data, int* parts, int& numParts,
                                       tMdfBlendedMatrix* blendedMats, float* morphWeights)
{
    header->mpBoneWeights = reinterpret_cast<tMdfBlendedMatrix*>(data + header->mOffsetBoneWeights);
    header->mpWeightRefs = reinterpret_cast<tMpfMatrixBlock*>(data + header->mOffsetWeightRefs);
    tMdfBone* bones = reinterpret_cast<tMdfBone*>(data + header->mOffsetBones);
    tMdfMaterial* materials = reinterpret_cast<tMdfMaterial*>(data + header->mOffsetMaterialGroups);
    header->mpMorphWeights = morphWeights;
    for (int i = 0; i < header->mNumWeightRefs; i++) {
        header->mpWeightRefs[i].Ids = reinterpret_cast<int*>(data + ps2_ptr_cast<int>(header->mpWeightRefs[i].Ids));
    }
    for (int i = 0; i < header->mNumMaterialGroups; i++) {
        materials[i].Tracks = reinterpret_cast<tMdfTrack*>(data + ps2_ptr_cast<int>(materials[i].Tracks));
        for (int j = 0; j < materials[i].NumTracks; j++) {
            materials[i].Tracks[j].Keys =
                reinterpret_cast<tMdfKey*>(data + ps2_ptr_cast<int>(materials[i].Tracks[j].Keys));
            for (int k = 0; k < materials[i].Tracks[j].NumKeys; k++) {
                materials[i].Tracks[j].Keys[k].Unknown0 = ps2_ptr_cast<int>(data) + materials[i].Tracks[j].Keys[k].Unknown0;
                materials[i].Tracks[j].Keys[k].Unknown4 += materials[i].Tracks[j].Keys[k].Unknown0;
            }
        }
        tMdfTextureName* name = reinterpret_cast<tMdfTextureName*>(data + materials[i].TextureId * 32);
        char* nameText = name->Name;
        char* secondName = name->SecondName;
        if (secondName[0]) {
            materials[i].Alpha = (int)(name->Alpha * 128.0f);
        } else {
            materials[i].Alpha = 0;
        }
        if (strncmp(nameText, "alph", 4) == 0 || (nameText[0] == 'e' && nameText[1] == 'a')) {
            materials[i].Flags |= 0x8000;
        }
        int envMap = 0;
        if (secondName[0] == 'e' && secondName[1] == 'n' && secondName[2] == 'v') {
            unsigned char digit = secondName[3];
            if ((unsigned)(digit - '0') < 10) {
                envMap = (char)digit - '0';
            }
        }
        materials[i].TextureId = GetTextureID(nameText);
        materials[i].EnvMap = envMap;
    }
    for (int i = 0; i < header->mNumBones; i++) {
        if (bones[i].mParentId >= 0) {
            bones[i].mParentId = parts[bones[i].mParentPartId] + bones[i].mParentId;
        }
    }
    for (int i = 0; i < header->mNumBoneWeights; i++) {
        tMdfBlendedMatrix* matrix = &header->mpBoneWeights[i];
        matrix->m_matrixList =
            reinterpret_cast<tMdfBlendedMatrixComponent*>(data + ps2_ptr_cast<int>(matrix->m_matrixList));
        for (int j = 0; j < matrix->m_iNumMatrices; j++) {
            matrix->m_matrixList[j].m_iMatrixId += parts[matrix->m_matrixList[j].m_iPartId];
        }
        AddBlendedMatrix(*matrix);
        resolveBlendedMatrixId(matrix, blendedMats, numParts);
    }
    for (int i = 0; i < header->mNumWeightRefs; i++) {
        tMpfMatrixBlock* refs = &header->mpWeightRefs[i];
        for (int j = 0; j < refs->Count; j++) {
            refs->Ids[j] = header->mpBoneWeights[refs->Ids[j]].m_iMatrixId;
        }
    }
}

// Each blended matrix as the weighted sum of its bone matrices, the weights in hundredths (retail's VU0 code:
// the first product, then multiply-adds in component order).
void cPS2GraphicsMan::GenerateBlendedMatrices(const t4Matrix* matrices, int* unknown, const tMdfBlendedMatrix* table,
                                              int count, t4Matrix* out)
{
    if (out == 0) {
        out = BlendedMatrixBuffer;
    }
    for (int i = 0; i < count; i++) {
        t4Matrix* dst = out++;
        const tMdfBlendedMatrix* m = &table[i];
        const tMdfBlendedMatrixComponent* c = m->m_matrixList;
        float weight = (float)(int)c->m_iWeight * 0.01f;
        const t4Matrix& first = matrices[c->m_iMatrixId];
        t4Matrix sum;
        for (int r = 0; r < 4; r++) {
            for (int k = 0; k < 4; k++) {
                sum.Matrix.M[r][k] = first.Matrix.M[r][k] * weight;
            }
        }
        c++;
        for (int j = 1; j < m->m_iNumMatrices; j++, c++) {
            weight = (float)(int)c->m_iWeight * 0.01f;
            const t4Matrix& next = matrices[c->m_iMatrixId];
            for (int r = 0; r < 4; r++) {
                for (int k = 0; k < 4; k++) {
                    sum.Matrix.M[r][k] = sum.Matrix.M[r][k] + next.Matrix.M[r][k] * weight;
                }
            }
        }
        *dst = sum;
    }
}

// The four corners of a mesh's first context (retail's code): positions (shorts scaled by the model's vertex scale),
// UVs (4.12 fixed point) and the instance's 5-5-5-1 vertex colours. The packet data holds 32-bit pointers.
void cPS2GraphicsMan::GetMeshQuad(const tInstanceRecord* instance, int mesh, t3Vector* pos, t2Vector* uv,
                                  tARGB* rgb)
{
    tModelRecord* model = instance->m_pModel;
    tMeshHeirarchyRecord* heirarchy = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    int packet = heirarchy[mesh].m_Mesh.m_pMesh->m_pContexts[0].m_pContext->m_iPacketData;
    char* data = ps2_ptr_cast<char*>(*ps2_ptr_cast<const uint32_t*>(packet + model->m_iPacketData + 4));
    char* colourBlock = ps2_ptr_cast<char*>(*ps2_ptr_cast<const uint32_t*>(packet + instance->m_iPacketData + 0x14));
    unsigned short* colours = reinterpret_cast<unsigned short*>(colourBlock + 0x10);
    short* uvs = reinterpret_cast<short*>(data + 0x80);
    short* verts = reinterpret_cast<short*>(data + 0xA0);
    t3Vector scale = t3Vector(model->m_fvVertexScale) * (1.0f / 32767.0f);
    for (int i = 0; i < 4; i++) {
        pos[i].x = verts[0] * scale.x;
        pos[i].y = verts[1] * scale.y;
        pos[i].z = verts[2] * scale.z;
        verts += 3;
        uv[i].x = uvs[0] * (1.0f / 4096.0f);
        uv[i].y = uvs[1] * (1.0f / 4096.0f);
        uvs += 2;
        rgb[i].R = (*colours & 0x1F) * (1.0f / 31.0f);
        rgb[i].G = ((*colours >> 5) & 0x1F) * (1.0f / 31.0f);
        rgb[i].B = ((*colours >> 10) & 0x1F) * (1.0f / 31.0f);
        rgb[i].A = *colours++ >> 15;
    }
}

// ---- grid meshes (flags, fences, bridges) ---------------------------------------------------------------------

// cGridMesh's own virtuals (retail: the base class's destructor in render/ps2graphicsman, the rest pure).
cGridMesh::~cGridMesh() {}
bool cGridMesh::IsOk()
{
    return false;
}
void cGridMesh::Update(t3Vector* verts) {}
void cGridMesh::Update(t2Vector* uvs) {}
void cGridMesh::Update(t3Vector* verts, tARGB* colours) {}
void cGridMesh::Update(t3Vector* verts, tARGB* colours, t2Vector* uvs) {}
void cGridMesh::Render(const t4Matrix* instanceMatrix, const tMaterialBlockRecord* materials, t4Matrix* textureMatrix) {}
void cGridMesh::Render(const t4Matrix* instanceMatrix, int texture, t4Matrix* textureMatrix) {}

namespace {

// A grid mesh that takes the game's updates and draws nothing yet (retail's cPS2GridMesh built VU1 packets).
class cNativeGridMesh : public cGridMesh {
public:
    // The grid's vertices as retail packed them (rows of width, height rows): positions, colours (5 bits a channel,
    // so up to 248, and an alpha bit: 128 or 0) and UVs, kept until the next update.
    cNativeGridMesh(int width, int height)
        : mWidth(width), mHeight(height), mVerts(width * height), mColours(width * height), mUvs(width * height)
    {
        for (int i = 0; i < width * height; i++) {
            mVerts[i] = t3Vector(0.0f, 0.0f, 0.0f);
            mColours[i] = {128.0f, 128.0f, 128.0f, 128.0f};
            mUvs[i] = t2Vector(0.0f, 0.0f);
        }
    }
    virtual ~cNativeGridMesh() {}
    virtual bool IsOk() { return true; }
    virtual void Update(t3Vector* verts) { setVerts(verts); }
    virtual void Update(t2Vector* uvs) { setUvs(uvs); }
    virtual void Update(t3Vector* verts, tARGB* colours)
    {
        setVerts(verts);
        setColours(colours);
    }
    virtual void Update(t3Vector* verts, tARGB* colours, t2Vector* uvs)
    {
        setVerts(verts);
        setColours(colours);
        setUvs(uvs);
    }
    virtual void Render(const t4Matrix* instanceMatrix, const tMaterialBlockRecord* materials, t4Matrix* textureMatrix)
    {
        Render(instanceMatrix, materials->m_Materials[0].m_pMaterial->m_sTexture, textureMatrix);
    }
    // Retail's draw: the texture, then one triangle strip per pair of rows (the upper and lower row interleaved)
    // through the instance matrix; with a texture matrix the UVs go through it (WriteModelHeader's flag 0x22).
    virtual void Render(const t4Matrix* instanceMatrix, int texture, t4Matrix* textureMatrix)
    {
        cPS2GraphicsMan* gm = static_cast<cPS2GraphicsMan*>(cGraphicsMan::TheGraphicsMan);
        if (gm->NetMatrixValid == 0) {
            gm->ComputeNetMatrix();
        }
        gm->CurrentDrawState()->Unknown0[0] = (gm->CurrentDrawState()->Unknown0[0] & ~0x3C0) | 0xC0;
        gm->CurrentDrawState()->UnknownC &= 0xC0000000;
        gm->SetTexture(texture, 0);
        for (int strip = 0; strip + 1 < mHeight; strip++) {
            port::gfx::Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangleStrip, true, mWidth * 2);
            const port::gfx::ClipMap cm = port::gfx::clip_map(gm);
            for (int i = 0; i < mWidth; i++) {
                for (int e = 0; e < 2; e++, v++) {
                    int index = (strip + e) * mWidth + i;
                    const t3Vector& p = mVerts[index];
                    t4Vector w = *instanceMatrix * t4Vector(p.x, p.y, p.z, 1.0f);
                    port::gfx::clip_apply(cm, w, *v);
                    float u = mUvs[index].x, t = mUvs[index].y;
                    if (textureMatrix) {
                        t4Vector uv = *textureMatrix * t4Vector(u, t, 0.0f, 1.0f);
                        u = uv.x;
                        t = uv.y;
                    }
                    v->s = u;
                    v->t = t;
                    v->r = mColours[index].rgba[0];
                    v->g = mColours[index].rgba[1];
                    v->b = mColours[index].rgba[2];
                    v->a = mColours[index].rgba[3];
                }
            }
        }
    }

    struct Colour {
        float rgba[4];
    };
    void setVerts(const t3Vector* verts)
    {
        if (verts) for (int i = 0; i < mWidth * mHeight; i++) mVerts[i] = verts[i];
    }
    void setUvs(const t2Vector* uvs)
    {
        if (uvs) for (int i = 0; i < mWidth * mHeight; i++) mUvs[i] = uvs[i];
    }
    // As cPS2GridMesh::PackColour: each channel clamped to 0..1 in 5 bits (unpacked as the GS did, shifted up 3),
    // the alpha a single bit.
    void setColours(const tARGB* colours)
    {
        if (!colours) return;
        for (int i = 0; i < mWidth * mHeight; i++) {
            const float c[3] = {colours[i].R, colours[i].G, colours[i].B};
            for (int k = 0; k < 3; k++) {
                float x = c[k] < 0.0f ? 0.0f : c[k] > 1.0f ? 1.0f : c[k];
                int bits = (int)(x * 32.0f);
                if (bits > 31) bits = 31;
                mColours[i].rgba[k] = (float)(bits << 3);
            }
            mColours[i].rgba[3] = (int)((colours[i].A < 0.0f ? 0.0f : colours[i].A > 1.0f ? 1.0f : colours[i].A) * 32.0f)
                                      ? 128.0f
                                      : 0.0f;
        }
    }

    int mWidth;
    int mHeight;
    port::sys_vector<t3Vector> mVerts;
    port::sys_vector<Colour> mColours;
    port::sys_vector<t2Vector> mUvs;
};

} // namespace

cGridMesh* cPS2GraphicsMan::CreateGridMesh(int width, int height, int flags)
{
    cNativeGridMesh* mesh = new (kOnlineClear) cNativeGridMesh(width, height);
    mesh->mNext = 0;
    return mesh;
}

// ---- trails, wakes (particles and snow: graphics_particles.cpp) ---------------------------------------------------------------------------

namespace {

// Gives a vertex at p, of a ribbon's lines a and b at i (next: the slice beside it), the depth of what is `over` above
// the ribbon in the same place on the screen.
void nearer(const port::gfx::ClipMap& cm, const tBxVertex* a, const tBxVertex* b, int i, int next, const t4Vector& eye, float over,
            const t4Vector& p, port::gfx::Vertex& v)
{
    const float ax = b[i].p.x - a[i].p.x, ay = b[i].p.y - a[i].p.y, az = b[i].p.z - a[i].p.z;
    const float bx = a[next].p.x - a[i].p.x, by = a[next].p.y - a[i].p.y, bz = a[next].p.z - a[i].p.z;
    const float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
    const float ex = eye.x - p.x, ey = eye.y - p.y, ez = eye.z - p.z;
    // How far the eye is above the ribbon: so much of the way to it is `over`.
    const float length = sqrtf(nx * nx + ny * ny + nz * nz);
    const float height = length > 0.0f ? fabsf(nx * ex + ny * ey + nz * ez) / length : 0.0f;
    const float part = height > over * 5.0f ? over / height : 0.2f;
    t4Vector q = p;
    q.x += ex * part, q.y += ey * part, q.z += ez * part;
    port::gfx::Vertex to;
    port::gfx::clip_apply(cm, q, to); // ONLINE: one map for all of them, as clip_vertex makes it each time
    if (v.w > 0.0f && to.w > 0.0f && to.z < to.w) {
        v.z = to.z / to.w * v.w;
    }
}

// One ribbon between two vertex lines of a ring (both tBxVertex layout: u, v, q, pad, r, g, b, a as ints, the
// position): count vertices from start (wrapping at ringSize), as a textured triangle strip, each pair's alpha
// scaled by alphaScale + k * alphaStep (clamped to 0 and maxScale). A mark writes the full alpha instead, untextured.
// Its depth is taken `over` cm above the ribbon, measured square to it, while it stays where it is on the screen.
void draw_ribbon(cPS2GraphicsMan* gm, const port::gfx::ClipMap& cm, const t4Vector& eye, const tBxVertex* a, const tBxVertex* b, int start, int count, int ringSize,
                 float alphaScale, float alphaStep, float maxScale, bool far = false, bool mark = false,
                 float over = 0.0f)
{
    if (count < 2) return;
    port::gfx::Vertex* v = port::gfx::queue_draw(gm, port::gfx::kTriangleStrip, !mark, count * 2);
    for (int k = 0; k < count; k++) {
        int i = (start + k) % ringSize;
        float scale = alphaScale + alphaStep * (float)k;
        scale = scale < 0.0f ? 0.0f : scale > maxScale ? maxScale : scale;
        const tBxVertex* line[2] = {&a[i], &b[i]};
        for (int e = 0; e < 2; e++) {
            port::gfx::Vertex& o = v[k * 2 + e];
            port::gfx::clip_apply(cm, line[e]->p, o);
            if (over > 0.0f) {
                nearer(cm, a, b, i, (i + (k + 1 < count ? 1 : ringSize - 1)) % ringSize, eye, over, line[e]->p, o);
            }
            if (far) {
                // Retail's flattened screen scale (z 0, the far end of the z buffer), just inside the far plane.
                o.z = o.w * 0.000005f;
            }
            o.s = line[e]->u;
            o.t = line[e]->v;
            o.r = (float)line[e]->r;
            o.g = (float)line[e]->g;
            o.b = (float)line[e]->b;
            float alpha = (float)line[e]->a * scale;
            o.a = mark || alpha > 255.0f ? 255.0f : alpha;
        }
    }
}

// ONLINE: whether a whole trail is past the same side of the picture, or behind the eye. Many riders are at once.
bool out_of_sight(const port::gfx::ClipMap& cm, const BoardTrailInfoT& trail)
{
    unsigned sides = 31;
    for (int line = 0; line < 6; line++) {
        for (int k = 0; k < trail.stripLength; k++) {
            port::gfx::Vertex v;
            port::gfx::clip_apply(cm, trail.verts[line][(trail.startIndex + k) % 54].p, v);
            sides &= (v.x > v.w ? 1u : 0u) | (v.x < -v.w ? 2u : 0u) | (v.y > v.w ? 4u : 0u) | (v.y < -v.w ? 8u : 0u) |
                (v.w <= 0.0f ? 16u : 0u);
            if (sides == 0) return false;
        }
    }
    return true;
}

} // namespace

// The board trails, natively: retail's passes (RenderMultipleBoardTrails), with the GS registers it set between
// them as the port's draw state and flags. The trail is a groove whose walls (2-0, 0-3, 3-4, 4-1, 1-5: its profile)
// dip below the snow, so they are drawn through a hole made in the z buffer where the base ribbon (0-1, on the
// surface) can be seen:
//   1. the base ribbon writes alpha 0 (FRAME masked to alpha, z always, no z write);
//   2. again, depth tested (ZTST GEQUAL) with FBA: the alpha's top bit set where it is seen (here by writing the full
//      alpha: blending has no factor that sets it whatever the draw's own is);
//   3. again where that bit is set (DATE, DATM 1) at z 0 (the flattened screen scale), z always and written: the
//      z buffer is pushed to far there, the alpha back to 0;
//   4. the walls with their own alpha (blend mode 5), depth tested and written, with FBA (the fix-up layer is on): here
//      they are drawn once more for the mark alone, at the same depth;
//   5. the fix-up layer (cBoardTrail::m_DrawFixupLayer, on by default): the base ribbon with its own alpha where no
//      wall was drawn (DATE, DATM 0), depth tested and written.
// Every trail goes through each pass before the next, each over the first (overlay draws, graphics_record.cpp). As on the
// PS2 they come between the snow (layer 2) and what stands on it (4), so that boards and feet cover them.
void cPS2GraphicsMan::RenderMultipleBoardTrails(BoardTrailInfoT* trails, int count)
{
    SetDefaultDrawState();
    CurrentDrawState()->setDrawLayer(3);
    CurrentDrawState()->Unknown0[0] = (CurrentDrawState()->Unknown0[0] & ~0x3C0) | 0xC0;
    CurrentDrawState()->clearUnknownC();
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    CurrentDrawState()->alphaTestMode(0);
    CurrentDrawState()->alphaTestRef(0);
    SetTexture(getEffectTexMap(cBoardTrail::Texture()), 0);
    static const int kWalls[5][2] = {{2, 0}, {0, 3}, {3, 4}, {4, 1}, {1, 5}};
    bool fixup = cBoardTrail::DrawFixupLayer() != 0;
    // The course is drawn in at most seven flat pieces a side to a patch, but ridden on its curves, so in a dip the snow
    // that is drawn can be a little over the trail's crests, which are 8 cm high, and would hide a piece of the trail.
    const float kSnowOver = 15.0f;
    enum { kClear, kMark, kHole, kGroove, kGrooveMark, kFixup, kPasses };
    const port::gfx::ClipMap cm = port::gfx::clip_map(this);
    t4Matrix camera = GetView();
    camera.transposeInverse();
    const t4Vector eye = camera.getOffset();
    port::sys_vector<const BoardTrailInfoT*> seen;
    for (int t = 0; t < count; t++) {
        if (trails[t].stripLength >= 2 && !out_of_sight(cm, trails[t])) seen.push_back(&trails[t]);
    }
    for (int pass = 0; pass < kPasses; pass++) {
        if (pass == kGrooveMark && !fixup) {
            break;
        }
        const bool mark = pass == kMark || pass == kGrooveMark;
        const bool walls = pass == kGroove || pass == kGrooveMark;
        port::gfx::overlay_next = pass > 0;
        port::gfx::step_next = pass; // the two marks have the same state, with the hole and the walls between them
        // FRAME's mask (what writes only the alpha) as blend mode 3 (the colour kept, the alpha written).
        CurrentDrawState()->blendMode(pass == kGroove || pass == kFixup ? 5 : 3);
        CurrentDrawState()->depthTestMode(pass == kClear || pass == kHole ? 2 : 1);
        CurrentDrawState()->depthMaskMode(pass == kClear || mark ? 1 : 0);
        port::gfx::dest_alpha_next = pass == kHole ? 1 : pass == kFixup ? 2 : 0;
        for (const BoardTrailInfoT* one : seen) {
            const BoardTrailInfoT& trail = *one;
            if (pass <= kHole) {
                draw_ribbon(this, cm, eye, trail.verts[0], trail.verts[1], trail.startIndex, trail.stripLength, 54, 0.0f, 0.0f,
                            1.0f, pass == kHole, mark, mark ? kSnowOver : 0.0f);
            } else if (walls) {
                for (int w = 0; w < 5; w++) {
                    draw_ribbon(this, cm, eye, trail.verts[kWalls[w][0]], trail.verts[kWalls[w][1]], trail.startIndex,
                                trail.stripLength, 54, trail.alphaMultiplier, trail.alphaDelta, 1.0f, false, mark);
                }
            } else {
                draw_ribbon(this, cm, eye, trail.verts[0], trail.verts[1], trail.startIndex, trail.stripLength, 54,
                            trail.alphaMultiplier, trail.alphaDelta, 1.0f);
            }
        }
    }
    port::gfx::overlay_next = false;
    port::gfx::step_next = 0;
    port::gfx::dest_alpha_next = 0;
    CurrentDrawState()->clearUnknown0Bits6();
    CurrentDrawState()->clearUnknownC();
    SetDefaultDrawState();
}

// The board wake, natively: for each pair of neighbouring strips (seg, seg + 1), numLines lines of the ring of
// maxLines from currentLine as a textured triangle strip, the alpha tapering from taperStart by taperStep per line
// (SendWakeRibbon's VU1 program, 0x3A08, which keeps the taper between 0 and 1), in the draw state cBoardWakeFX::render set.
void cPS2GraphicsMan::RenderBoardWake(tBoardWakeVertex** verts, int numSegs, int currentLine, int maxLines,
                                      int numLines, float taperStart, float taperStep)
{
    CurrentDrawState()->Unknown0[0] = (CurrentDrawState()->Unknown0[0] & ~0x3C0) | 0xC0;
    CurrentDrawState()->UnknownC &= 0xC0000000;
    if (NetMatrixValid == 0) {
        ComputeNetMatrix();
    }
    const port::gfx::ClipMap cm = port::gfx::clip_map(this);
    for (int i = 0; i < numSegs - 1; i++) {
        draw_ribbon(this, cm, t4Vector(), reinterpret_cast<const tBxVertex*>(verts[i]), reinterpret_cast<const tBxVertex*>(verts[i + 1]),
                    currentLine, numLines, maxLines, taperStart, taperStep, 1.0f);
    }
    CurrentDrawState()->Unknown0[0] &= ~0x3C0;
    CurrentDrawState()->UnknownC &= 0xC0000000;
    SetDefaultDrawState();
}

// ---- projected textures and full-screen effects ---------------------------------------------------------------

void cPS2GraphicsMan::AddProjectiveTexture(const t4Vector& position, const t4Matrix& matrix1,
                                           const t4Matrix& matrix2, float value, int textureId)
{
    if (mNumShdw >= PORT_MAX_RIDERS + 8) {
        PORT_LOGW("renderer: too many projected textures");
        return;
    }
    mShdwRend[mNumShdw].mShdwProjPos = position;
    mShdwRend[mNumShdw].mShdwClipMat = matrix1;
    mShdwRend[mNumShdw].mShdwProjMat = matrix2;
    mShdwRend[mNumShdw].Value = value;
    mShdwRend[mNumShdw].mShdwTexID = textureId;
    mNumShdw++;
}

// Bit i is set when the box isn't clipped away by projected texture i's matrix.
unsigned int cPS2GraphicsMan::CheckProjectiveTexturesHits(const t4Vector& min, const t4Vector& max)
{
    unsigned int mask = 0;
    for (unsigned int i = 0; i < (unsigned int)mNumShdw; i++) {
        if (ClipBoundBox(min, max, mShdwRend[i].mShdwClipMat) != 1) {
            mask |= 1 << i;
        }
    }
    return mask;
}

// Slot 115: the view's copies of the depth fog, screen tint and light glow settings (CPU only, as retail).
void cPS2GraphicsMan::UpdateFullScreenEffects(int index)
{
    CopyFogSettings(index);
    SaveScreenTint(index);
    CopyGlowSettings(index);
}

// Slot 116: saves the view's screen matrix and scissor for the full-screen passes the frame runs after draw layers
// 6 and 9 (depth fog, then light glow and screen tint); DrawFrame hands them to the native renderer
// (QueueFullScreenPassesNative).
void cPS2GraphicsMan::RenderFullScreenEffects(int index)
{
    if (index < 0 || index >= 2) {
        NumPathEventsCur0 = index + 1;
        return;
    }
    SavedScreenMatrix[index] = ScreenMatrix;
    SavedScissor[index] = Scissor;
    NumPathEventsCur0 = index + 1;
}

// The native form of cPS2DeferManager::ProcessDS's full-screen passes for each view RenderFullScreenEffects saved:
// QueueDepthFogPass's settings and table range (BuildDepthFogTable's near and far indices), QueueScreenTintPass's
// colour and fill, and QueueGlowPass's light glow.
void port_queue_fullscreen_passes(cPS2GraphicsMan* gm)
{
    for (int index = 0; index < gm->NumPathEventsCur0 && index < 2; index++) {
        const tScissorRect& r = gm->SavedScissor[index];
        if (cDepthFog::m_Enable != 0) {
            if (cDepthFog::m_OverrideWP != 0) {
                gm->CopyFogSettings(index);
            }
            const cPS2GraphicsMan::tDepthFogState& fog = gm->DepthFogStates[index];
            if (!(fog.Density == 0.0f && fog.Exponent != 0)) {
                t4Vector nearPoint = gm->SavedScreenMatrix[index] * t4Vector(0.0f, 0.0f, fog.NearPlane, 1.0f);
                t4Vector farPoint = gm->SavedScreenMatrix[index] * t4Vector(0.0f, 0.0f, fog.FarPlane, 1.0f);
                nearPoint *= 1.0f / nearPoint.w;
                farPoint *= 1.0f / farPoint.w;
                port::gfx::FogPass pass;
                pass.rect[0] = r.X;
                pass.rect[1] = r.Y;
                pass.rect[2] = r.W;
                pass.rect[3] = r.H;
                pass.nearIndex = bracket(0, static_cast<int>(nearPoint.z) >> 8, 0xFF);
                pass.farIndex = bracket(0, static_cast<int>(farPoint.z) >> 8, 0xFF);
                pass.exponent = fog.Exponent;
                pass.density = fog.Density;
                // The table's colour bytes (R * 255, truncated).
                pass.colour[0] = (float)static_cast<int>(fog.Colour.R * 255.0f) / 255.0f;
                pass.colour[1] = (float)static_cast<int>(fog.Colour.G * 255.0f) / 255.0f;
                pass.colour[2] = (float)static_cast<int>(fog.Colour.B * 255.0f) / 255.0f;
                port::gfx::add_fog_pass(pass);
            }
        }
        // QueueGlowPass (after the depth fog, before the screen tint): the course's areas set its strengths.
        if (cLightGlow::m_Enable != 0 && !PORT_ENV_ONCE("SSX3AR_NO_GLOW")) {
            if (cLightGlow::m_OverrideWP != 0) {
                gm->CopyGlowSettings(index);
            }
            const cPS2GraphicsMan::tLightGlowState& glow = gm->LightGlowStates[index];
            port::gfx::GlowPass pass;
            pass.strength[0] = static_cast<int>(cLightGlow::m_PS2IntensityTex0 * 127.5f);
            pass.strength[1] = static_cast<int>(cLightGlow::m_PS2IntensityTex1 * 127.5f);
            pass.strength[2] = static_cast<int>(glow.IntensityTex2 * 127.5f);
            pass.strength[3] = static_cast<int>(glow.IntensityTex3 * 127.5f);
            if (pass.strength[0] != 0 || pass.strength[1] != 0 || pass.strength[2] != 0 || pass.strength[3] != 0) {
                pass.rect[0] = r.X;
                pass.rect[1] = r.Y;
                pass.rect[2] = r.W;
                pass.rect[3] = r.H;
                pass.size = 1 << cLightGlow::m_PS2CaptureSize;
                // QueueOffsetBlur's grey is the intensity over the taps, truncated.
                pass.captureGrey = static_cast<int>(glow.FrameSrcScale * 127.5f);
                pass.threshold = static_cast<int>(glow.MinIntensity * 127.5f);
                pass.thresholdFix = static_cast<int>(cLightGlow::m_PS2ModIntensity * 127.5f);
                pass.tapGrey = static_cast<int>(glow.CopyIntensity * 127.5f / 4.0f);
                pass.jitter = static_cast<int>(cLightGlow::m_PS2JitterTex * 16.0f);
                pass.frameFix = static_cast<int>(glow.FrameDstScale * 127.5f);
                port::gfx::add_glow_pass(pass);
            }
        }
        if (cScreenTint::Enable() != 0) {
            if (cScreenTint::OverrideWP() != 0) {
                gm->SaveScreenTint(index);
            }
            const cPS2GraphicsMan::tScreenTintState& t = gm->ScreenTintStates[index];
            if (!(t.ColourR == 1.0f && t.ColourG == 1.0f && t.ColourB == 1.0f && t.FillR == 0.0f &&
                  t.FillG == 0.0f && t.FillB == 0.0f)) {
                port::gfx::TintPass pass;
                pass.rect[0] = r.X;
                pass.rect[1] = r.Y;
                pass.rect[2] = r.W;
                pass.rect[3] = r.H;
                // DrawScreenTintPass: the frame modulated by the colour bytes (x 127.5, 128 = 1.0), then the fill
                // bytes (x 127.5) added when any is above zero.
                const float colour[3] = {t.ColourR, t.ColourG, t.ColourB};
                const float fill[3] = {t.FillR, t.FillG, t.FillB};
                bool anyFill = false;
                for (int k = 0; k < 3; k++) {
                    pass.scale[k] = (float)static_cast<int>(colour[k] * 127.5f) / 128.0f;
                    int f = static_cast<int>(fill[k] * 127.5f);
                    pass.add[k] = (float)f / 255.0f;
                    anyFill = anyFill || f > 0;
                }
                if (!anyFill) {
                    pass.add[0] = pass.add[1] = pass.add[2] = 0.0f;
                }
                port::gfx::add_tint_pass(pass);
            }
        }
    }
}

} // namespace ssx::online::ssx3::game
