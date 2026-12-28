// Copied from SSX 3 (the decomp's src/world/worldcache.cpp).
#include "common.h"
#include "render/graphicsman.h"
#include <string.h>
#include "world/chunkresolve.h"
#include "outside.h"
#include "world/worldcache.h"
#include "bx/bxstring.h"

namespace ssx::online::ssx3::game {

tWorldBlockMemType cWorldMemoryMan::m_BlockMemType[kWBlockMem_Num] = {
    { kWBlockMem_16k, 2, 0x4000 },
    { kWBlockMem_32k, 0, 0x8000 },
    { kWBlockMem_128k, 0x35, 0x20000 },
};
float cWorldCache::m_SectionLoadPriority[3] = { 0.9f, 0.91f, 0.92f };

// Makes the blocks and their memory and chains them all into the free list.
void cWorldBlockAllocator::init(unsigned int numBlock, unsigned int blockSize)
{
    m_uiTotalBlocks = numBlock;
    m_uiBlockSize = blockSize;
    m_uiNumFreeBlocks = numBlock;
    m_pBlockArray = new tWorldMemBlock[m_uiTotalBlocks];
    for (unsigned int i = 0; i < m_uiTotalBlocks; i++) {
        m_pBlockArray[i].bActive = false;
        m_pBlockArray[i].iBaseSize = m_uiBlockSize;
        m_pBlockArray[i].iOffset = 0;
        m_pBlockArray[i].iPad = 0;
        m_pBlockArray[i].pBaseMem = onlineNew(m_uiBlockSize);
        m_pBlockArray[i].pNext = i < m_uiTotalBlocks - 1 ? &m_pBlockArray[i + 1] : 0;
    }
    m_pFreeBlocks = m_pBlockArray;
}

// Frees every block's memory and the block array.
cWorldBlockAllocator::~cWorldBlockAllocator()
{
    for (unsigned int i = 0; i < m_uiTotalBlocks; i++) {
        onlineDelete(m_pBlockArray[i].pBaseMem);
    }
    delete[] m_pBlockArray;
}

// Takes the first block off the free list.
tWorldMemBlock* cWorldBlockAllocator::getFreeBlock()
{
    if (!m_pFreeBlocks) { // ONLINE: with several views more of the mountain is there at once
        tWorldMemBlock* extra = new tWorldMemBlock;
        extra->pBaseMem = onlineNew(m_uiBlockSize);
        extra->iBaseSize = m_uiBlockSize;
        extra->bActive = true;
        extra->bExtra = true;
        return extra;
    }
    tWorldMemBlock* block = m_pFreeBlocks;
    m_pFreeBlocks = block->pNext;
    m_uiNumFreeBlocks--;
    block->bActive = true;
    return block;
}

void cWorldBlockAllocator::releaseBlock(tWorldMemBlock* block)
{
    if (block->bExtra) { // ONLINE
        onlineDelete(block->pBaseMem);
        delete block;
        return;
    }
    block->bActive = false;
    block->pNext = m_pFreeBlocks;
    m_pFreeBlocks = block;
    m_uiNumFreeBlocks++;
}

cSectionBlockAllocator::cSectionBlockAllocator(cWorldBlockAllocator* blockAllocator, unsigned int section)
{
    m_uiSectionID = section;
    m_pBlockAllocator = blockAllocator;
    m_uiNumBlocks = 0;
    m_pAllocBlocks = 0;
    m_pMRUBlock = 0;
}

cSectionBlockAllocator::~cSectionBlockAllocator()
{
    releaseBlocks();
}

// Returns every block of the section to the pool.
void cSectionBlockAllocator::releaseBlocks()
{
    while (m_pAllocBlocks != 0) {
        tWorldMemBlock* next = m_pAllocBlocks->pNext;
        m_pBlockAllocator->releaseBlock(m_pAllocBlocks);
        m_pAllocBlocks = next;
        m_uiNumBlocks--;
    }
}

// Bump-allocates from the last used block, else from any other block of the section with room, else from a
// new one. Bits 24-27 of flags give the alignment, as a power of two times 4.
void* cSectionBlockAllocator::allocate(unsigned int size, int flags)
{
    if (m_uiNumBlocks == 0) {
        addNewBlock();
    }
    tWorldMemBlock* mru = m_pMRUBlock;
    int align = 4 << ((static_cast<unsigned int>(flags) >> 24) & 0xF);
    int pad = mru->getPad(align);
    if (mru->iOffset + pad + static_cast<int>(size) < mru->iBaseSize) {
        char* mem = mru->pBaseMem + mru->iOffset + pad;
        mru->iOffset += pad + size;
        m_pMRUBlock->iPad += pad;
        return mem;
    }
    if (m_uiNumBlocks > 1) {
        for (m_pMRUBlock = m_pAllocBlocks; m_pMRUBlock != 0; m_pMRUBlock = m_pMRUBlock->pNext) {
            if (m_pMRUBlock != mru) {
                pad = 0;
                int remainder = m_pMRUBlock->iOffset % align;
                if (remainder != 0) {
                    pad = align - remainder;
                }
                tWorldMemBlock* block = m_pMRUBlock;
                if (block->iOffset + pad + static_cast<int>(size) < block->iBaseSize) {
                    char* mem = block->pBaseMem + block->iOffset + pad;
                    block->iOffset += pad + size;
                    m_pMRUBlock->iPad += pad;
                    return mem;
                }
            }
        }

    }
    addNewBlock();
    m_pMRUBlock->iOffset += size;
    return m_pMRUBlock->pBaseMem;
}

cWorldMemoryMan::cWorldMemoryMan()
{
    m_BlockAllocator[kWBlockMem_16k].init(m_BlockMemType[kWBlockMem_16k].uiNumBlock,
                                          m_BlockMemType[kWBlockMem_16k].uiBlockSize);
    m_BlockAllocator[kWBlockMem_32k].init(m_BlockMemType[kWBlockMem_32k].uiNumBlock,
                                          m_BlockMemType[kWBlockMem_32k].uiBlockSize);
    m_BlockAllocator[kWBlockMem_128k].init(m_BlockMemType[kWBlockMem_128k].uiNumBlock,
                                           m_BlockMemType[kWBlockMem_128k].uiBlockSize);
    for (int i = 0; i < 64; i++) {
        m_pSectionAllocator[i] = 0;
    }
}

// Only the three block allocators are destroyed.
cWorldMemoryMan::~cWorldMemoryMan()
{
}

void cWorldMemoryMan::activateSectionMem(unsigned int section, eWorldBlockMemType type)
{
    m_pSectionAllocator[section] =
        new cSectionBlockAllocator(&m_BlockAllocator[type], section);
}

void cWorldMemoryMan::deactivateSectionMem(unsigned int section)
{
    delete m_pSectionAllocator[section];
    m_pSectionAllocator[section] = 0;
}

cHullPage::cHullPage(const tBxBSPHull* bspHull)
{
    m_pBSPHull = bspHull;
    m_uiNumPageEntry = bspHull->m_uiNumChunk;
    m_uiCurrentPageEntry = 0;
    m_pPageEntries = new tPageEntry[m_uiNumPageEntry];
}

cHullPage::~cHullPage()
{
    m_uiNumPageEntry = 0;
    delete[] m_pPageEntries;
}

// table gives the number of tags of each data type; all the tags share one zeroed block.
cWorldCacheTable::cWorldCacheTable(short* table)
{
    m_piTable = table;
    memset(m_pCacheTable, 0, sizeof(m_pCacheTable));
    unsigned int total = 0;
    for (int i = 0; i < kBxStreamData_Num; i++) {
        m_pCacheTable[i].m_uiNumTag = m_piTable[i];
        total += m_pCacheTable[i].m_uiNumTag;
    }
    unsigned int size = total * sizeof(tWorldCacheDataTag);
    m_pCacheTableMem = onlineNew(size);
    memset(m_pCacheTableMem, 0, size);
    tWorldCacheDataTag* tags = reinterpret_cast<tWorldCacheDataTag*>(m_pCacheTableMem);
    unsigned int offset = 0;
    for (int j = 0; j < kBxStreamData_Num; j++) {
        if (m_pCacheTable[j].m_uiNumTag) {
            m_pCacheTable[j].m_pDataTag = tags + offset;
            offset += m_pCacheTable[j].m_uiNumTag;
        }
    }
}

cWorldCacheTable::~cWorldCacheTable()
{
    if (m_pCacheTableMem) {
        onlineDelete(m_pCacheTableMem);
    }
}

cWorldCache::cWorldCache()
{
    mp_DataHeader = 0;
    m_uiNumHullPage = 0;
    mp_ChunkResolve = 0;
    m_pWorldMemMan = 0;
    m_pSharedCacheTable = 0;
    m_pSectionCacheTable = 0;
    // A page untouched for a tenth of a second is stale.
    m_iTouchStaleAge = (int)(60 * 0.1f);
}

cWorldCache::~cWorldCache()
{
    purge();
}

// Frees everything loaded for the world.
void cWorldCache::purge()
{
    resetPageMap();
    delete mp_ChunkResolve;
    delete m_pSharedCacheTable;
    if (m_pSectionCacheTable != 0) {
        for (unsigned int i = 0; i < mp_DataHeader->m_uiNumSections; i++) {
            if (!m_WorldView.isSectionUnLoaded(i)) {
                deactivateSectionMem(i);
            }
        }
        delete[] m_pSectionCacheTable;
    }
    onlineDelete(reinterpret_cast<char*>(mp_DataHeader));
    delete m_pWorldMemMan;
}

// Purges the cache and forgets the loaded data header, hull pages and chunk resolver.
void cWorldCache::reset()
{
    purge();
    mp_DataHeader = 0;
    m_uiNumHullPage = 0;
    mp_ChunkResolve = 0;
}

// Loads the world's stream data header ("|name.sdb"), sets up the cache tables and the chunk resolver, then
// starts the streaming and the world view.
bool cWorldCache::init(const char* name, nash::Nash* nash)
{
    m_pWorldMemMan = new cWorldMemoryMan;
    mp_DataHeader = reinterpret_cast<tStreamDataHeader*>(FILE_load("|" + cBXString(name) + ".sdb", 0x2000000));
    // The section array and the shared table's counts follow the header in the file.
    mp_DataHeader->m_pSection = reinterpret_cast<tBxSection*>(reinterpret_cast<char*>(mp_DataHeader) + 0x50);
    m_pSharedCacheTable = new cWorldCacheTable(mp_DataHeader->m_iTable);
    m_pSectionCacheTable = new cWorldCacheTable*[mp_DataHeader->m_uiNumSections];
    for (unsigned int i = 0; i < mp_DataHeader->m_uiNumSections; i++) {
        m_pSectionCacheTable[i] = 0;
    }
    mp_ChunkResolve = cChunkResolve::construct();
    mp_ChunkResolve->init(nash);
    if (m_StreamMan.init(name, this)) {
        bool result = m_WorldView.init(mp_DataHeader, this);
        if (result) {
            initPageMap();
            return result;
        }
    }
    return false;
}

void cWorldCache::activateSectionMem(unsigned int section, eWorldBlockMemType type)
{
    m_pWorldMemMan->activateSectionMem(section, type);
    m_pSectionCacheTable[section] =
        new cWorldCacheTable(mp_DataHeader->m_pSection[section].m_iTable);
}

void cWorldCache::deactivateSectionMem(unsigned int section)
{
    m_pWorldMemMan->deactivateSectionMem(section);
    delete m_pSectionCacheTable[section];
    m_pSectionCacheTable[section] = 0;
}

void cWorldCache::update()
{
    m_WorldView.update();
    updatePages();
    m_StreamMan.update();
}

// One empty page slot for each hull of the world.
void cWorldCache::initPageMap()
{
    m_uiNumHullPage = m_WorldView.getNumHull();
    for (unsigned int i = 0; i < m_uiNumHullPage; i++) {
        m_HullPages[i].m_State = kHullPage_Empty;
        m_HullPages[i].m_bLock = false;
        m_HullPages[i].mp_Page = 0;
        m_HullPages[i].m_iTouchTick = 0;
        m_HullPages[i].m_iRenderTick = 0;
        m_HullPages[i].m_fPriority = 0.0f;
    }
}

// Purges every page (cancelling those still loading) and empties the page map.
void cWorldCache::resetPageMap()
{
    for (unsigned int i = 0; i < m_uiNumHullPage; i++) {
        switch (m_HullPages[i].m_State) {
        case kHullPage_Empty:
        case kHullPage_Queued:
            break;
        case kHullPage_Loading:
            m_StreamMan.cancelStreamRequest(i);
            m_HullPages[i].m_State = kHullPage_InActive;
            purgePage(i);
            break;
        case kHullPage_Active:
        case kHullPage_InActive:
            m_HullPages[i].m_State = kHullPage_InActive;
            purgePage(i);
            break;
        }
        m_HullPages[i].m_State = kHullPage_Empty;
        m_HullPages[i].mp_Page = 0;
        m_HullPages[i].m_bLock = false;
        m_HullPages[i].m_iTouchTick = 0;
        m_HullPages[i].m_iRenderTick = 0;
        m_HullPages[i].m_fPriority = 0.0f;
    }
}

// Marks a hull page as wanted: an empty page is queued for loading, an inactive one becomes active again.
void cWorldCache::touchPage(unsigned int page, float priority)
{
    m_HullPages[page].m_iTouchTick = cAppMan::getAppMan()->getTick();
    m_HullPages[page].m_fPriority = priority;
    m_HullPages[page].m_bLock = false;
    switch (m_HullPages[page].m_State) {
    case kHullPage_Empty:
        m_HullPages[page].m_State = kHullPage_Queued;
        break;
    case kHullPage_Queued:
    case kHullPage_Loading:
    case kHullPage_Active:
        break;
    case kHullPage_InActive:
        m_HullPages[page].m_State = kHullPage_Active;
        break;
    }
}

// Unlocks a hull page and ages it so that it counts as stale at once.
void cWorldCache::flushPage(unsigned int page)
{
    m_HullPages[page].m_bLock = false;
    m_HullPages[page].m_iTouchTick = cAppMan::TheAppMan->Tick - m_iTouchStaleAge;
}

void cWorldCache::setPageLock(unsigned int page, bool lock)
{
    m_HullPages[page].m_bLock = lock;
}

bool cWorldCache::isPageLocked(unsigned int page)
{
    return m_HullPages[page].m_bLock;
}

// Removes a hull page's resources from the cache, last first, then frees the page.
void cWorldCache::purgePage(unsigned int page)
{
    cHullPage* hullPage = m_HullPages[page].mp_Page;
    tResourceID id;
    unsigned int invalidID = 0xFFFFFFFF; // loaded unsigned, as retail does
    id.m_ID = invalidID;
    eBxStreamDataType type;
    for (int i = hullPage->getNumEntry() - 1; i >= 0; i--) {
        hullPage->getEntry(i, type, id);
        removeBxStreamData(page, type, id);
    }
    delete m_HullPages[page].mp_Page;
    m_HullPages[page].mp_Page = 0;
    m_HullPages[page].m_State = kHullPage_Empty;
}

bool cWorldCache::isPageLoaded(unsigned int page)
{
    return m_HullPages[page].m_State == kHullPage_Active;
}

bool cWorldCache::isPageEmpty(unsigned int page)
{
    return m_HullPages[page].m_State == kHullPage_Empty;
}

// The streaming manager has finished loading a hull page.
void cWorldCache::signalPageLoadComplete(unsigned int uiPage)
{
    m_HullPages[uiPage].m_State = kHullPage_Active;
}

// A second graphics manager pointer (small data; see docs/unnamed_symbols.md).
extern cGraphicsMan* GrMan;

// Retires the hull pages nothing has touched lately, then loads the queued page that matters most once the
// stream is free.
void cWorldCache::updatePages()
{
    int tick = cAppMan::getAppMan()->getTick();
    int bestPage = -1;
    float bestPriority = -1.0f;

    for (unsigned int i = 0; i < m_uiNumHullPage; i++) {
        if (m_HullPages[i].m_State == kHullPage_Empty) {
            continue;
        }
        bool stale = !m_HullPages[i].m_bLock && tick - m_HullPages[i].m_iTouchTick >= m_iTouchStaleAge;
        switch (m_HullPages[i].m_State) {
        case kHullPage_Queued:
            if (stale) {
                m_HullPages[i].m_State = kHullPage_Empty;
            } else if (bestPriority < m_HullPages[i].m_fPriority) {
                bestPriority = m_HullPages[i].m_fPriority;
                bestPage = i;
            }
            break;
        case kHullPage_Loading:
            break;
        case kHullPage_Active:
            if (stale) {
                m_HullPages[i].m_State = kHullPage_InActive;
                m_HullPages[i].m_iRenderTick = GrMan->getCurrentFrameCount();
            }
            break;
        case kHullPage_InActive:
            // The page is kept until the frames that might still draw it are done.
            if (GrMan->getCurrentFrameCount() - m_HullPages[i].m_iRenderTick >= 5) {
                purgePage(i);
                m_HullPages[i].m_State = kHullPage_Empty;
            }
            break;
        }
    }

    if (bestPage >= 0 && !m_StreamMan.isActive()) {
        const tBxBSPHull* hull = m_WorldView.getHull(bestPage);
        m_HullPages[bestPage].mp_Page = new cHullPage(hull);
        m_StreamMan.addStreamRequest(bestPage, hull->m_uiNumChunk, hull->m_uiOffset);
        m_HullPages[bestPage].m_State = kHullPage_Loading;
    }
}

// Drops every unlocked page that hasn't been touched this tick: queued ones are forgotten, loaded ones purged.
void cWorldCache::flushInActivePages()
{
    int tick = cAppMan::getAppMan()->getTick();
    for (unsigned int i = 0; i < m_uiNumHullPage; i++) {
        if (m_HullPages[i].m_State != kHullPage_Empty) {
            bool stale = false;
            if (!m_HullPages[i].m_bLock && m_HullPages[i].m_iTouchTick < tick) {
                stale = true;
            }
            switch (m_HullPages[i].m_State) {
            case kHullPage_Queued:
                if (stale) {
                    m_HullPages[i].m_State = kHullPage_Empty;
                }
                break;
            case kHullPage_Loading:
                break;
            case kHullPage_Active:
                if (stale) {
                    m_HullPages[i].m_State = kHullPage_InActive;
                    purgePage(i);
                    m_HullPages[i].m_State = kHullPage_Empty;
                }
                break;
            case kHullPage_InActive:
                purgePage(i);
                m_HullPages[i].m_State = kHullPage_Empty;
                break;
            }
        }
    }
}

// Purges the unlocked loaded page with the lowest priority below 1.
void cWorldCache::flushOnePage()
{
    int bestPage = -1;
    float bestPriority = 1.0f;
    for (unsigned int i = 0; i < m_uiNumHullPage; i++) {
        if (m_HullPages[i].m_State != kHullPage_Empty) {
            switch (m_HullPages[i].m_State) {
            case kHullPage_Queued:
            case kHullPage_Loading:
                break;
            case kHullPage_Active:
            case kHullPage_InActive:
                if (!m_HullPages[i].m_bLock && m_HullPages[i].m_fPriority < bestPriority) {
                    bestPriority = m_HullPages[i].m_fPriority;
                    bestPage = i;
                }
                break;
            }
        }
    }
    if (bestPage >= 0) {
        m_HullPages[bestPage].m_State = kHullPage_InActive;
        purgePage(bestPage);
        m_HullPages[bestPage].m_State = kHullPage_Empty;
    }
}

inline void* cWorldMemoryMan::allocate(unsigned int section, unsigned int size, int flags)
{
    if (section == 0xFF) {
        return onlineNew(size);
    }
    return m_pSectionAllocator[section]->allocate(size, flags);
}

// Adds a page's reference to a resource. If it was already loaded, the page just records it and 0 comes back.
// Otherwise memory for it is allocated (0 if no size is given) and returned, or 0xFFFFFFFF if that fails.
char* cWorldCache::addBxStreamDataTest(unsigned int page, eBxStreamDataType type, tResourceID id, unsigned int size)
{
    unsigned int section = id.m_Section;
    unsigned int index = id.m_Index;
    cWorldCacheTable* table;
    if (section == 0xFF) {
        table = m_pSharedCacheTable;
    } else {
        table = m_pSectionCacheTable[section];
    }
    if (table->testIncrement(type, index)) {
        m_HullPages[page].mp_Page->add(type, id);
        return 0;
    }
    if (size == 0) {
        return 0;
    }
    char* data;
    switch (type) {
    case kBxStreamData_Image:
    case kBxStreamData_LightPage:
        data = static_cast<char*>(m_pWorldMemMan->allocate(section, size, 0x45000000));
        break;
    case kBxStreamData_Patch:
    case kBxStreamData_Model:
    case kBxStreamData_Instance:
    case kBxStreamData_VisCurtain:
    case kBxStreamData_CollideModel:
        data = static_cast<char*>(m_pWorldMemMan->allocate(section, size, 0x22000000));
        break;
    case kBxStreamData_AIPath:
        data = onlineNew(size);
        break;
    default:
        data = static_cast<char*>(m_pWorldMemMan->allocate(section, size, 0));
        break;
    }
    if (data) {
        return data;
    }
    table->testDecrement(type, index, true);
    return reinterpret_cast<char*>(0xFFFFFFFF);
}

void cWorldCache::addBxStreamDataSubmit(unsigned int page, eBxStreamDataType type, tResourceID id, char* data)
{
    unsigned int index = id.m_Index;
    cWorldCacheTable* table;
    if (id.m_Section == 0xFF) {
        table = m_pSharedCacheTable;
    } else {
        table = m_pSectionCacheTable[id.m_Section];
    }
    m_HullPages[page].mp_Page->add(type, id);

    if (data == cStreamMan::NULLCHUNK()) {
        mp_ChunkResolve->resolve(type, id, 0);
    } else {
        data = mp_ChunkResolve->resolve(type, id, data);
    }
    table->set(type, index, data);
}

// The PSP build reuses the data pointer for the memory unresolve hands back; that gives retail's registers.
// Releases one of a page's references to a resource; the last one unresolves it, and the memory it hands
// back is freed if the resource is a shared one (section 0xFF).
void cWorldCache::removeBxStreamData(unsigned int page, eBxStreamDataType type, tResourceID id)
{
    unsigned int section = id.m_Section;
    unsigned int index = id.m_Index;
    cWorldCacheTable* table;
    if (section == 0xFF) {
        table = m_pSharedCacheTable;
    } else {
        table = m_pSectionCacheTable[section];
    }
    char* data = static_cast<char*>(table->testDecrement(type, index, true));
    if (data) {
        if (data == cStreamMan::NULLCHUNK()) {
            data = mp_ChunkResolve->unresolve(type, id, 0);
        } else {
            data = mp_ChunkResolve->unresolve(type, id, data);
        }
        if (data && section == 0xFF) {
            onlineDelete(data);
        }
    }
}

void cWorldCache::activateSectionPatches(unsigned int section)
{
    unsigned int numPatches = getNumPatches(section);
    cWorldCacheTable* table = m_pSectionCacheTable[section];
    for (unsigned int i = 0; i < numPatches; i++) {
        static_cast<tPatchRecord*>(table->get(kBxStreamData_Patch, i))->m_sSurfaceFlags |= 0x40;
    }
}

} // namespace ssx::online::ssx3::game
