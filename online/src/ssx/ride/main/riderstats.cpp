// Copied from SSX (2000)'s decomp (main/riderstats.cpp): changed only to run in SSX Online (// ONLINE:); the abilities of a rider in a race.
#include "main/gametable.h"
#include "../rider_stats.h"

namespace ssx::online::ssx1::ride {
#include "main/riderstats_data.inc"

// The four shown stats, from the sixteen abilities.
void cGameData::averageStats(unsigned char* out, const unsigned char* values)
{
    for (int i = 0; i < 4; i++) {
        int sum = 0;
        int count = kStatAverages[i].Count;
        for (int j = 0; j < count; j++) {
            sum += values[kStatAverages[i].Abilities[j]];
        }
        out[i] = sum / count;
    }
}

void averageRiderStats(unsigned char* out, const unsigned char* values) { static_assert(kRiderAbilities == kNumAbilities); cGameData().averageStats(out, values); } // ONLINE: for the menus

// ONLINE: the best of a rider's boards of the same kind as this one, so that among those a board is chosen for its looks.
static const tBoardInfo* bestOfKind(const tBoardInfo (&boards)[11], int board)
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

// Sets up a player's place in a race. ONLINE: without a circuit's special board and what is loaded from which file, and the
// stats a player has won (tRiderProgress::ScaledStats) are a share of what there is to win.
void cGameData::setupRacePlayer(int index, const tRiderDef* def, int boardIndex, float rise, bool levelBoards)
{
    tRosterEntry* player = &Roster.Players[index];
    const tBoardInfo* boardInfo = levelBoards ? bestOfKind(gBoardInfo[def->Rider].Boards, boardIndex) : &gBoardInfo[def->Rider].Boards[boardIndex]; // ONLINE: levelBoards
    setupRacePlayer(index, def);
    player->Rider = 0;
    player->BoardKind = static_cast<tBoardKind>(boardInfo->Kind);
    MEM_copy(player->Stats, def->Stats, 0x10);
    unsigned char averages[4];
    averageStats(averages, def->Stats);
    for (int i = 0; i < 4; i++) {
        float bonus = boardInfo->Bonuses[i] * 0.15f;
        float extra;
        if (averages[i] == 100) {
            extra = 0.0f;
        } else {
            extra = rise * static_cast<float>(def->StatScale[i] - averages[i]) / static_cast<float>(100 - averages[i]);
        }
        for (int j = 0; j < kStatAverages[i].Count; j++) {
            int k = kStatAverages[i].Abilities[j];
            float stat = def->Stats[k];
            player->Stats[k] = static_cast<int>(bonus + (stat + extra * (100.0f - stat)) * 0.75f);
        }
    }
    for (int s = 0; s < 0x10; s++) {
        player->Stats[s] = static_cast<int>(static_cast<float>(player->Stats[s])) * 255 / 100;
    }
}

// Sets up a computer rider's.
void cGameData::setupRacePlayer(int index, const tRiderDef* def)
{
    tRosterEntry* player = &Roster.Players[index];
    MEM_fill(player, 0, sizeof(*player));
    player->Index = index;
    strncpy(player->Name, def->Name, sizeof(player->Name) - 1);
    player->RiderRecord = def->Rider;
    player->Unknown1E = def->Unknown1C;
    player->Height = def->Height;
    player->Weight = def->Weight;
    player->Goofy = def->Stance;
    player->BoardKind = def->BoardKind;
    player->TrickSet = def->TrickSet;
    player->Scale = def->Scale;
    player->Speaker = def->Speaker;
    player->StartBoost = 0.0f;
    player->WalksWithoutBoard = kFalse;
    player->Rider = -1;
    player->Unknown55 = -1;
    player->Unknown56 = -1;
    MEM_copy(player->Stats, def->Stats, 0x10);
    for (int s = 0; s < 0x10; s++) {
        player->Stats[s] = static_cast<int>(static_cast<float>(player->Stats[s])) * 255 / 100;
    }
}

} // namespace ssx::online::ssx1::ride
