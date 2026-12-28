// Copied from SSX 3 (the decomp's src/main/sectionman.cpp).
#include "common.h"
#include "outside.h"
#include "main/sectionman.h"
#include "object/skybox.h"
#include "render/irradiance.h"
#include "world/worldcache.h"
#include <algorithm>
#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

int cSectionMan::mStreamBandWidthRates[] = { 256000, 460800, 819200, 819200, 819200 };

tSectionMap cSectionMan::mSectionMap[] = {
    { 0, -1, 0, 0 }, { 1, -1, 0, 0 }, { 2, -1, 0, 0 }, { 3, -1, 0, 0 }, { 4, -1, 0, 0 },
    { 5, -1, 0, 0 }, { 6, -1, 0, 0 }, { 7, -1, 0, 0 }, { 8, -1, 0, 0 }, { 9, -1, 0, 0 },
    { 10, -1, 0, 0 }, { 11, -1, 0, 0 }, { 12, -1, 0, 0 }, { 13, -1, 0, 0 }, { 14, -1, 0, 0 },
    { 15, -1, 0, 0 }, { 16, -1, 0, 0 }, { 17, -1, 0, 0 }, { 18, -1, 0, 0 }, { 19, -1, 0, 0 },
    { 20, -1, 0, 0 }, { 21, -1, 0, 0 }, { 22, -1, 0, 0 }, { 23, -1, 0, 0 }, { 24, -1, 0, 0 },
    { 25, -1, 0, 0 }, { 26, -1, 0, 0 }, { 27, -1, 0, 0 }, { 28, -1, 0, 0 }, { 29, -1, 0, 0 },
    { 30, -1, 0, 0 }, { 31, -1, 0, 0 }, { 32, -1, 0, 0 }, { 33, -1, 0, 0 }, { 34, -1, 0, 0 },
    { 35, -1, 0, 0 }, { 36, -1, 0, 0 }, { 37, -1, 0, 0 }, { 38, -1, 0, 0 }, { 39, -1, 0, 0 },
    { 40, -1, 0, 0 }, { 41, -1, 0, 0 }, { 42, -1, 0, 0 }, { 43, -1, 0, 1 }, { 44, -1, 0, 2 },
    { 45, -1, 0, 2 }, { 46, -1, 0, 2 }, { 47, -1, 0, 2 }, { 48, -1, 0, 2 }, { 49, 0, 0, 0 },
};

tLocationMap cSectionMan::mLocationMap[23] = {
    { kLOCATION_ARA1, 3, 44, 43, { 0, 37, 40, -1, -1, -1 } },
    { kLOCATION_BRA2, 2, 45, 43, { 1, 41, -1, -1, -1, -1 } },
    { kLOCATION_CRA3, 3, 46, 43, { 2, 28, 31, -1, -1, -1 } },
    { kLOCATION_DRA4, 3, 47, 43, { 3, 33, 35, -1, -1, -1 } },
    { kLOCATION_ERA5, 3, 48, 43, { 4, 23, 27, -1, -1, -1 } },
    { kLOCATION_ASS1, 2, 44, 43, { 5, 38, -1, -1, -1, -1 } },
    { kLOCATION_DSS2, 2, 47, 43, { 6, 34, -1, -1, -1, -1 } },
    { kLOCATION_ESS3, 2, 48, 43, { 7, 24, -1, -1, -1, -1 } },
    { kLOCATION_ABA1, 2, 44, 43, { 8, 39, -1, -1, -1, -1 } },
    { kLOCATION_CBA2, 2, 46, 43, { 9, 30, -1, -1, -1, -1 } },
    { kLOCATION_EBA3, 2, 48, 43, { 10, 26, -1, -1, -1, -1 } },
    { kLOCATION_BHP1, 2, 45, 43, { 11, 42, -1, -1, -1, -1 } },
    { kLOCATION_CHP2, 2, 46, 43, { 12, 29, -1, -1, -1, -1 } },
    { kLOCATION_EHP3, 2, 48, 43, { 13, 25, -1, -1, -1, -1 } },
    { kLOCATION_ABC1, 2, 44, 43, { 14, 36, -1, -1, -1, -1 } },
    { kLOCATION_DBC2, 2, 47, 43, { 15, 32, -1, -1, -1, -1 } },
    { kLOCATION_EBC3, 2, 48, 43, { 16, 22, -1, -1, -1, -1 } },
    { kLOCATION_HUB_A, 6, 44, 43, { 17, 37, 38, 39, 35, 36 } },
    { kLOCATION_HUB_B, 4, 45, 43, { 18, 41, 42, 40, -1, -1 } },
    { kLOCATION_HUB_C, 5, 46, 43, { 19, 28, 29, 30, 27, -1 } },
    { kLOCATION_HUB_D, 5, 47, 43, { 20, 33, 34, 31, 32, -1 } },
    { kLOCATION_HUB_E, 6, 48, 43, { 21, 23, 24, 25, 26, 22 } },
    { kLOCATION_DEBUG, 1, -1, -1, { 49, -1, -1, -1, -1, -1 } },
};

