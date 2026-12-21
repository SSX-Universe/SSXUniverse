// Copied from SSX 3 (the decomp's src/world/world.cpp).
#include "common.h"
#include "world/chunkresolve.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "world/wscriptcache.h"
#include "wscript/wscriptman.h"
#include "object/instancenode.h"
#include "worldpainter/worldpainterman.h"
#include "bx/bxstring.h"
#include "outside.h"
#include <string.h>
#include "render/graphicsman.h"
#include "intersect/tree.h"

namespace ssx::online::ssx3::game {

cWorld::cWorld()
{
    m_pTheWorld = this;
    m_pWorldCache = new cWorldCache;
    m_pWScriptCache = new cWScriptCache(this);
    m_pWorldPainterMan = new cWorldPainterMan;
    m_pHashMap = 0;
    m_pSphTrees = 0;
    SphereTree::initCache(10, 4, 2, 5);
}

cWorld::~cWorld()
{
    GrMan->PurgeMeshData();
    delete m_pWorldCache;
    delete m_pWScriptCache;
    delete m_pWorldPainterMan;
    SphereTree::purgeCache();
    m_pTheWorld = 0;
}

void cWorld::init()
{
    resetMap();
}

// Sets every instance of the loaded sections back to its starting flags (the high half) and marks it.
void cWorld::resetMap()
{
    tResourceID id;
    // The PSP build constructs the ID as invalid. tResourceID can't have a constructor here (it sits in unions),
    // and setting it through a reference gives the same code as one.
    unsigned int& raw = id.m_ID;
    raw = 0xFFFFFFFF;
    for (unsigned int section = 0; section < getNumSections(); section++) {
        if (isSectionLoaded(section)) {
            int numInstances = getNumInstances(section);
            id.m_Section = section;
            for (int i = 0; i < numInstances; i++) {
                id.m_Index = i;
                tInstanceRecord* instance = getInstanceResource(id);
                if (instance) {
                    instance->m_iFlags &= 0xFFFF0000;
                    instance->m_iFlags |= instance->m_iFlags >> 16;
                    instance->m_iFlags |= 2;
                }
            }
        }
    }
}

// The PSP build also times this with a cScopeTimer and updates the stream statistics.
void cWorld::update()
{
    m_pWorldCache->update();
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cWorld* cWorld::m_pTheWorld = 0;

// Loads the map's stream data and marks which of the sections exist; true when it is valid and has any of them.
bool cWorld::isValidMap(const char* file, int count, tWorldSectionScan* sections)
{
    tStreamDataHeader* header =
        reinterpret_cast<tStreamDataHeader*>(FILE_loadz("|" + cBXString(file) + ".sdb", 0x3000000));
    bool valid = header && *reinterpret_cast<unsigned short*>(header->m_cCookie) == 0x3800;
    if (valid) {
        header->m_pSection = reinterpret_cast<tBxSection*>(reinterpret_cast<char*>(header) + 0x50);
        valid = false;
        for (int i = 0; i < count; i++) {
            sections[i].bFound = false;
            cBXString name(sections[i].sectionName);
            name.makeUpper();
            for (unsigned int j = 0; j < header->m_uiNumSections; j++) {
                if (strcmp(header->m_pSection[j].m_sSectionName, name) == 0) {
                    valid = true;
                    sections[i].bFound = true;
                    break;
                }
            }
        }
    }
    if (header) {
        onlineDelete(reinterpret_cast<char*>(header));
    }
    return valid;
}

void cWorld::load(const char* name, nash::Nash* nash)
{
    // Not used in the PS2 build (the PSP build goes on to make a hash map from it).
    cBXString fileName(name);
    m_pWorldCache->reset();
    m_pWorldCache->init(name, nash);
    m_pWScriptCache->init(m_pWorldCache->getNumSections());
    m_pWorldPainterMan->init(m_pWorldCache->getNumSections());
}

tResourceID cWorld::getWScriptHeaderId(const tInstanceRecord* instance, int index) const
{
    return m_pWScriptCache->getWScriptHeaderId(instance, index);
}

int cWorld::getNumGlobalScripts(unsigned int section) const
{
    return m_pWScriptCache->mpCache[section].getNumGlobalScripts();
}

const tWScriptGlobalData* cWorld::getGlobalScripts(unsigned int section) const
{
    return m_pWScriptCache->mpCache[section].getGlobalScripts();
}

int cWorld::getNumProcessScripts(unsigned int section) const
{
    return m_pWScriptCache->mpCache[section].getNumProcessScripts();
}

const tWScriptProcessData* cWorld::getProcessScripts(unsigned int section) const
{
    return m_pWScriptCache->mpCache[section].getProcessScripts();
}

int cWorld::getNumMissionScripts(unsigned int section) const
{
    return m_pWScriptCache->mpCache[section].getNumMissionScripts();
}

const tWScriptMissionData* cWorld::getMissionScripts(unsigned int section) const
{
    return m_pWScriptCache->mpCache[section].getMissionScripts();
}

tPolyModelList* cWorld::getPolyModelInfo(const tInstanceRecord* instance)
{
    return instance->m_pCollideRecord->CollideModel->m_pPolyModelList;
}

tSphTreeList* cWorld::getSphereTreeInfo(const tInstanceRecord* instance)
{
    return instance->m_pCollideRecord->CollideModel->m_pSphTreeList;
}

bxSphereTree* tSphTreeList::getMeshTree(int mesh)
{
    return &MeshTree[mesh];
}

tPolyModelMesh* tPolyModelList::getMeshPolyModel(int mesh)
{
    return MeshPolyModel[mesh];
}

// A resource id holds the section in its low byte and the script index above it.
const char* cWorld::getWScriptScript(const tResourceID& scriptId)
{
    return m_pWScriptCache->mpCache[scriptId.m_ID & 0xFF].getWScriptScript(scriptId.m_ID >> 8);
}

} // namespace ssx::online::ssx3::game
