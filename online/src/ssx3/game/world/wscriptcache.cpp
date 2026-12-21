// Copied from SSX 3 (the decomp's src/world/wscriptcache.cpp).
#include "common.h"
#include "outside.h"
#include "world/wscriptcache.h"
#include "world/world.h"
#include "world/worldcache.h"
#include "object/spline3d.h"
#include "wscript/wscriptprocess.h"
#include "wscript/wscriptmission.h"

namespace ssx::online::ssx3::game {

cWScriptCache::cWScriptCache(cWorld* world)
{
    mpWorld = world;
    mpCache = 0;
    init(1);
}

void cWScriptCache::init(int numSections)
{
    if (mpCache) {
        delete[] mpCache;
    }
    mNumSections = numSections;
    cWScriptCacheEntry*& cache = mpCache; // retail takes the member's address before the allocation
    cache = new cWScriptCacheEntry[numSections];
    mNumLoading = 0;
}

cWScriptCache::~cWScriptCache()
{
    if (mpCache)
    {
        delete[] mpCache;
    }
    mpWScriptCache = 0;
}

void cWScriptCache::update()
{
    for (unsigned int i = 0; i < mNumSections; i++) {
        mpCache[i].update();
    }
}

void cWScriptCache::load(unsigned int section, const cBXString& name)
{
    mpCache[section].load(name);
}

void cWScriptCache::load(unsigned int section, tScriptFileHeader* header)
{
    mpCache[section].load(section, header);
}

const tScriptFileHeader* cWScriptCache::getScriptBase(unsigned int section) const
{
    return mpCache[section].getScriptHeader();
}

cWScriptCacheEntry::cWScriptCacheEntry()
{
    mState = 0;
    mpScriptHeader = 0;
    mAsyncHandle = -1;
    mStreamed = 0;
}

cWScriptCacheEntry::~cWScriptCacheEntry()
{
    if (mpScriptHeader != 0 && mStreamed == 0) {
        onlineDelete(mpScriptHeader);
    }
}

void cWScriptCacheEntry::update()
{
    if (mState == 1 && ASYNCFILE_getstatus(mAsyncHandle) == 1) {
        void* data = 0;
        int size = 0;
        ASYNCFILE_release(mAsyncHandle, &data, &size);
        if (data != 0 && size > 0) {
            int unpackedSize = unpacksizez(data);
            if (unpackedSize > 0) {
                mpScriptHeader =
                    reinterpret_cast<tScriptFileHeader*>(onlineNew(unpackedSize));
                if (onlineUnpack(data, size, mpScriptHeader, unpackedSize) != unpackedSize) { // ONLINE: checked
                    onlineDelete(reinterpret_cast<char*>(mpScriptHeader));
                    mpScriptHeader = 0;
                }
            } else {
                mpScriptHeader = reinterpret_cast<tScriptFileHeader*>(onlineNew(size));
                MEM_copy(mpScriptHeader, data, size);
            }
            onlineDelete(data);
        }
        mState = 2;
    }
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cWScriptCache* cWScriptCache::mpWScriptCache = 0;

void cWScriptCacheEntry::load(const cBXString& name)
{
    mStreamed = 0;
    mAsyncHandle = ASYNCFILE_load("|" + name + ".ssf", 0x100);
    if (mAsyncHandle > 0) {
        mState = 1;
    } else {
        mState = 2;
    }
}

void cWScriptCacheEntry::load(unsigned int section, tScriptFileHeader* header)
{
    mpScriptHeader = header;
    mStreamed = 1;
    mState = 2;
    resolve(cWorld::getTheWorld(), section);
}

// Frees the script data unless it was streamed with its section, which owns it then.
void cWScriptCacheEntry::unload()
{
    if (mpScriptHeader != 0) {
        if (mStreamed == 0) {
            onlineDelete(mpScriptHeader);
        }
        mpScriptHeader = 0;
    }
    mState = 0;
}

// Turns an offset from base into a pointer, in place.
template <class T> inline void resolveOffset(T*& pointer, const void* base)
{
    pointer = reinterpret_cast<T*>(ps2_ptr_cast<int>(base) + ps2_ptr_cast<int>(pointer));
}
// PORT: the same for the file records' 4-byte pointers.
template <class T> inline void resolveOffset(ps2::ptr32<T>& pointer, const void* base)
{
    pointer = ps2_ptr_cast<T*>(ps2_ptr_cast<int>(base) + ps2_ptr_cast<int>(pointer));
}

// Makes a loaded script file usable: drops it when its cookie or world checksum is wrong, turns its offsets into
// pointers, and hands the section's instances, collide records and splines their script settings (PSP name).
void cWScriptCacheEntry::resolve(cWorld* world, unsigned int section)
{
    if (mpScriptHeader != 0 &&
        (*reinterpret_cast<const unsigned short*>(mpScriptHeader->Cookie) != 0x1000 ||
         mpScriptHeader->WorldCheckSum != world->getWorldCheckSum())) {
        if (mStreamed == 0) {
            onlineDelete(mpScriptHeader);
        }
        mpScriptHeader = 0;
    }
    if (mpScriptHeader == 0) {
        mState = 3;
        return;
    }
    resolveOffset(mpScriptHeader->GlobalScriptData, mpScriptHeader);
    resolveOffset(mpScriptHeader->InstanceScriptData, mpScriptHeader);
    resolveOffset(mpScriptHeader->MissionScriptData, mpScriptHeader);
    resolveOffset(mpScriptHeader->ProcessScriptData, mpScriptHeader);
    resolveOffset(mpScriptHeader->TaskScriptData, mpScriptHeader);
    resolveOffset(mpScriptHeader->WScriptScriptHeaders, mpScriptHeader);
    resolveOffset(mpScriptHeader->Unknown40, mpScriptHeader);
    resolveOffset(mpScriptHeader->CollideHandleTable, mpScriptHeader);
    resolveOffset(mpScriptHeader->CollideRecords, mpScriptHeader);
    resolveOffset(mpScriptHeader->SplineData, mpScriptHeader);
    ps2::ptr32<const char>* block = mpScriptHeader->WScriptScriptHeaders.get(); // PORT: 4-byte entries (ptr32)
    for (int i = 0; i < static_cast<int>(mpScriptHeader->NumWScriptScriptHeaders); i++, block++) {
        resolveOffset(*block, mpScriptHeader);
    }
    for (int i = 0; i < mpScriptHeader->NumCollideRecords; i++) {
        resolveOffset(mpScriptHeader->CollideRecords[i], mpScriptHeader->Unknown40);
    }
    tResourceID RID;
    RID.m_ID = 0xFFFFFFFF;
    RID.m_Section = section;
    for (int i = 0; i < mpScriptHeader->NumCollideHandleTable; i++) {
        RID.m_Index = i;
        tInstanceRecord* inst = world->getInstanceResource(RID);
        const unsigned short* handle = &mpScriptHeader->CollideHandleTable[i]; // the PSP's tCollideRecordHandle* record
        tCollideRecord* record = mpScriptHeader->CollideRecords[*handle];
        inst->m_pCollideRecord = record;
        int flags = record->InitFlags & 0xFFFF0000;
        inst->m_iFlags = flags | (flags >> 16) | 2;
    }
    for (int i = 0; i < mpScriptHeader->NumCollideRecords; i++) {
        tCollideRecord* record = mpScriptHeader->CollideRecords[i];
        if (record->Method == 1 || record->Method == 3) {
            tResourceID id;
            id.m_ID = ps2_ptr_cast<unsigned int>(record->CollideModel);
            record->CollideModel = world->getCollideModelResource(id);
        } else {
            record->CollideModel = 0;
        }
    }
    int numsplines = mpScriptHeader->NumSplineData;
    for (int i = 0; i < numsplines; i++) {
        RID.m_Index = i;
        tSplineRecord* spline = world->getSplineResource(RID);
        tWScriptSplineData tmp = mpScriptHeader->SplineData[i];
        spline->m_eSurfaceType = tmp.SurfaceType;
        spline->m_iFlags = tmp.Flags << 16;
        spline->m_iFlags = (spline->m_iFlags & 0xFFFF0000) | (static_cast<unsigned int>(spline->m_iFlags) >> 16);
    }
    int numProcessScripts = mpScriptHeader->NumProcessScriptData;
    tWScriptProcessData* process = const_cast<tWScriptProcessData*>(mpScriptHeader->ProcessScriptData.get());
    for (int i = 0; i < numProcessScripts; i++, process++) {
        resolveOffset(process->Unknown08, mpScriptHeader);
    }
    int numMissionScripts = mpScriptHeader->NumMissionScriptData;
    tWScriptMissionData* mission = const_cast<tWScriptMissionData*>(mpScriptHeader->MissionScriptData.get());
    for (int i = 0; i < numMissionScripts; i++, mission++) {
        resolveOffset(mission->Unknown08, mpScriptHeader);
    }
    mState = 3;
}

// The id of script number index of the instance's script header, or the invalid id.
tResourceID cWScriptCacheEntry::getWScriptHeaderId(const tInstanceRecord* instance, int index) const
{
    if (instance->m_pCollideRecord == 0 || mpScriptHeader == 0) {
        return tResourceID::Invalid();
    }
    tResourceID id = instance->m_pCollideRecord->InstanceScriptId;
    if (id == tResourceID::Invalid()) {
        return tResourceID::Invalid();
    }
    return mpScriptHeader->InstanceScriptData[id.m_ID >> 8].Ids[index];
}

} // namespace ssx::online::ssx3::game
