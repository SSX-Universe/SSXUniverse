// Copied from SSX (2000)'s decomp (main/textids.h): the numbers of the game's texts that are used here.
#ifndef HUD1_TEXTIDS_H
#define HUD1_TEXTIDS_H

namespace ssx::online::ssx1::hud {
enum tTextId {
    kOvDidNotFinish = 0x0,
    kOvNotApplicable = 0x1,
    kOvShowoffResults = 0xC,
    kOvSingleEventResults = 0xF,
    kOvKnockdownResults = 0x10, // descriptive name
    kOvTitleRank = 0x11,
    kOvTitleName = 0x12,
    kOvTitleTime = 0x14,
    kOvTitlePoints = 0x15,
    kOvTitleHits = 0x17,  // descriptive name
    kOvTitleFalls = 0x18, // descriptive name
    kResultsStylePoints = 0x2C,
    kResultBiggestAir = 0x2D,
    kResult180s = 0x2E,
    kResultFlips = 0x2F,
    kResultGrabs = 0x30,
    kResultRails = 0x31,
    kResultBestTrick = 0x32,
    kOvNewRecord = 0x69, // descriptive name
    kOvOptionContinue = 0x70,
    kOvOptionRestart = 0x72,
    kOvOptionQuit = 0x73, // descriptive name
    kNumTextIds
};
} // namespace ssx::online::ssx1::hud

#endif
