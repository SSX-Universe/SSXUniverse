// Copied from SSX 3 (the decomp's src/world/chunkresolve.cpp).
#include "common.h"
#include "eamath.h"
#include "world/chunkresolve.h"
#include "object/spline3d.h"
#include "world/worldinterface.h"
#include "world/worldcache.h"
#include "outside.h"
#include "intersect/tree.h"
#include "intersect/nash.h"
#include "render/graphicsman.h"
#include "worldpainter/worldpainterman.h"
#include "world/wscriptcache.h"
#include "main/occlude.h"
#include "port/chain_check.h" // ONLINE
#include "visualfx/avalanche.h"

namespace ssx::online::ssx3::game {

// Sets up the one shared collision record that instances without their own use.
cChunkResolve::cChunkResolve()
{
    mp_World = 0;

    static tInstCollideRecord dummy;
    m_pDummyCollideRecord = &dummy.Collide;
    MEM_fill(&dummy, 0, sizeof(dummy));
    // The shared record's script id (retail stores it through its own data label, D_00508F58 = dummy + 8).
    dummy.Collide.InstanceScriptId.m_ID = 0xFFFFFFFF;
    *reinterpret_cast<int*>(&dummy.Collide.CollideModel) = -1;
    dummy.Collide.Method = 0;
    for (int i = 0; i < 24; i++) {
        dummy.Mesh[i].Mass = 1000.0f;
        dummy.Mesh[i].Elasticity = 0.5f;
        dummy.Mesh[i].Flags = 0;
        dummy.Mesh[i].SurfaceType = -1;
    }
    dummy.Collide.InitFlags |= 1;
    dummy.Collide.InitFlags &= ~4u;
    dummy.Collide.InitFlags |= 2;
    dummy.Collide.InitFlags <<= 16;
}

bool cChunkResolve::resolveModel(tModelRecord* model)
{
    model->m_MeshHeirarchy += ps2_ptr_cast<int>(model);
    model->m_MaterialBlock += ps2_ptr_cast<int>(model);
    resolveModelHeirarchy(model);
    return true;
}

// Resolves each node's mesh, animation and matrix; the meshes are offsets from the start of the model.
bool cChunkResolve::resolveModelHeirarchy(tModelRecord* model)
{
    int numMeshes = model->m_iNumMeshes;
    tMeshHeirarchyRecord* node = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    for (int i = 0; i < numMeshes; i++, node++) {
        if (node->m_Mesh.m_iMesh != 0) {
            node->m_Mesh.m_iMesh += ps2_ptr_cast<int>(model);
            resolveMesh(node->m_Mesh.m_pMesh, model);
        }
        if (node->m_MeshMatrix.m_uiMatrix == 0xFFFFFFFF) {
            node->m_MeshMatrix.m_pMatrix = &t4Matrix::Identity;
        } else {
            node->m_MeshMatrix.m_uiMatrix += ps2_ptr_cast<int>(model);
        }
        if (node->m_MeshAnim.m_iAnim != 0) {
            node->m_MeshAnim.m_iAnim += ps2_ptr_cast<int>(model);
            resolveAnimation(node->m_MeshAnim.m_pAnim, model);
        }
    }
    return true;
}

// The context list and each of its contexts are stored as offsets from the start of the model.
bool cChunkResolve::resolveMesh(tMeshRecord* mesh, tModelRecord* model)
{
    mesh->m_iContexts += ps2_ptr_cast<int>(model);
    tMeshContextID* context = mesh->m_pContexts;
    for (int i = 0; i < mesh->m_iNumContexts; i++) {
        context->m_iContext += ps2_ptr_cast<int>(model);
        resolveMeshContext(context->m_pContext, model);
        context++;
    }
    return true;
}

bool cChunkResolve::resolveParticleModel(tParticleModelRecord* model)
{
    model->m_ParticleMeshHeirarchy.m_iMeshHeirarchy += ps2_ptr_cast<int>(model);
    resolveParticleModelHeirarchy(model);
    return true;
}

// Resolves each node of the hierarchy; a node without its own matrix gets the identity.
bool cChunkResolve::resolveParticleModelHeirarchy(tParticleModelRecord* model)
{
    int numMeshes = model->m_iNumParticleMeshes;
    tParticleMeshHeirarchyRecord* node = model->m_ParticleMeshHeirarchy.m_pMeshHeirarchy;
    for (int i = 0; i < numMeshes; i++, node++) {
        if (node->m_ParticleMesh.m_iParticleMesh != 0) {
            node->m_ParticleMesh.m_iParticleMesh += ps2_ptr_cast<int>(model);
            resolveParticleMesh(node->m_ParticleMesh.m_pParticleMesh);
        }
        if (node->m_ParticleMeshMatrix.m_uiMatrix == 0xFFFFFFFF) {
            node->m_ParticleMeshMatrix.m_pMatrix = &t4Matrix::Identity;
        } else {
            node->m_ParticleMeshMatrix.m_uiMatrix += ps2_ptr_cast<int>(model);
        }
        if (node->m_ParticleMeshAnim.m_iAnim != 0) {
            node->m_ParticleMeshAnim.m_iAnim += ps2_ptr_cast<int>(model);
            resolveAnimation(node->m_ParticleMeshAnim.m_pAnim, 0);
        }
    }
    return true;
}

// The volume list is stored as an offset from the start of the mesh record.
bool cChunkResolve::resolveParticleMesh(tParticleMeshRecord* mesh)
{
    mesh->m_ParticleVolumes.m_iVolume += ps2_ptr_cast<int>(mesh);
    return true;
}

// Swaps the instance's model ID for the loaded particle model.
bool cChunkResolve::resolveParticleInstance(tParticleInstanceRecord* instance)
{
    instance->m_pModel = mp_World->getParticleModelResource(instance->m_ModelRID);
    instance->m_pInstanceAudio = 0;
    return true;
}

bool cChunkResolve::resolveMaterial(tMaterialRecord* material)
{
    if (material->m_TextureFlip.m_iTextureFlip == -1)
    {
        material->m_TextureFlip.m_pTextureFlip = 0;
    }
    else
    {
        material->m_TextureFlip.m_pTextureFlip = (tTextureFlipRecord*)(material + 1);
    }
    return true;
}

bool cChunkResolve::resolveMaterialBlocks(int count, tMaterialBlockRecord* blocks)
{
    for (int i = 0; i < count; i++) {
        tMaterialID* material = blocks->m_Materials;
        for (int j = 0; j < blocks->m_iNumMaterials; j++, material++) {
            tResourceID id;
            id.m_ID = material->m_uiID;
            material->m_pMaterial = mp_World->getMaterialResource(id);
        }
        blocks = reinterpret_cast<tMaterialBlockRecord*>(&blocks->m_Materials[blocks->m_iNumMaterials]);
    }
    return true;
}

// The channel list and each of its channels are stored as offsets from the start of the chunk.
bool cChunkResolve::resolveAnimation(tAnimRecord* anim, void* base)
{
    anim->m_iChannels += ps2_ptr_cast<int>(base);
    tChannelID* channel = anim->m_pChannels;
    for (int i = 0; i < anim->m_NumChannels; i++) {
        channel->m_iChannel += ps2_ptr_cast<int>(base);
        resolveChannel(channel->m_pChannel, base);
        channel++;
    }
    return true;
}

// The segment list is stored as an offset from the start of the chunk.
bool cChunkResolve::resolveChannel(tChannelRecord* channel, void* base)
{
    channel->m_Segments.m_iSegment += ps2_ptr_cast<int>(base);
    return true;
}

// Swaps the instance's model ID for the loaded model and takes its material block.
bool cChunkResolve::resolveInstance(tInstanceRecord* instance)
{
    instance->m_pModel = mp_World->getModelResource(instance->m_ModelID);
    instance->m_MaterialBlock = instance->m_pModel->m_MaterialBlock;
    instance->m_pInstanceAudio = 0;
    return true;
}

// The segments follow the record. A link that isn't -1 becomes the neighbouring segment (wrapping at both ends).
bool cChunkResolve::resolveSpline(tSplineRecord* spline)
{
    cSplineSegment* segments = reinterpret_cast<cSplineSegment*>(spline + 1);
    spline->mpStartSegment = segments;
    int previous = spline->mNumSegments - 1;
    int next = 1;
    for (int i = 0; i < spline->mNumSegments; i++) {
        if (ps2_ptr_cast<int>(segments[i].mpPrevious) != -1) {
            segments[i].mpPrevious = &segments[previous];
        } else {
            segments[i].mpPrevious = 0;
        }
        if (ps2_ptr_cast<int>(segments[i].mpNext) != -1) {
            segments[i].mpNext = &segments[next];
        } else {
            segments[i].mpNext = 0;
        }
        previous++;
        if (previous >= spline->mNumSegments) {
            previous = 0;
        }
        next++;
        if (next >= spline->mNumSegments) {
            next = 0;
        }
        segments[i].mpSpline = spline;
    }
    return true;
}

// Turns the record's offsets into pointers (-1 for none), then builds the mesh list of its collision method:
// sphere trees are read from the data, polygon meshes are resolved in place.
bool cChunkResolve::resolveCollideModel(tResourceID id, tCollideModelRecord* model)
{
    if (model->Unknown4Offset == -1) {
        model->Unknown4Offset = 0;
    } else {
        model->Unknown4Offset = ps2_ptr_cast<int>(model) + model->Unknown4Offset;
    }
    if (model->Unknown8Offset == -1) {
        model->Unknown8Offset = 0;
    } else {
        model->Unknown8Offset = ps2_ptr_cast<int>(model) + model->Unknown8Offset;
    }
    if (model->UnknownCOffset == -1) {
        model->UnknownCOffset = 0;
    } else {
        model->UnknownCOffset = ps2_ptr_cast<int>(model) + model->UnknownCOffset;
    }
    if (model->m_usMethod == 3) {
        tSphTreeList* list = model->m_pSphTreeList;
        list->init();
        list->NumMesh = model->m_usNumMesh;
        list->MeshTree = static_cast<bxSphereTree*>(model->UnknownC.get()); // PORT: .get() (ptr32)
        for (int i = 0; i < list->NumMesh; i++) {
            list->MeshTree[i].init();
        }
        unsigned char* data = model->Unknown4;
        for (int j = 0; j < list->NumMesh; j++) {
            data += list->MeshTree[j].Load(data, id.m_ID);
        }
    } else if (model->m_usMethod == 1) {
        tPolyModelList* list = model->m_pPolyModelList;
        list->init();
        list->NumMesh = model->m_usNumMesh;
        list->MeshPolyModel = static_cast<ps2::ptr32<tPolyModelMesh>*>(model->UnknownC.get()); // PORT: a table of 4-byte pointers (ptr32)
        tPolyModelMesh* mesh = reinterpret_cast<tPolyModelMesh*>(model->Unknown4.get()); // PORT: .get() (ptr32)
        for (int i = 0; i < list->NumMesh; i++) {
            list->MeshPolyModel[i] = mesh;
            char* base = reinterpret_cast<char*>(mesh);
            mesh->Face = reinterpret_cast<unsigned char*>(base + ps2_ptr_cast<int>(mesh->Face));
            mesh->Boxes = reinterpret_cast<tPolyBoundBox*>(base + ps2_ptr_cast<int>(mesh->Boxes));
            mesh->Vertex = reinterpret_cast<t4Vector*>(base + ps2_ptr_cast<int>(mesh->Vertex));
            mesh->Normal = reinterpret_cast<t4Vector*>(base + ps2_ptr_cast<int>(mesh->Normal));
            mesh = reinterpret_cast<tPolyModelMesh*>(mesh->Normal + mesh->NumFaces);
        }
    }
    return true;
}

// Gives the halo its bounding box from its radius.
bool cChunkResolve::resolveHalo(tHaloRecord* halo)
{
    float radius = cWorldInterface::getHaloRadius(halo->m_iFlags & 0x70);
    halo->m_fvMin.x = halo->m_fvWorldPos.x - radius;
    halo->m_fvMin.y = halo->m_fvWorldPos.y - radius;
    halo->m_fvMin.z = halo->m_fvWorldPos.z - radius;
    halo->m_fvMax.x = halo->m_fvWorldPos.x + radius;
    halo->m_fvMax.y = halo->m_fvWorldPos.y + radius;
    halo->m_fvMax.z = halo->m_fvWorldPos.z + radius;
    halo->m_fOcclude[0] = 0.0f;
    halo->m_fOcclude[1] = 0.0f;
    return true;
}

// Only spot and point lights are used; their range is capped.
bool cChunkResolve::resolveLight(tLightRecord* light)
{
    const float maxDistance = 5000.0f;
    if (light->m_iFlags & 0x100)
    {
        return false;
    }
    switch (light->m_eLightType)
    {
    case eNEWLight_Spot:
    case eNEWLight_Point:
        if (light->m_fMaxDistance > maxDistance)
        {
            light->m_fMaxDistance = maxDistance;
        }
        return true;
    }
    return false;
}

bool cChunkResolve::unresolveLight(tLightRecord* light)
{
    if (light->m_iFlags & 0x100)
    {
        return false;
    }
    switch (light->m_eLightType)
    {
    case eNEWLight_Spot:
    case eNEWLight_Point:
        return true;
    }
    return false;
}

float cChunkResolve::calcMaxLightDistance(float threshold, tLightRecord* light)
{
    float x = (light->m_fIntensity * light->m_fRGBIntensity) / threshold;
    switch (light->m_cDecayRate) {
    case 1:
        return x * 100.0f;
    case 2:
        return EA::Math::fSqrt(x) * 100.0f;
    case 3: {
        float third = 1.0f / 3.0f;
        float logX = EA::Math::fLog(x);
        return EA::Math::fExp(logX * third) * 100.0f;
    }
    }
    return 10000000.0f;
}

cChunkResolve* cChunkResolve::construct()
{
    return new cPS2ChunkResolve;
}

cPS2ChunkResolve::~cPS2ChunkResolve()
{
    purge();
}

// Vtable slot 2 (cChunkResolve::init). Takes the world and keeps the nash and the world's count of stream data
// type 9 resources.
void cPS2ChunkResolve::init(nash::Nash* nash)
{
    cWorld* world = cWorld::m_pTheWorld;
    mp_Nash = nash;
    mp_World = world;
    m_iNumImages = world->m_pWorldCache->mp_DataHeader->m_iTable[9];
}

void cPS2ChunkResolve::purge() {}

// Resolves one streamed resource by its type, adds the placed ones to the octree and hands the rest to their
// owners.
char* cPS2ChunkResolve::resolve(eBxStreamDataType type, tResourceID id, char* data)
{
    port::gChunksChanged++; // ONLINE: for the models read from there (port/chain_check.h)
    switch (type) {
    case kBxStreamData_Patch: {
        tPatchRecord* patch = reinterpret_cast<tPatchRecord*>(data);
        patch->m_sTextures[1] += m_iNumImages;
        tBoundBox box(patch->m_fvMin, patch->m_fvMax);
        mp_Nash->addnode(nash::kNodeType1, reinterpret_cast<nash::Node*>(patch), box);
        break;
    }
    case kBxStreamData_Image:
        GrMan->AddTexture(reinterpret_cast<const SHAPE*>(data), "strm_tex", GM_TEXTYPE_DYNAMIC, false,
                               id.m_Index);
        break;
    case kBxStreamData_LightPage:
        GrMan->AddTexture(reinterpret_cast<const SHAPE*>(data), "strm_lpg", GM_TEXTYPE_DYNAMIC, false,
                               id.m_Index + m_iNumImages);
        break;
    case kBxStreamData_Instance: {
        tInstanceRecord* instance = reinterpret_cast<tInstanceRecord*>(data);
        resolveInstance(instance);
        onlineResolve(type, id, data); // ONLINE
        tBoundBox box(instance->m_fvMin, instance->m_fvMax);
        mp_Nash->addnode(nash::instance, reinterpret_cast<nash::Node*>(instance), box);
        break;
    }
    case kBxStreamData_Model:
        resolveModel(reinterpret_cast<tModelRecord*>(data));
        break;
    case kBxStreamData_Material:
        resolveMaterial(reinterpret_cast<tMaterialRecord*>(data));
        break;
    case kBxStreamData_RealTimeLight: {
        tLightRecord* light = reinterpret_cast<tLightRecord*>(data);
        if (resolveLight(light)) {
            light->m_iIntersect[2] = 6;
            tBoundBox box(light->m_fvMin, light->m_fvMax);
            mp_Nash->addnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(light), box);
        }
        break;
    }
    case kBxStreamData_HaloLight: {
        tHaloRecord* halo = reinterpret_cast<tHaloRecord*>(data);
        resolveHalo(halo);
        halo->m_iIntersect[2] = 8;
        tBoundBox box(halo->m_fvMin, halo->m_fvMax);
        mp_Nash->addnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(halo), box);
        break;
    }
    case kBxStreamData_Spline: {
        tSplineRecord* spline = reinterpret_cast<tSplineRecord*>(data);
        resolveSpline(spline);
        cSplineSegment* segment = spline->mpStartSegment;
        for (int i = 0; i < spline->mNumSegments; i++) {
            reinterpret_cast<tSplineSegmentRecord*>(segment)->m_iIntersect[2] = 1;
            tBoundBox box(segment->mBoxMin, segment->mBoxMax);
            mp_Nash->addnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(segment), box);
            segment = segment->mpNext;
        }
        break;
    }
    case kBxStreamData_ParticleInstance: {
        tParticleInstanceRecord* particle = reinterpret_cast<tParticleInstanceRecord*>(data);
        resolveParticleInstance(particle);
        particle->m_iIntersect[2] = 7;
        tBoundBox box(particle->m_fvMin, particle->m_fvMax);
        mp_Nash->addnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(particle), box);
        break;
    }
    case kBxStreamData_ParticleModel:
        resolveParticleModel(reinterpret_cast<tParticleModelRecord*>(data));
        break;
    case kBxStreamData_CollideModel:
        resolveCollideModel(id, reinterpret_cast<tCollideModelRecord*>(data));
        break;
    case kBxStreamData_IcePick:
        onlineResolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_CameraFile:
        onlineResolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_WorldPainter:
        if (cWorld::m_pTheWorld) {
            cWorld::m_pTheWorld->m_pWorldPainterMan->load(id.m_Section, reinterpret_cast<tWPHeader*>(data));
        }
        break;
    case kBxStreamData_ColdSpell:
        if (cWorld::m_pTheWorld) {
            cWorld::m_pTheWorld->getWScriptCache()->load(id.m_Section, reinterpret_cast<tScriptFileHeader*>(data));
            onlineResolve(type, id, data); // ONLINE: the scripts of the section
        }
        break;
    case kBxStreamData_NISTable:
        onlineResolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_AudioBank:
        onlineResolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_Mission:
        onlineResolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_Radar:
        onlineResolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_VisCurtain:
        getOcclusionMan()->addVisCurtain(reinterpret_cast<tVisCurtainRecord*>(data));
        break;
    case kBxStreamData_AIPath:
        onlineResolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_Avalanche:
        cAvalanche::m_keepsAll ? cAvalanche::resolveSection(id.m_Section, data) : cAvalanche::resolve(data); // ONLINE
        cAvalanche::m_fileSection = static_cast<int>(id.m_Section);                                                   // ONLINE
        break;
    }
    return data;
}