tLocationModeMap cSectionMan::mLocationModeMap[] = {
    { kLOCATION_ARA1, kSMMode_Race },
    { kLOCATION_BRA2, kSMMode_Race },
    { kLOCATION_CRA3, kSMMode_Race },
    { kLOCATION_DRA4, kSMMode_Race },
    { kLOCATION_ERA5, kSMMode_Race },
    { kLOCATION_ASS1, kSMMode_SlopeStype },
    { kLOCATION_DSS2, kSMMode_SlopeStype },
    { kLOCATION_ESS3, kSMMode_SlopeStype },
    { kLOCATION_ABA1, kSMMode_BigAir },
    { kLOCATION_CBA2, kSMMode_BigAir },
    { kLOCATION_EBA3, kSMMode_BigAir },
    { kLOCATION_BHP1, kSMMode_HalfPipe },
    { kLOCATION_CHP2, kSMMode_HalfPipe },
    { kLOCATION_EHP3, kSMMode_HalfPipe },
    { kLOCATION_ABC1, kSMMode_TimeChallenge },
    { kLOCATION_DBC2, kSMMode_TimeChallenge },
    { kLOCATION_EBC3, kSMMode_TimeChallenge },
    { kLOCATION_HUB_A, kSMMode_Freeride },
    { kLOCATION_HUB_B, kSMMode_Freeride },
    { kLOCATION_HUB_C, kSMMode_Freeride },
    { kLOCATION_HUB_D, kSMMode_Freeride },
    { kLOCATION_HUB_E, kSMMode_Freeride },
    { kLOCATION_DEBUG, kSMMode_Freeride },
};

// This unit's .sdata string literals (global char arrays in retail; decompiled code refers to some by their D_
// names, so they stay defined).
char D_004A2A18[] = "%s%s";
char D_004A2A20[] = "APBR1";
char D_004A2A28[] = "BPBR1";
char D_004A2A30[] = "CPBR1";
char D_004A2A38[] = "DPBR1";
char D_004A2A40[] = "EPBR1";

cSectionMan::cSectionMan(cGame* game)
{
    mpGame = game;
    init();
}

cSectionMan::~cSectionMan()
{
}

// Maps each BE section to the world section with its file name.
void cSectionMan::init()
{
    cBENewRaceInterface* newRace = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    for (int i = 0; i < 50; i++) {
        mSectionMap[i].iWorldSectionID = -1;
        mSectionMap[i].State = 0;
    }
    mSectionMap[49].iWorldSectionID = 0;
    for (int section = 0; section < 50; section++) {
        for (unsigned int j = 0; j < mpGame->getWorld()->getNumSections(); j++) {
            if (strcmp(newRace->getSectionFile(section), mpGame->getWorld()->getSectionName(j)) == 0) {
                mSectionMap[section].iWorldSectionID = j;
            }
        }
    }
    mMode = kSMMode_None;
    mModeState = kSectionM_Idle;
    mBELocationID = kLOCATION_DEBUG;
    mbLocationIsActivated = false;
    mWaitTransport = false;
    mModeReset = false;
    setStreamReady(true);
    initEventPool();
    mStreamRate = kStreamRate_Default1Player;
    m_bTriggerSkySwap = false;
    m_bSkySwapPending = false;
    m_iNextSkySectionID = -1;
}

