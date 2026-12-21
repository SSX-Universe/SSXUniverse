// Copied from SSX 3 (the decomp's src/world/wscriptcache.h).
#ifndef WORLD_WSCRIPTCACHE_H
#define WORLD_WSCRIPTCACHE_H

#include "common.h"
#include "object/instancenode.h"
#include "wscript/wscriptman.h"
#include "bx/bxstring.h"

namespace ssx::online::ssx3::game {

class cWorld;
struct tWScriptMissionData;
// An instance's script header: the ids of its scripts by kind. Size 0x18.
struct tWScriptHeader {
    /* 0x00 */ tResourceID Ids[6];
};
struct tWScriptGlobalData; // a global script's entry in the world data; not declared yet
// A world script file's header (PSP name and size 0x5C). The PSP names the counts; the members
// after each count are unnamed there and are named here after their counts (descriptive names). Only the
// members used by decompiled code are declared.
struct tScriptFileHeader {
    /* 0x00 */ char Cookie[4];
    /* 0x04 */ char Coldfusion[4];
    /* 0x08 */ char ScriptCookie[4];
    /* 0x0C */ int WorldCheckSum;
    /* 0x10 */ int NumGlobalScriptData;
    /* 0x14 */ ps2::ptr32<const tWScriptGlobalData> GlobalScriptData; // the global script data (getGlobalScripts)
    /* 0x18 */ int NumInstanceScriptData;
    /* 0x1C */ ps2::ptr32<const struct tWScriptHeader> InstanceScriptData; // the instance script headers (getWScriptHeaderId)
    /* 0x20 */ int NumMissionScriptData; // PSP name (tScriptFileHeader)
    /* 0x24 */ ps2::ptr32<const tWScriptMissionData> MissionScriptData; // the mission script data (getMissionScripts)
    /* 0x28 */ int NumProcessScriptData; // PSP name (tScriptFileHeader)
    /* 0x2C */ ps2::ptr32<const struct tWScriptProcessData> ProcessScriptData; // the process script data (getProcessScripts)
    /* 0x30 */ int NumTaskScriptData; // PSP name
    /* 0x34 */ ps2::ptr32<const struct tWScriptTaskData> TaskScriptData; // the task script data
    /* 0x38 */ unsigned int NumWScriptScriptHeaders;
    /* 0x3C */ ps2::ptr32<ps2::ptr32<const char>> WScriptScriptHeaders; // the script table getWScriptScript indexes
    /* 0x40 */ ps2::ptr32<char> Unknown40; // the block the collide records lie in (unnamed in the PSP DWARF)
    /* 0x44 */ int NumCollideHandleTable; // PSP name: one per instance of the section
    /* 0x48 */ ps2::ptr32<unsigned short> CollideHandleTable; // each instance's index into the collide records
    /* 0x4C */ int NumCollideRecords; // PSP name
    /* 0x50 */ ps2::ptr32<ps2::ptr32<tCollideRecord>> CollideRecords; // the collide records
    /* 0x54 */ int NumSplineData; // PSP name
    /* 0x58 */ ps2::ptr32<struct tWScriptSplineData> SplineData; // one per spline of the section
};

// PORT: the header is read in place from the script file, so its pointers are 4-byte ps2::ptr32s.
static_assert(sizeof(tScriptFileHeader) == 0x5C, "a script file record");

// A spline's script settings (no PSP name; the PSP reads the two shorts as tmp[0] and tmp[1]). Size 0x4.
struct tWScriptSplineData {
    /* 0x0 */ short Flags; // the high half of the spline's m_iFlags
    /* 0x2 */ short SurfaceType;
};
struct tWScriptProcessData;

// The world scripts of one section. Size 0xC. Only the members used by decompiled code are declared.
class cWScriptCacheEntry {
public:
    cWScriptCacheEntry();
    ~cWScriptCacheEntry();
    // Finishes an asynchronous load: unpacks the file and keeps the data.
    void update();
    // Starts loading a script file by name.
    void load(const cBXString& name);
    // Takes script data that is already in memory (streamed with its section) and resolves it.
    void load(unsigned int section, tScriptFileHeader* header);
    const char* getWScriptScript(unsigned int index) const;
    int getNumProcessScripts() const;
    int getNumGlobalScripts() const;
    int getNumMissionScripts() const;
    const tWScriptGlobalData* getGlobalScripts() const;
    tResourceID getWScriptHeaderId(const tInstanceRecord* instance, int index) const;
    const tWScriptProcessData* getProcessScripts() const;
    const tWScriptMissionData* getMissionScripts() const;
    void unload();
    void resolve(cWorld* world, unsigned int section);
    bool hasScriptData() const { return mState > 1 && mpScriptHeader != 0; }
    const tScriptFileHeader* getScriptHeader() const { return mpScriptHeader; }

    /* 0x0 */ short mState;
    /* 0x2 */ short mStreamed;
    /* 0x4 */ int mAsyncHandle;
    /* 0x8 */ tScriptFileHeader* mpScriptHeader;
};

// The world scripts of the loaded sections. Size 0x10.
class cWScriptCache {
public:
    cWScriptCache(cWorld* world);
    ~cWScriptCache();
    void init(int numSections);
    void update();
    void load(unsigned int section, const cBXString& name);
    void load(unsigned int section, tScriptFileHeader* header);
    void unload(unsigned int section) { mpCache[section].unload(); }
    bool hasScriptData(unsigned int section) const { return mpCache[section].hasScriptData(); }
    const tScriptFileHeader* getScriptBase(unsigned int section) const;
    bool isResolved(unsigned int section) const { return mpCache[section].mState == 3; }
    tResourceID getWScriptHeaderId(const tInstanceRecord* instance, int index) const
    {
        return mpCache[instance->m_RID.m_Section].getWScriptHeaderId(instance, index);
    }

    /* 0x0 */ cWorld* mpWorld;
    /* 0x4 */ cWScriptCacheEntry* mpCache;
    /* 0x8 */ unsigned int mNumSections;
    /* 0xC */ int mNumLoading;

    static cWScriptCache* mpWScriptCache; // small data
};

} // namespace ssx::online::ssx3::game

#endif /* WORLD_WSCRIPTCACHE_H */
