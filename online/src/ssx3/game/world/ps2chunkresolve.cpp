// Copied from SSX 3 (the decomp's src/world/ps2chunkresolve.cpp).
#include "common.h"
#include "world/chunkresolve.h"
#include "world/worldinterface.h"
#include "world/worldcache.h"

namespace ssx::online::ssx3::game {

bool cPS2ChunkResolve::resolveModel(tModelRecord* model)
{
    model->m_MeshHeirarchy += ps2_ptr_cast<int>(model);
    model->m_MaterialBlock += ps2_ptr_cast<int>(model);
    tMaterialBlockRecord* block = ps2_ptr_cast<tMaterialBlockRecord*>(model->m_MaterialBlock);
    tMaterialID* material = block->m_Materials;
    for (int i = 0; i < block->m_iNumMaterials; i++, material++) {
        tResourceID id;
        id.m_ID = material->m_uiID;
        material->m_pMaterial = mp_World->getMaterialResource(id);
    }
    resolveModelHeirarchy(model);
    relocateModel(model);
    return true;
}

bool cPS2ChunkResolve::relocateModel(tModelRecord* model)
{
    model->m_iPacketData += ps2_ptr_cast<int>(model);
    resolveModelChains(model);
    return true;
}

bool cPS2ChunkResolve::resolveModelChains(tModelRecord* model)
{
    int numMeshes = model->m_iNumMeshes;
    tMeshHeirarchyRecord* node = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    for (int i = 0; i < numMeshes; i++, node++) {
        if (node->m_Mesh.m_iMesh != 0) {
            resolveMeshChains(node->m_Mesh.m_pMesh, model);
        }
    }
    return true;
}

bool cPS2ChunkResolve::resolveMeshChains(tMeshRecord* mesh, tModelRecord* model)
{
    tMeshContextID* context = mesh->m_pContexts;
    for (int i = 0; i < mesh->m_iNumContexts; i++) {
        resolveContextChain(context->m_pContext, model, i);
        context++;
    }
    return true;
}

// VU1 microprogram entry points (VU memory addresses) and the shared packets func_003AD290 builds.
extern char D_2270[];
extern char D_22C8[];
extern tMscalPacket gChunkResolveTagA;
extern tMscalPacket gChunkResolveTagB;
extern tMscalPacket gChunkResolveTagC;

// A ref tag for one quadword of a shared packet.
#define DMA_REF_PACKET(packet) ((static_cast<uint64_t>(ps2_ptr_cast<unsigned int>(&packet)) << 32) | (DMA_TAG_REF | 1))

// Resolves a mesh context's chain like resolveChain. A context with the flags, or a tag with bit 31 set,
// also gets ref tags to the shared packets written in before the end of the chain.
bool cPS2ChunkResolve::resolveContextChain(tMeshContextRecord* context, tModelRecord* model, int index)
{
    bool done = false;
    bool first = true;
    bool extra = false;
    if (context->m_iFlags & 0x60000) {
        extra = true;
    }
    tDmaTagVif* chain = ps2_ptr_cast<tDmaTagVif*>(context->m_iPacketData + model->m_iPacketData);
    int64_t tag;
    do {
        tag = chain->Dword[0];
        switch (static_cast<int>((tag << 4) >> 32) & 7) {
        case 3: {
            if (chain->Word[1] & 0x80000000) {
                extra = true;
                chain->Word[1] &= 0x7FFFFFFF;
            }
            chain->Word[1] = model->m_iPacketData + chain->Word[1];
            chain++;
            tag = chain->Dword[0];
            int* address = &chain->Word[1];
            *address = model->m_iPacketData + *address;
            chain++;
            int count = static_cast<int>(tag) & 0xFFFF;
            tDmaTagVif* last = ps2_ptr_cast<tDmaTagVif*>(*address);
            count--;
            last += count;
            if (first) {
                last->Word[2] = (ps2_ptr_cast<unsigned int>(D_2270) >> 3) | 0x14000000;
            } else {
                last->Word[2] = (ps2_ptr_cast<unsigned int>(D_22C8) >> 3) | 0x14000000;
            }
            if (extra) {
                if ((static_cast<int>((chain[1].Dword[0] << 4) >> 32) & 7) == 6) {
                    chain[0].Dword[1] = 0;
                    chain[0].Dword[0] = DMA_REF_PACKET(gChunkResolveTagA);
                    if (first) {
                        chain[1].Dword[0] = DMA_REF_PACKET(gChunkResolveTagB);
                        chain[1].Dword[1] = 0;
                    } else {
                        chain[1].Dword[0] = DMA_REF_PACKET(gChunkResolveTagC);
                        chain[1].Dword[1] = 0;
                    }
                    chain[2].Dword[0] = DMA_TAG_RET;
                    chain[2].Dword[1] = 0;
                } else {
                    if (chain->Word[1] & 0x80000000) {
                        extra = true;
                        chain->Word[1] &= 0x7FFFFFFF;
                    }
                    chain->Word[1] = model->m_iPacketData + chain->Word[1];
                    chain++;
                    tag = chain->Dword[0];
                    address = &chain->Word[1];
                    *address = model->m_iPacketData + *address;
                    chain++;
                    count = static_cast<int>(tag) & 0xFFFF;
                    last = ps2_ptr_cast<tDmaTagVif*>(*address);
                    count--;
                    last += count;
                    last->Word[2] = (ps2_ptr_cast<unsigned int>(D_22C8) >> 3) | 0x14000000;
                    if (first) {
                        chain[0].Dword[0] = DMA_REF_PACKET(gChunkResolveTagB);
                    } else {
                        chain[0].Dword[0] = DMA_REF_PACKET(gChunkResolveTagC);
                    }
                    chain[0].Dword[1] = 0;
                    chain[1].Dword[0] = DMA_REF_PACKET(gChunkResolveTagC);
                    chain[1].Dword[1] = 0;
                }
                chain += 2;
            }
            first = false;
            break;
        }
        case 6:
            chain++;
            done = true;
            break;
        }
    } while (!done);
    return true;
}

// Like cChunkResolve::resolveInstance, and also gives the instance the dummy collide record and its flags.
bool cPS2ChunkResolve::resolveInstance(tInstanceRecord* instance)
{
    instance->m_pModel = mp_World->getModelResource(instance->m_ModelID);
    instance->m_MaterialBlock = instance->m_pModel->m_MaterialBlock;
    instance->m_pInstanceAudio = 0;
    instance->m_pCollideRecord = m_pDummyCollideRecord;
    instance->m_iFlags = m_pDummyCollideRecord->InitFlags;
    instance->m_iFlags &= 0xFFFF0000;
    instance->m_iFlags |= instance->m_iFlags >> 16;
    instance->m_iFlags |= 2;
    resolveInstanceChains(instance);
    return true;
}

// Resolves the instance's own packet data, one chain for each mesh context of its model.
bool cPS2ChunkResolve::resolveInstanceChains(tInstanceRecord* instance)
{
    instance->m_iPacketData += ps2_ptr_cast<int>(instance);
    tModelRecord* model = instance->m_pModel;
    tDmaTagVif* chain = ps2_ptr_cast<tDmaTagVif*>(instance->m_iPacketData);
    int numMeshes = model->m_iNumMeshes;
    tMeshHeirarchyRecord* node = ps2_ptr_cast<tMeshHeirarchyRecord*>(model->m_MeshHeirarchy);
    for (int i = 0; i < numMeshes; i++, node++) {
        tMeshRecord* mesh = node->m_Mesh.m_pMesh;
        if (mesh != 0) {
            for (int j = 0; j < mesh->m_iNumContexts; j++) {
                chain = resolveInstanceChain(instance, model, chain);
            }
        }
    }
    return true;
}

// VU1 microprogram entry points (VU memory addresses).
extern char D_2320[];
extern char D_2358[];

// Resolves one chain: each pair of ref tags gets real addresses, and the second block's last quadword gets
// the MSCAL that starts its microprogram. Returns the end of the chain.
tDmaTagVif* cPS2ChunkResolve::resolveChain(tInstanceRecord* instance, tModelRecord* model,
                                                tDmaTagVif* chain)
{
    bool done = false;
    bool first = true;
    int64_t tag;
    do {
        tag = chain->Dword[0];
        switch (static_cast<int>((tag << 4) >> 32) & 7) {
        case 3: {
            chain->Word[1] = model->m_iPacketData + chain->Word[1];
            chain++;
            tag = chain->Dword[0];
            int* address = &chain->Word[1];
            *address = model->m_iPacketData + *address;
            chain++;
            int count = static_cast<int>(tag) & 0xFFFF;
            tDmaTagVif* last = ps2_ptr_cast<tDmaTagVif*>(*address);
            count--;
            last += count;
            if (first) {
                last->Word[2] = (ps2_ptr_cast<unsigned int>(D_2320) >> 3) | 0x14000000;
                first = false;
            } else {
                last->Word[2] = (ps2_ptr_cast<unsigned int>(D_2358) >> 3) | 0x14000000;
            }
            break;
        }
        case 6:
            chain++;
            done = true;
            break;
        }
    } while (!done);
    return chain;
}

// The instance's version of the chain: the second block of each pair is in the packet data of the instance.
tDmaTagVif* cPS2ChunkResolve::resolveInstanceChain(tInstanceRecord* instance, tModelRecord* model,
                                                tDmaTagVif* chain)
{
    bool done = false;
    bool first = true;
    int64_t tag;
    do {
        tag = chain->Dword[0];
        switch (static_cast<int>((tag << 4) >> 32) & 7) {
        case 3: {
            bool extra = false;
            if (chain->Word[1] & 0x80000000) {
                extra = true;
                chain->Word[1] &= 0x7FFFFFFF;
            }
            chain->Word[1] = model->m_iPacketData + chain->Word[1];
            chain++;
            tag = chain->Dword[0];
            int* address = &chain->Word[1];
            *address = instance->m_iPacketData + *address;
            chain++;
            int count = static_cast<int>(tag) & 0xFFFF;
            tDmaTagVif* last = ps2_ptr_cast<tDmaTagVif*>(*address);
            int index = count - 1;
            last += index;
            if (first) {
                last->Word[2] = (ps2_ptr_cast<unsigned int>(D_2270) >> 3) | 0x14000000;
            } else {
                last->Word[2] = (ps2_ptr_cast<unsigned int>(D_22C8) >> 3) | 0x14000000;
            }
            if (extra) {
                if ((static_cast<int>((chain[1].Dword[0] << 4) >> 32) & 7) == 6) {
                    tag = chain->Dword[0];
                    unsigned int block = model->m_iPacketData + chain->Word[1];
                    count = static_cast<int>(tag) & 0xFFFF;
                    last = ps2_ptr_cast<tDmaTagVif*>(block);
                    int blockIndex = count - 1;
                    last += blockIndex;
                    if (first) {
                        last->Word[2] = (ps2_ptr_cast<unsigned int>(D_2270) >> 3) | 0x14000000;
                    } else {
                        last->Word[2] = (ps2_ptr_cast<unsigned int>(D_22C8) >> 3) | 0x14000000;
                    }
                    chain[1].Dword[0] = (DMA_TAG_REF | count) | (static_cast<uint64_t>(block) << 32);
                    chain[2].Dword[0] = DMA_TAG_RET;
                    chain[0].Dword[0] = DMA_REF_PACKET(gChunkResolveTagA);
                    chain[0].Dword[1] = 0;
                    chain[1].Dword[1] = 0;
                    chain[2].Dword[1] = 0;
                    chain += 2;
                } else {
                    if (chain->Word[1] & 0x80000000) {
                        chain->Word[1] &= 0x7FFFFFFF;
                    }
                    chain->Word[1] = model->m_iPacketData + chain->Word[1];
                    chain++;
                    tag = chain->Dword[0];
                    address = &chain->Word[1];
                    *address = instance->m_iPacketData + *address;
                    chain++;
                    count = static_cast<int>(tag) & 0xFFFF;
                    last = ps2_ptr_cast<tDmaTagVif*>(*address);
                    index = count - 1;
                    last += index;
                    last->Word[2] = (ps2_ptr_cast<unsigned int>(D_22C8) >> 3) | 0x14000000;

                    tag = chain->Dword[0];
                    address = &chain->Word[1];
                    *address = model->m_iPacketData + *address;
                    chain++;
                    count = static_cast<int>(tag) & 0xFFFF;
                    last = ps2_ptr_cast<tDmaTagVif*>(*address);
                    index = count - 1;
                    last += index;
                    if (first) {
                        last->Word[2] = (ps2_ptr_cast<unsigned int>(D_2270) >> 3) | 0x14000000;
                    } else {
                        last->Word[2] = (ps2_ptr_cast<unsigned int>(D_22C8) >> 3) | 0x14000000;
                    }

                    tag = chain->Dword[0];
                    address = &chain->Word[1];
                    *address = model->m_iPacketData + *address;
                    chain++;
                    count = static_cast<int>(tag) & 0xFFFF;
                    last = ps2_ptr_cast<tDmaTagVif*>(*address);
                    index = count - 1;
                    last += index;
                    last->Word[2] = (ps2_ptr_cast<unsigned int>(D_22C8) >> 3) | 0x14000000;
                }
            }
            first = false;
            break;
        }
        case 6:
            chain++;
            done = true;
            break;
        }
    } while (!done);
    return chain;
}

} // namespace ssx::online::ssx3::game