// An inline equality test with one side by reference: it gives retail's xori compare, where a plain != loads
// the constant and branches with beq/bne.
static inline bool func_unknownIsSame(int value, const int& other)
{
    return value == other;
}

// Unloads every section the location does not use (the transport section 43 and the skies 44-48 stay),
// then queues the location's sections, its sky (49, the first section past the loop, means none) and its
// transport section, and loads the mode. The PS2 section IDs end before the PSP's, so they are numbers here.
void cSectionMan::load(eBELocationID location, eSectionManMode mode)
{
    eSectionManMode newMode = mode == kSMMode_Default ? mLocationModeMap[location].Mode : mode;
    int sky = 49;
    if (mLocationMap[location].iBESkySectionID >= 0) {
        sky = mLocationMap[location].iBESkySectionID; // ONLINE: there is no Cheats page's sky
    }
    for (int id = 0; id < 50; id++) {
        bool unload = true;
        for (int i = 0; i < mLocationMap[location].iNumSection; i++) {
            if (id == mLocationMap[location].iBESectionID[i]) {
                unload = false;
                break;
            }
        }
        if (static_cast<unsigned int>(id - 44) <= 4) {
            unload = false;
        }
        if (id == 43) {
            unload = false;
        }
        if (unload && !KeepsAll) { // ONLINE
            unloadSection(static_cast<eBESectionID>(id));
        }
    }
    mBELocationID = location;
    mbLocationIsActivated = false;
    for (int i = 0; i < mLocationMap[location].iNumSection; i++) {
        loadSection(static_cast<eBESectionID>(mLocationMap[location].iBESectionID[i]));
    }
    if (!func_unknownIsSame(sky, 49)) {
        m_bTriggerSkySwap = false;
        loadSection(static_cast<eBESectionID>(sky));
    }
    if (mLocationMap[location].iBETransportSectionID >= 0) {
        loadSection(static_cast<eBESectionID>(mLocationMap[location].iBETransportSectionID));
    }
    loadMode(newMode);
}

void cSectionMan::activate(eBELocationID location, eSectionManMode mode)
{
    eSectionManMode newMode = mode == kSMMode_Default ? mLocationModeMap[location].Mode : mode;
    int sky = 49;
    if (mLocationMap[location].iBESkySectionID >= 0) {
        sky = mLocationMap[location].iBESkySectionID; // ONLINE: there is no Cheats page's sky
    }
    for (int id = 0; id < 50; id++) {
        bool unload = true;
        for (int i = 0; i < mLocationMap[location].iNumSection; i++) {
            if (id == mLocationMap[location].iBESectionID[i]) {
                unload = false;
                break;
            }
        }
        if (static_cast<unsigned int>(id - 44) <= 4) {
            unload = false;
        }
        if (id == 43) {
            unload = false;
        }
        if (unload && !KeepsAll) { // ONLINE
            unloadSection(static_cast<eBESectionID>(id));
        }
    }
    mBELocationID = location;
    mbLocationIsActivated = true;
    for (int i = 0; i < mLocationMap[location].iNumSection; i++) {
        activateSection(static_cast<eBESectionID>(mLocationMap[location].iBESectionID[i]));
    }
    setSky(location);
    if (!func_unknownIsSame(sky, 49)) {
        activateSection(static_cast<eBESectionID>(sky));
    }
    if (mLocationMap[location].iBETransportSectionID >= 0) {
        activateSection(static_cast<eBESectionID>(mLocationMap[location].iBETransportSectionID));
    }
    activateMode(newMode);
}

