// Copied from SSX Tricky's decomp (main/riderstats.cpp, with the trick book of main/gamedata.cpp): changed only to run in SSX Online (// ONLINE:); the abilities of a rider in a race.
#include "main/riderstats.h"
#include "main/gamedata.h"
#include "bx/bxutil.h"
#include "math/eamath.h"

namespace ssx::online::tricky::ride {
// Descriptive name: Which of a rider's sixteen abilities a stat averages.
struct tStatSources {
    /* 0x0 */ int Count;
    /* 0x4 */ int Indices[3];
};

extern tStatSources kStatAttributes[kNumStats];

#include "main/riderstats_data.inc"

static void averageStats(unsigned char* out, const unsigned char* values)
{
    for (int i = 0; i < kNumStats; i++) {
        int count = kStatAttributes[i].Count;
        int sum = 0;
        for (int j = 0; j < count; j++) {
            sum += values[kStatAttributes[i].Indices[j]];
        }
        out[i] = sum / count;
    }
}

// ONLINE: what setupPlayer changes for the character of the cheat, after setupEntry; his models come with him.
void cGameData::setupCheatCharacter(int index)
{
    tRosterEntry* entry = &Roster.Entries[index];
    const tRiderRecord* record = &riderRecord(entry->Rider);
    entry->Speaker = 12;
    for (int i = 0; i < kNumStats; i++) {
        for (int j = 0; j < kStatAttributes[i].Count; j++) {
            entry->Stats[kStatAttributes[i].Indices[j]] = record->StatScale[i] * 255 / 100;
        }
    }
}

// ONLINE: the best of a rider's boards of the same kind as this one, so that among those a board is chosen for its looks.
static const tBoardInfo* bestOfKind(const tBoardInfo (&boards)[kNumBoards], int board)
{
    const auto worth = [](const tBoardInfo& b) { return b.Bonuses[0] + b.Bonuses[1] + b.Bonuses[2] + b.Bonuses[3]; };
    const tBoardInfo* best = &boards[board];
    for (const tBoardInfo& other : boards) {
        if (other.Kind == best->Kind && worth(other) > worth(*best)) {
            best = &other;
        }
    }
    return best;
}

// ONLINE: cRosterFiller::setupPlayer and setupComputer, without the files that the model comes from. amount is how much of what
// the points of a player's career can add to the rider's own stats they have, 0 to 1: up to the rider's StatScale, never to 100.
void cGameData::setupEntry(int index, int rider, int board, bool isGoofy, float amount, bool isPlayer, bool levelBoards)
{
    tRosterEntry* entry = &Roster.Entries[index];
    const tRiderRecord* record = &riderRecord(rider);
    const tBoardInfo* info = levelBoards ? bestOfKind(gBoardInfo[rider], board) : &riderBoard(rider, board); // ONLINE: levelBoards
    MEM_fill(entry, 0, sizeof(*entry));
    entry->Index = index;
    entry->Rider = record->Rider;
    entry->AnimRider = record->Rider;
    entry->Weight = record->Weight;
    entry->TrickSet = record->TrickSet;
    entry->Scale = record->Scale;
    entry->Speaker = record->Speaker;
    entry->IsGoofy = isGoofy;
    entry->SlotId = isPlayer ? index : -1;
    entry->Slot = entry->SlotId;
    entry->PadConfig = isPlayer ? 0 : -1;
    entry->BoardKind = info->Kind;
    entry->Unknown67 = entry->Unknown66 = -1;
    MEM_copy(entry->Stats, record->Stats, kNumAbilities);
    unsigned char stats[kNumStats];
    averageStats(stats, record->Stats);
    for (int i = 0; i < kNumStats; i++) {
        float bonus = info->Bonuses[i] * 0.2f;
        // ONLINE: ScaledStats is that share of the way from what they begin with to their most.
        float rise = stats[i] >= 100 ? 0.0f : amount * static_cast<float>(record->StatScale[i] - stats[i]) / static_cast<float>(100 - stats[i]);
        for (int j = 0; j < kStatAttributes[i].Count; j++) {
            int source = kStatAttributes[i].Indices[j];
            float start = record->Stats[source];
            if (isPlayer) {
                entry->Stats[source] = EA::Math::floatToInt(bonus + (start + rise * (100.0f - start)) * 0.8f);
            } else {
                entry->Stats[source] = EA::Math::floatToInt(start + rise * (100.0f - start));
            }
        }
    }
    // From 0 to 100 into 0 to 255.
    for (int k = 0; k < kNumAbilities; k++) {
        entry->Stats[k] = EA::Math::floatToInt(entry->Stats[k]) * 255 / 100;
    }
    for (int i = 0; i < kMaxRiders; i++) {
        entry->Opinions[i].MaxAnger = 100;
        entry->Opinions[i].AngerLimit = 100;
    }
}

int tTrickBook::isPageComplete(int page)
{
    return countDoneOnPage(page) == getPageSize(page);
}

int tTrickBook::countCompletePages()
{
    int page = 0;
    while (isPageComplete(page)) {
        page++;
    }
    return page;
}

int getPage(int trick)
{
    if (trick < 5) {
        return 0;
    } else if (trick < 10) {
        return 1;
    } else if (trick < 15) {
        return 2;
    } else if (trick < 20) {
        return 3;
    } else if (trick <= 24) {
        return 4;
    }
    return 5;
}

// Every page of a trick book has five tricks.
int getPageSize(int page)
{
    return 5;
}

int getFirstOfPage(int page)
{
    switch (page) {
    case 0:
        return 0;
    case 1:
        return 5;
    case 2:
        return 10;
    case 3:
        return 15;
    case 4:
        return 20;
    case 5:
        return 25;
    case 6:
        return 30;
    default:
        return 0;
    }
}

int tTrickBook::countDoneOnPage(int page)
{
    int done = 0;
    for (int i = 0; i < getPageSize(page); i++) {
        if (isDone(i + getFirstOfPage(page))) {
            done++;
        }
    }
    return done;
}

int tTrickBook::getFirstNotDone()
{
    for (int trick = 0; trick < 30; trick++) {
        if (!isDone(trick)) {
            return trick;
        }
    }
    return -1;
}

int tTrickBook::isDone(int trick)
{
    if (!((Done >> trick) & 1) && !((Unknown04 >> trick) & 1)) {
        return 0;
    }
    return 1;
}

} // namespace ssx::online::tricky::ride
