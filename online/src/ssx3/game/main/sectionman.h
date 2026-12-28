// Copied from SSX 3 (the decomp's src/main/sectionman.h).
#ifndef MAIN_SECTIONMAN_H
#define MAIN_SECTIONMAN_H

#include "common.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

class cGame;

// A queued section (streaming area) event. Size 0x8 on PS2; the PSP build adds a bActive flag in front
// (size 0xC).
struct tSectionManEvent {
    /* 0x0 */ int SectionID;  // eBESectionID
    /* 0x4 */ tSectionManEvent* pNext;
};

// A location's sections. Size 0x28.
struct tLocationMap {
    /* 0x00 */ eBELocationID LocationID;
    /* 0x04 */ int iNumSection;
    /* 0x08 */ int iBESkySectionID;
    /* 0x0C */ int iBETransportSectionID;
    /* 0x10 */ int iBESectionID[6];
};

// A BE section's world section and streaming state. Size 0x10.
struct tSectionMap {
    /* 0x0 */ int SectionID; // eBESectionID
    /* 0x4 */ int iWorldSectionID;
    /* 0x8 */ int State;
    /* 0xC */ int Priority;
};

// Streams world sections in and out. Only the members used by decompiled code are declared.
// Which part of loading a game mode's sections is in progress.
enum eSectionModeState {
    kSectionM_Idle = 0,
    kSectionM_PreLoadQueue = 1,
    kSectionM_PreLoading = 2,
    kSectionM_PreLoadQueueWait = 3,
    kSectionM_PreLoadingWait = 4,
};

enum eSectionManMode {
    kSMMode_None = 0,
    kSMMode_Freeride = 1,
    kSMMode_Race = 2,
    kSMMode_SlopeStype = 3,
    kSMMode_BigAir = 4,
    kSMMode_HalfPipe = 5,
    kSMMode_TimeChallenge = 6,
    kSMMode_Default = 7,
    kSMMode_Num = 8,
};

// A location's default section mode (PSP layout).
struct tLocationModeMap {
    /* 0x0 */ eBELocationID LocationID;
    /* 0x4 */ eSectionManMode Mode;
};

// The streaming bandwidth cSectionMan picks (PSP names; the PS2 picks them the same way: 2 and 3 while
// loading, 1 with both stream focuses active). Indexes mStreamBandWidthRates.
enum eStreamRate {
    kStreamRate_Default1Player = 0,
    kStreamRate_Default2Player = 1,
    kStreamRate_NormalLoad1 = 2,
    kStreamRate_NormalLoad2 = 3,
    kStreamRate_WaitLoad = 4,
    kStreamRate_Num = 5,
};

class cSectionMan {
public:
    bool isBackCountry() const
    {
        return mBELocationID == kLOCATION_ABC1 || mBELocationID == kLOCATION_DBC2 || mBELocationID == kLOCATION_EBC3;
    }
    void preLoadMode();
    void eventbegin(eSectionManMode mode);
    bool isLoaded(eBELocationID location);
    void load(eBELocationID location, eSectionManMode mode);
    void activate(eBELocationID location, eSectionManMode mode);
    void update();
    // Whether the location is loaded and activated (PS2 only; no PSP name).
    bool isActive(eBELocationID location);
    // In the free-ride path (path 0), activates the location for free ride and asks for a mode reset (PS2 only).
    void gotoLocation(eBELocationID location);
    void changeMode();
    void setSky(eBELocationID location);
    static tLocationMap mLocationMap[23];
    static tLocationModeMap mLocationModeMap[];
    static tSectionMap mSectionMap[];
    static int mStreamBandWidthRates[]; // bytes per second for each mStreamRate

    int getWorldSectionIDFromBELocationID(eBELocationID location);
    int getBESectionIDFromWorldSectionID(int worldSectionID);
    int getWorldSectionIDFromBESectionID(eBESectionID id);
    bool isSectionLoaded(eBESectionID id);
    void loadSection(eBESectionID id);
    cSectionMan(cGame* game);
    void init();
    void initEventPool();
    tSectionManEvent* allocEvent();
    void addActiveEvent(eBESectionID id);
    tSectionManEvent* getNextActiveEvent(tSectionManEvent* event);
    void freeEvent(tSectionManEvent* event);
    void removeActiveEvent(tSectionManEvent* previous, tSectionManEvent* event);
    bool isPreLoadModeDone();
    void activateSection(eBESectionID id);
    void skyLoadComplete(eBESectionID id);
    void unloadSection(eBESectionID id);
    void skySwap();
    void tiggerskyswap() { m_bTriggerSkySwap = true; } // PSP spelling
    void loadMode(eSectionManMode mode);
    void activateMode(eSectionManMode mode);
    ~cSectionMan(); // Add destructor declaration

    // The event pool comes first, as in the PSP build: 51 events on PS2 (0x198 bytes), 61 on PSP.
    /* 0x000 */ tSectionManEvent m_EventPool[51];
    /* 0x198 */ tSectionManEvent* m_pFreeEventList;
    /* 0x19C */ tSectionManEvent* m_pActiveEventList;
    /* 0x1A0 */ int m_iNumActiveEvent;
    /* 0x1A4 */ bool m_bTriggerSkySwap;  // PSP 0x2E8
    /* 0x1A8 */ bool m_bSkySwapPending; // PSP 0x2E9
    /* 0x1AC */ int m_iNextSkySectionID; // eBESectionID; PSP 0x2EC
    /* 0x1B0 */ cGame* mpGame; // PSP 0x2F0
    /* 0x1B4 */ eSectionModeState mModeState; // PSP 0x2F4
    /* 0x1B8 */ eSectionManMode mMode; // PSP 0x2F8
    /* 0x1BC */ eBELocationID mBELocationID;
    /* 0x1C0 */ bool mbLocationIsActivated; // PSP 0x300
    /* 0x1C4 */ int mStreamRate;            // eStreamRate; PSP 0x304
    /* 0x1C8 */ bool mWaitTransport;        // PSP 0x308
    /* 0x1CC */ bool mModeReset;            // PSP 0x309
    /* 0x1D0 */ bool m_bStreamReady;        // PSP 0x30A
    void setStreamReady(bool ready) { m_bStreamReady = ready; }
    bool isStreamReady() { return m_bStreamReady; } // PSP name
    // ONLINE: with several players at one window nothing they have been on goes, as somebody may still be there.
    bool KeepsAll = false;
};
} // namespace ssx::online::ssx3::game

#endif /* MAIN_SECTIONMAN_H */