// Whether every section of a location is loaded, including its sky and transport sections.
bool cSectionMan::isLoaded(eBELocationID location)
{
    bool loaded = true;
    for (int i = 0; i < mLocationMap[location].iNumSection; i++) {
        if (!isSectionLoaded(static_cast<eBESectionID>(mLocationMap[location].iBESectionID[i]))) {
            loaded = false;
            break;
        }
    }
    int skySection = mLocationMap[location].iBESkySectionID;
    if (skySection >= 0 && mSectionMap[skySection].iWorldSectionID >= 0) {
        if (!isSectionLoaded(static_cast<eBESectionID>(skySection))) {
            loaded = false;
        }
    }
    int transportSection = mLocationMap[location].iBETransportSectionID;
    if (transportSection >= 0 && mSectionMap[transportSection].iWorldSectionID >= 0) {
        if (!isSectionLoaded(static_cast<eBESectionID>(transportSection))) {
            loaded = false;
        }
    }
    return loaded;
}

bool cSectionMan::isActive(eBELocationID location)
{
    bool result = false;
    if (isLoaded(location)) {
        result = mbLocationIsActivated != 0;
    }
    return result;
}

// Queues a section to load. The PS2 has nine section states and the PSP names fit only seven, so the states
// are numbers here: 5 goes back to 1 (an unload not started yet is cancelled), 0 and 7 go to 3.
void cSectionMan::loadSection(eBESectionID id)
{
    if (mSectionMap[id].iWorldSectionID >= 0) {
        bool changed = false;
        switch (mSectionMap[id].State) {
        case 5:
            mSectionMap[id].State = 1;
            changed = true;
            break;
        case 0:
        case 7:
            mSectionMap[id].State = 3;
            changed = true;
            break;
        case 1:
        case 2:
        case 3:
        case 4:
        case 6:
        case 8:
            break;
        }
        if (changed) {
            addActiveEvent(id);
        }
    }
}

// Makes a section active, or queues it to be (state numbers as in loadSection). Retail keeps the three
// cases that set 4 as separate blocks, in this order.
void cSectionMan::activateSection(eBESectionID id)
{
    if (mSectionMap[id].iWorldSectionID >= 0) {
        bool changed = false;
        switch (mSectionMap[id].State) {
        case 0:
            mSectionMap[id].State = 4;
            changed = true;
            break;
        case 7:
            mSectionMap[id].State = 4;
            changed = true;
            break;
        case 3:
            mSectionMap[id].State = 4;
            changed = true;
            break;
        case 6:
            mSectionMap[id].State = 8;
            changed = true;
            break;
        case 1:
        case 5:
            mSectionMap[id].State = 2;
            mpGame->getWorld()->activateSection(mSectionMap[id].iWorldSectionID);
            changed = true;
            break;
        case 2:
        case 4:
        case 8:
            break;
        }
        if (changed) {
            addActiveEvent(id);
        }
    }
}

// Queues a section to unload: 3 (load not started) goes back to 0; 1, 2 and 6 go to 5. See loadSection.
void cSectionMan::unloadSection(eBESectionID id)
{
    if (mSectionMap[id].iWorldSectionID >= 0) {
        bool changed = false;
        switch (mSectionMap[id].State) {
        case 3:
            mSectionMap[id].State = 0;
            changed = true;
            break;
        case 1:
        case 2:
        case 6:
            mSectionMap[id].State = 5;
            changed = true;
            break;
        case 0:
        case 4:
        case 5:
        case 7:
        case 8:
            break;
        }
        if (changed) {
            addActiveEvent(id);
        }
    }
}

// Queues the pre-load of a game mode's sections, unless one is already in progress.
void cSectionMan::loadMode(eSectionManMode mode)
{
    if (mode != kSMMode_None && mModeState == kSectionM_Idle) {
        mMode = mode;
        mModeState = kSectionM_PreLoadQueue;
    }
}

// Marks the preloaded (or still preloading) mode as the one to switch to.
void cSectionMan::activateMode(eSectionManMode mode)
{
    if (mode == kSMMode_None) {
        return;
    }
    switch (mModeState) {
    case kSectionM_Idle:
        mModeState = kSectionM_PreLoadQueueWait;
        mMode = mode;
        break;
    case kSectionM_PreLoadQueue:
        mModeState = kSectionM_PreLoadQueueWait;
        break;
    case kSectionM_PreLoading:
        mModeState = kSectionM_PreLoadingWait;
        break;
    case kSectionM_PreLoadQueueWait:
    case kSectionM_PreLoadingWait:
        break;
    }
}

