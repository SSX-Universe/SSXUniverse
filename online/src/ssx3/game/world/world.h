// Copied from SSX 3 (the decomp's src/world/world.h).
#ifndef WORLD_WORLD_H
#define WORLD_WORLD_H

#include "common.h"
#include "wscript/wscriptman.h"
#include "vector.h"
#include "world/worldview.h"
#include "world/streamman.h"

namespace ssx::online::ssx3::game {

class cWorldCache;
struct tCollideModelRecord;
struct tInstanceRecord;
struct tPatchRecord;
struct tSphTreeList;
struct tPolyModelList;
class cWScriptCache;
class cWorldPainterMan;
namespace nash {
class Nash;
}

struct tModelRecord;
struct tParticleModelRecord;
struct tMaterialRecord;
struct tSplineRecord;
struct tWScriptMissionData;
struct tWScriptProcessData;
struct tWScriptGlobalData;

// The loaded world. Only the members used by decompiled code are declared.
class cWorld {
public:
    // One section looked up in the world's data (PSP layout). Size 0x8.
    struct tWorldSectionScan {
        /* 0x0 */ const char* sectionName;
        /* 0x4 */ bool bFound;
    };

    static cWorld* getTheWorld() { return m_pTheWorld; }
    static cWorld* m_pTheWorld;
    // Marks which of the sections the map file has; false if it isn't a valid map.
    static bool isValidMap(const char* file, int count, tWorldSectionScan* sections);
    cWorld();
    ~cWorld();
    void init();
    void load(const char* name, nash::Nash* nash);
    bool isValidResouce(eBxStreamDataType type, tResourceID id); // PSP spelling; inline in world/worldcache.h
    tModelRecord* getModelResource(tResourceID id); // inline in world/worldcache.h
    tPatchRecord* getPatchResource(tResourceID id); // inline in world/worldcache.h
    tMaterialRecord* getMaterialResource(tResourceID id); // inline in world/worldcache.h
    tSplineRecord* getSplineResource(tResourceID id); // inline in world/worldcache.h
    tCollideModelRecord* getCollideModelResource(tResourceID id); // PSP name; inline in world/worldcache.h
    unsigned int getWorldCheckSum() const;                        // PSP name; inline in world/worldcache.h
    tInstanceRecord* getInstanceResource(tResourceID id); // inline in world/worldcache.h
    tParticleModelRecord* getParticleModelResource(tResourceID id); // inline in world/worldcache.h
    int getNumInstances(unsigned int section) const; // inline in world/worldcache.h
    unsigned int getNumSections(); // inline in world/worldcache.h
    const char* getSectionName(unsigned int section); // inline in world/worldcache.h
    bool isSectionLoaded(unsigned int section); // inline in world/worldcache.h
    void activateSection(unsigned int section); // inline in world/worldcache.h
    tPolyModelList* getPolyModelInfo(const tInstanceRecord* instance);
    tSphTreeList* getSphereTreeInfo(const tInstanceRecord* instance);
    void update();
    // PSP names; inline on the PS2 (defined in world/worldcache.h, which completes cWorldCache).
    inline void limitBandWidth(bool limit);
    inline void flushInActivePages();
    bool isValid(tInstanceRecord* instance); // inline in world/worldcache.h
    bool isValid(tPatchRecord* patch); // inline in world/worldcache.h
    tResourceID getWScriptHeaderId(const tInstanceRecord* instance, int index) const;
    void resetMap();
    int getNumGlobalScripts(unsigned int section) const;
    int getNumMissionScripts(unsigned int section) const;
    const tWScriptGlobalData* getGlobalScripts(unsigned int section) const;
    int getNumProcessScripts(unsigned int section) const;
    const tWScriptProcessData* getProcessScripts(unsigned int section) const;
    const tWScriptMissionData* getMissionScripts(unsigned int section) const;
    const char* getWScriptScript(const tResourceID& scriptId);
    cWScriptCache* getWScriptCache() const { return m_pWScriptCache; }
    void enableStreamFocus(eStreamFocusID id, bool active); // inline in world/worldcache.h
    void setStreamFocus(eStreamFocusID id, const t4Vector& position, float radius); // inline in world/worldcache.h
    bool getStreamFocus(eStreamFocusID id, t4Vector& position, float& radius); // inline in world/worldcache.h

    /* 0x0 */ cWorldCache* m_pWorldCache;
    /* 0x4 */ cWScriptCache* m_pWScriptCache;
    /* 0x8 */ cWorldPainterMan* m_pWorldPainterMan;
    /* 0xC */ char* m_pDataMaster;
    /* 0x10 */ int m_pHashMap; // cleared by the constructor
    /* 0x14 */ int m_pSphTrees; // cleared by the constructor
};

} // namespace ssx::online::ssx3::game

#endif /* WORLD_WORLD_H */