// Takes one streamed resource back out: removes the placed ones from the octree and tells the owners of the
// rest to drop them.
char* cPS2ChunkResolve::unresolve(eBxStreamDataType type, tResourceID id, char* data)
{
    port::gChunksChanged++; // ONLINE
    switch (type) {
    case kBxStreamData_Patch: {
        tPatchRecord* patch = reinterpret_cast<tPatchRecord*>(data);
        tBoundBox box(patch->m_fvMin, patch->m_fvMax);
        mp_Nash->remnode(nash::kNodeType1, reinterpret_cast<nash::Node*>(patch), box);
        break;
    }
    case kBxStreamData_Image:
        GrMan->RemoveTexture(id.m_Index);
        break;
    case kBxStreamData_LightPage:
        GrMan->RemoveTexture(id.m_Index + m_iNumImages);
        break;
    case kBxStreamData_Instance: {
        tInstanceRecord* instance = reinterpret_cast<tInstanceRecord*>(data);
        onlineUnresolve(type, id, data); // ONLINE
        tBoundBox box(instance->m_fvMin, instance->m_fvMax);
        mp_Nash->remnode(nash::instance, reinterpret_cast<nash::Node*>(instance), box);
        break;
    }
    case kBxStreamData_Spline: {
        tSplineRecord* spline = reinterpret_cast<tSplineRecord*>(data);
        cSplineSegment* segment = spline->mpStartSegment;
        for (int i = 0; i < spline->mNumSegments; i++) {
            int kind = 1; // the octree object kind of a spline segment
            reinterpret_cast<tSplineSegmentRecord*>(segment)->m_iIntersect[2] = kind;
            tBoundBox box(segment->mBoxMin, segment->mBoxMax);
            mp_Nash->remnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(segment), box);
            segment = segment->mpNext;
        }
        break;
    }
    case kBxStreamData_RealTimeLight: {
        tLightRecord* light = reinterpret_cast<tLightRecord*>(data);
        if (unresolveLight(light)) {
            light->m_iIntersect[2] = 6;
            tBoundBox box(light->m_fvMin, light->m_fvMax);
            mp_Nash->remnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(light), box);
        }
        break;
    }
    case kBxStreamData_HaloLight: {
        tHaloRecord* halo = reinterpret_cast<tHaloRecord*>(data);
        halo->m_iIntersect[2] = 8;
        tBoundBox box(halo->m_fvMin, halo->m_fvMax);
        mp_Nash->remnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(halo), box);
        break;
    }
    case kBxStreamData_ParticleInstance: {
        tParticleInstanceRecord* particle = reinterpret_cast<tParticleInstanceRecord*>(data);
        particle->m_iIntersect[2] = 7;
        tBoundBox box(particle->m_fvMin, particle->m_fvMax);
        mp_Nash->remnode(nash::kNodeType2, reinterpret_cast<nash::Node*>(particle), box);
        break;
    }
    case kBxStreamData_IcePick:
        onlineUnresolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_CameraFile:
        onlineUnresolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_WorldPainter:
        if (cWorld::m_pTheWorld) {
            cWorld::m_pTheWorld->m_pWorldPainterMan->getWPSection(id.m_Section)->unload();
        }
        break;
    case kBxStreamData_NISTable:
        onlineUnresolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_AudioBank:
        onlineUnresolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_Mission:
        onlineUnresolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_Radar:
        onlineUnresolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_VisCurtain:
        getOcclusionMan()->removeVisCurtain(reinterpret_cast<tVisCurtainRecord*>(data));
        break;
    case kBxStreamData_AIPath:
        onlineUnresolve(type, id, data); // ONLINE
        break;
    case kBxStreamData_Avalanche:
        cAvalanche::m_keepsAll ? cAvalanche::unresolveSection(id.m_Section) : cAvalanche::reset(); // ONLINE
        break;
    case kBxStreamData_Material:
    case kBxStreamData_Model:
    case kBxStreamData_ParticleModel:
    case kBxStreamData_CollideModel:
    case kBxStreamData_ColdSpell:
        break;
    }
    return data;
}

extern const char D_00495210[] = "";

} // namespace ssx::online::ssx3::game