extern const char D_0047B470[]; // "data/worlds/_"
extern const char D_0047B480[]; // "data/worlds/"
extern char D_004A2A18[]; // the section file name format

// Steps the queued section events through their states (numbers as in loadSection), starts the queued loads
// when nothing is unloading, then picks the streaming rate and advances the mode preload.
void cSectionMan::update()
{
    if (m_bSkySwapPending) {
        skySwap();
    }
    tSectionManEvent* event = getNextActiveEvent(0);
    tSectionManEvent* previous = 0;
    if (event == 0 && mModeState == kSectionM_Idle) {
        return;
    }
    bool unloading = false;
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    bool busy = false;
    bool activating = false;
    bool queued = false;
    while (event) {
        int id = event->SectionID;
        bool remove = false;
        unsigned int worldSection = mSectionMap[id].iWorldSectionID;
        switch (mSectionMap[id].State) {
        case 7:
            if (mpGame->getWorld()->m_pWorldCache->m_WorldView.isSectionUnLoaded(worldSection)) {
                mSectionMap[id].State = 0;
            } else {
                unloading = true;
            }
            break;
        case 5:
            if (mpGame->getWorld()->m_pWorldCache->m_WorldView.unloadSection(worldSection)) {
                mSectionMap[id].State = 7;
                mpGame->sectionUnloading(worldSection);
            }
            unloading = true;
            break;
        case 6:
            if (mpGame->getWorld()->m_pWorldCache->m_WorldView.isSectionLoaded(worldSection)) {
                mSectionMap[id].State = 1;
                mpGame->sectionLoaded(worldSection);
            } else {
                busy = true;
            }
            break;
        case 8:
            if (mpGame->getWorld()->m_pWorldCache->m_WorldView.isSectionLoaded(worldSection)) {
                mSectionMap[id].State = 2;
                mpGame->sectionLoaded(worldSection);
                mpGame->getWorld()->m_pWorldCache->m_WorldView.activateSection(worldSection);
            } else {
                busy = true;
                activating = true;
            }
            break;
        case 3:
            queued = true;
            break;
        case 4:
            queued = true;
            activating = true;
            break;
        case 1:
            if (race->getSectionType(id) == kSECTIONTYPE_SKY) {
                skyLoadComplete(static_cast<eBESectionID>(id));
            }
            remove = true;
            break;
        case 2:
            if (race->getSectionType(id) == kSECTIONTYPE_SKY) {
                skyLoadComplete(static_cast<eBESectionID>(id));
            }
            if (m_bSkySwapPending) {
                skySwap();
            }
            remove = true;
            break;
        case 0:
            remove = true;
            break;
        }
        if (remove) {
            removeActiveEvent(previous, event);
            event = previous;
        }
        previous = event;
        event = getNextActiveEvent(previous);
    }
    if (!unloading && queued) {
        event = getNextActiveEvent(0);
        const char* path = mpGame->getWorld()->getNumSections() > 1 ? D_0047B470 : D_0047B480;
        while (event) {
            int id = event->SectionID;
            unsigned int worldSection = mSectionMap[id].iWorldSectionID;
            char name[256];
            sprintf(name, D_004A2A18, path, race->getSectionFile(id));
            int* state = &mSectionMap[id].State;
            if (*state == 3) {
                if (mpGame->getWorld()->m_pWorldCache->m_WorldView.loadSection(
                        worldSection, cWorldCache::m_SectionLoadPriority[mSectionMap[id].Priority])) {
                    *state = 6;
                    busy = true;
                }
            } else if (*state == 4) {
                if (mpGame->getWorld()->m_pWorldCache->m_WorldView.loadSection(
                        worldSection, cWorldCache::m_SectionLoadPriority[mSectionMap[id].Priority])) {
                    *state = 8;
                    busy = true;
                    activating = true;
                }
            }
            event = getNextActiveEvent(event);
        }
    }
    if (busy) {
        mStreamRate = kStreamRate_NormalLoad1;
    } else if (!mbLocationIsActivated) {
        mStreamRate = kStreamRate_NormalLoad2;
    } else {
        cWorldView& view = mpGame->getWorld()->m_pWorldCache->m_WorldView;
        if (!view.m_StreamFocus[0].m_bActive) {
            mStreamRate = kStreamRate_Default1Player;
        } else if (view.m_StreamFocus[1].m_bActive) {
            mStreamRate = kStreamRate_Default2Player;
        } else {
            mStreamRate = kStreamRate_Default1Player;
        }
    }
    bool waiting = false;
    switch (mModeState) {
    case kSectionM_Idle:
        break;
    case kSectionM_PreLoadQueue:
        preLoadMode();
        mModeState = kSectionM_PreLoading;
        break;
    case kSectionM_PreLoading:
        break;
    case kSectionM_PreLoadQueueWait:
        preLoadMode();
        waiting = true;
        mModeState = kSectionM_PreLoadingWait;
        break;
    case kSectionM_PreLoadingWait:
        if (activating) {
            waiting = true;
        } else if (isPreLoadModeDone()) {
            changeMode();
            mModeState = kSectionM_Idle;
            mMode = kSMMode_None;
        } else {
            waiting = true;
        }
        break;
    }
    if (activating || waiting) {
        m_bStreamReady = false;
        mStreamRate = kStreamRate_WaitLoad;
    } else {
        m_bStreamReady = true;
    }
    int focuses = 0; // ONLINE: the rates are for two views at most
    for (const tStreamFocusInfo& focus : mpGame->getWorld()->m_pWorldCache->m_WorldView.m_StreamFocus) {
        focuses += focus.m_bActive;
    }
    mpGame->getWorld()->m_pWorldCache->m_StreamMan.setBandWidthLimit(mStreamBandWidthRates[mStreamRate] * std::max(focuses, 2) / 2);
}

// A new sky has streamed in: activates it and leaves the swap pending.
void cSectionMan::skyLoadComplete(eBESectionID id)
{
    if (m_iNextSkySectionID != id) {
        m_iNextSkySectionID = id;
        activateSection(id);
        m_bSkySwapPending = true;
    }
}

// Unloads the other sky sections (IDs 44 to 48), then moves the sky box to the new one.
void cSectionMan::skySwap()
{
    if (!m_bSkySwapPending) {
        return;
    }
    if (m_bTriggerSkySwap) {
        for (int i = 44; i < 49; i++) {
            if (i != m_iNextSkySectionID && !KeepsAll) { // ONLINE
                unloadSection(static_cast<eBESectionID>(i));
            }
        }
        int worldSectionId = mSectionMap[m_iNextSkySectionID].iWorldSectionID;
        if (mpGame->getSkyBox()->getSection() != worldSectionId) {
            mpGame->getSkyBox()->reset();
            mpGame->getSkyBox()->setSection(worldSectionId);
        }
        m_iNextSkySectionID = -1;
        m_bSkySwapPending = false;
        m_bTriggerSkySwap = false;
    }
}

bool cSectionMan::isSectionLoaded(eBESectionID id)
{
    // States 1 and 2 are kSection_LoadQueue and kSection_Loading in the PSP enum.
    return mSectionMap[id].State == 1 || mSectionMap[id].State == 2;
}

// The world section of a location's first section.
int cSectionMan::getWorldSectionIDFromBELocationID(eBELocationID location)
{
    return mSectionMap[mLocationMap[location].iBESectionID[0]].iWorldSectionID;
}

int cSectionMan::getWorldSectionIDFromBESectionID(eBESectionID id)
{
    return mSectionMap[id].iWorldSectionID;
}

// Returns the number of sections (50) when no section maps to the world section.
int cSectionMan::getBESectionIDFromWorldSectionID(int worldSectionID)
{
    for (int i = 0; i < 50; i++) {
        if (worldSectionID == mSectionMap[i].iWorldSectionID) {
            return i;
        }
    }
    return 50;
}

void cSectionMan::gotoLocation(eBELocationID location)
{
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    if (race->getGamePath() == kGAMEPATH_WORLDCIRCUIT) {
        activate(location, kSMMode_Freeride);
        mModeReset = true;
    }
}

// Lights the world with the irradiance set of the location's peak.
void cSectionMan::setSky(eBELocationID location)
{
    switch (location) {
    case kLOCATION_ARA1:
    case kLOCATION_ASS1:
    case kLOCATION_ABA1:
    case kLOCATION_ABC1:
    case kLOCATION_HUB_A:
        cIrradianceDataBase::GetTheDataBase().SetDefaultIDByName("APBR1");
        break;
    case kLOCATION_BRA2:
    case kLOCATION_BHP1:
    case kLOCATION_HUB_B:
        cIrradianceDataBase::GetTheDataBase().SetDefaultIDByName("BPBR1");
        break;
    case kLOCATION_CRA3:
    case kLOCATION_CBA2:
    case kLOCATION_CHP2:
    case kLOCATION_HUB_C:
        cIrradianceDataBase::GetTheDataBase().SetDefaultIDByName("CPBR1");
        break;
    case kLOCATION_DRA4:
    case kLOCATION_DSS2:
    case kLOCATION_DBC2:
    case kLOCATION_HUB_D:
        cIrradianceDataBase::GetTheDataBase().SetDefaultIDByName("DPBR1");
        break;
    case kLOCATION_ERA5:
    case kLOCATION_ESS3:
    case kLOCATION_EBA3:
    case kLOCATION_EHP3:
    case kLOCATION_EBC3:
    case kLOCATION_HUB_E:
        cIrradianceDataBase::GetTheDataBase().SetDefaultIDByName("EPBR1");
        break;
    default:
        cIrradianceDataBase::GetTheDataBase().SetDefaultIDByName("APBR1");
        break;
    }
}

// Chains the whole event pool into the free list. 49 is the "no section" ID.
void cSectionMan::initEventPool()
{
    m_pFreeEventList = &m_EventPool[0];
    for (int i = 0; i < 50; i++) {
        m_EventPool[i].SectionID = kSECTION_SKY_F;
        m_EventPool[i].pNext = &m_EventPool[i + 1];
    }
    m_EventPool[50].SectionID = kSECTION_SKY_F;
    m_EventPool[50].pNext = 0;
    m_pActiveEventList = 0;
    m_iNumActiveEvent = 0;
}

// Takes the first event off the free list.
tSectionManEvent* cSectionMan::allocEvent()
{
    tSectionManEvent* event = m_pFreeEventList;
    m_pFreeEventList = event->pNext;
    return event;
}

void cSectionMan::freeEvent(tSectionManEvent* event)
{
    event->pNext = m_pFreeEventList;
    m_pFreeEventList = event;
}

// Moves the section's event to the end of the active list, dropping any queued one for it.
void cSectionMan::addActiveEvent(eBESectionID id)
{
    tSectionManEvent* event = m_pActiveEventList;
    tSectionManEvent* previous = 0;
    while (event) {
        if (event->SectionID == id) {
            tSectionManEvent* next = event->pNext;
            removeActiveEvent(previous, event);
            event = next;
        } else {
            previous = event;
            event = event->pNext;
        }
    }
    event = allocEvent();
    event->SectionID = id;
    event->pNext = 0;
    if (previous) {
        previous->pNext = event;
    } else {
        m_pActiveEventList = event;
    }
    m_iNumActiveEvent++;
}

// Walks the active event list: pass 0 to get the first event.
tSectionManEvent* cSectionMan::getNextActiveEvent(tSectionManEvent* event)
{
    if (event) {
        return event->pNext;
    }
    return m_pActiveEventList;
}

// The previous event is 0 when the event is the first one.
void cSectionMan::removeActiveEvent(tSectionManEvent* previous, tSectionManEvent* event)
{
    if (previous == 0) {
        m_pActiveEventList = event->pNext;
    } else {
        previous->pNext = event->pNext;
    }
    freeEvent(event);
    m_iNumActiveEvent--;
}

} // namespace ssx::online::ssx3::game
