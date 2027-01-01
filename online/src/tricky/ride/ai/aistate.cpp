// Copied from SSX Tricky's decomp (ai/aistate.cpp): changed only to run in SSX Online (// ONLINE:); who is where in the race.
#include "ai/aistate.h"
#include "ai/boarder.h"
#include "main/gamedata.h"
#include "math/eamath.h"
#include "outside.h"

namespace ssx::online::tricky::ride {
// ONLINE: SORT_shell (realcore/system/cmn/ssort.cpp): sorts keys in descending order and moves order's values along with them.
static void SORT_shell(int count, int* keys, int* order)
{
    for (int i = 1; i < count; i++) {
        int key = keys[i];
        int value = order[i];
        int j = i - 1;
        for (; j >= 0 && keys[j] < key; j--) {
            keys[j + 1] = keys[j];
            order[j + 1] = order[j];
        }
        keys[j + 1] = key;
        order[j + 1] = value;
    }
}

void UpdateRankingPlacement(cAI& ai)
{
    int order[kMaxRiders];
    int keys[kMaxRiders];
    if (ai.Tick % 6 != 0) {
        return;
    }
    if (ai.NumberOfRidersAllocated < 2 || !ai.NumberOfPlayersAllocated) {
        return;
    }
    // What the mode ranks the riders by.
    int mode = gGameData.Roster.Mode;
    int i;
    for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
        const tRiderStats& score = ai.Boarders[i]->RiderMetrix.Totals;
        order[i] = i;
        switch (mode) {
        case kGameModePracticeKnockdown:
            keys[i] = score.NumFrags - score.NumDeaths;
            break;
        case kGameModePracticeShowoff:
        case kGameModeCircuitShowoff:
            keys[i] = score.TotalPoints;
            break;
        case kGameModeLesson:
            keys[i] = i;
            break;
        case kGameModePracticeFreeride:
        case kGameModePracticeRace:
        case kGameModeCircuitRace:
        case kGameModePracticeTimedRace:
        default: {
            cBoarder* rider = ai.Boarders[i];
            if (rider->FinishTime >= 0) {
                keys[i] = 0x7FFFFFFF - rider->FinishTime; // ahead of all who still ride
            } else {
                // Within 20 cm of each other, the one who was ahead stays ahead.
                keys[i] = -static_cast<int>(rider->getDistanceLeft() + static_cast<float>(rider->RaceRanking * 20));
            }
            break;
        }
        }
    }
    // Tell the sound who changes places, and give the riders the new ones.
    SORT_shell(ai.NumberOfRidersAllocated, keys, order);
    for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
        if (ai.Boarders[order[i]]->RaceRanking != i) {
            cBoarder* behind = 0;
            cBoarder* ahead = 0;
            if (i > 0) {
                ahead = ai.Boarders[order[i - 1]];
            }
            if (i < ai.NumberOfRidersAllocated - 1) {
                behind = ai.Boarders[order[i + 1]];
            }
            gpBXAudio->ChangePosition(ai.Boarders[order[i]], behind, ahead, ai.Boarders[order[i]]->RaceRanking, i);
        }
        ai.Boarders[order[i]]->RaceRanking = i;
    }
    // By rider: how far the player may be ahead of them (below 0) or behind them, in a single race and in a circuit.
    float raceAhead[6] = {-800.1697f, -1101.8032f, -1415.9347f, -1809.3298f, -3506.754f, -3911.98f};
    float raceBehind[6] = {6030.3633f, 5509.6865f, 5008.2197f, 5000.6826f, 4017.698f, 1508.1605f};
    float circuitAhead[6] = {-1869.0436f, -2147.7544f, -2427.94f, -2937.5317f, -3560.3767f, -4086.2075f};
    float circuitBehind[6] = {5014.8394f, 4519.0815f, 4034.013f, 4097.2847f, 3029.9338f, 2022.4232f};
    switch (mode) {
    case kGameModePracticeKnockdown:
        // Each one keeps near the rider before them, the first one near the second.
        for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
            ai.Boarders[i]->LoCheckOffset = -517.34393f;
            ai.Boarders[i]->HiCheckOffset = 517.34393f;
        }
        ai.Boarders[order[0]]->CheckID = order[1];
        for (i = 1; i < ai.NumberOfRidersAllocated; i++) {
            ai.Boarders[order[i]]->CheckID = order[i - 1];
        }
        // ONLINE: the next one by hits can be anywhere on the course, and the game was never finished for more than two. So
        // everybody goes for somebody near, a player rather than a computer rider, and not all for the same one.
        for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
            cBoarder* rider = ai.Boarders[i];
            if (rider->Driver != kDriver_Computer) {
                continue;
            }
            float best = 1e10f;
            int quarry = -1;
            for (int j = 0; j < ai.NumberOfRidersAllocated; j++) {
                const cBoarder* other = ai.Boarders[j];
                if (j == i || other->FinishTime >= 0) {
                    continue;
                }
                float far = fabsf(rider->DistanceLeft - other->DistanceLeft) + 500.0f;
                for (int k = 0; k < i; k++) {
                    if (ai.Boarders[k]->Driver == kDriver_Computer && ai.Boarders[k]->CheckID == j) {
                        far += 1000.0f;
                    }
                }
                if (other->Driver != kDriver_Computer) {
                    far *= 0.4f;
                }
                if (j == rider->Quarry) {
                    far *= 0.6f;
                }
                if (far < best) {
                    best = far;
                    quarry = j;
                }
            }
            rider->Quarry = quarry;
            rider->CheckID = quarry;
        }
        break;
    case kGameModePracticeRace:
    case kGameModeCircuitRace: {
        // The computer riders are shared out among the players, those in front to the player in front.
        int computers[kMaxRiders];
        int players[kMaxRiders]; // ONLINE: all who are not the computer's
        int numComputers = 0;
        int numPlayers = 0;
        for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
            int index = order[i];
            if (ai.Boarders[index]->Driver == kDriver_Computer) {
                computers[numComputers++] = index;
            } else {
                players[numPlayers++] = index;
            }
        }
        int group = ai.NumberOfRidersAllocated / ai.NumberOfPlayersAllocated;
        int player = 0;
        float length = gPaths.getMainPath()->BaseDistanceLeft;
        if (length <= 0.0f) {
            length = 1.0f;
        }
        // So close to the end a computer behind its player has no limit any more, and one ahead gets a wider one unless the race
        // is easy. The gap moves both limits.
        float finish = 0.0f;
        float gap = 0.0f;
        float finishScale = 1.0f;
        float gapScale = 1.0f;
        switch (gGameData.Roster.Course) {
        case kVenueGaribaldi:
            finish = 140005.72f;
            gap = 1532.3651f;
            break;
        case kVenueSnowdream:
            finish = 125085.09f;
            gap = 907.67194f;
            break;
        case kVenueElysiumAlps:
            finish = 159083.5f;
            gap = 421.18005f;
            break;
        case kVenueMesablanca:
            finish = 138040.55f;
            gap = -504.2323f;
            break;
        case kVenueMerquryCity:
            finish = 142028.88f;
            gap = 503.4722f;
            break;
        case kVenueAlohaIceJam:
            finish = 131061.625f;
            gap = 46.695477f;
            break;
        case kVenuePipedream:
        case kVenueUntracked:
            finish = gap = 0.0f;
            break;
        case kVenueTokyoMegaplex:
            finish = 40011.445f;
            gap = 0.0f;
            break;
        case kVenueAlaska:
            finish = 160036.53f;
            gap = 0.0f;
            break;
        }
        for (i = 0; i < numComputers; i++) {
            cBoarder* rider = ai.Boarders[computers[i]];
            cBoarder* target = ai.Boarders[players[player]];
            float slack = 0.0f;
            rider->CheckID = players[player];
            float done = (length - rider->MinDistanceLeft) / length;
            rider->HiCheckOffset = length;
            rider->LoCheckOffset = -length;
            if (mode == kGameModeCircuitRace) {
                switch (static_cast<unsigned short>(gGameData.Roster.HeatAndCourse)) {
                case kHeat_QuarterFinal:
                    finishScale = 1.0f;
                    gapScale = 0.60011744f;
                    break;
                case kHeat_SemiFinal:
                    finishScale = 0.5f;
                    gapScale = 0.39999962f;
                    break;
                case kHeat_Final:
                    finishScale = 0.0f;
                    gapScale = 0.35052386f;
                    break;
                }
            } else {
                switch (gGameData.Roster.Difficulty) {
                case kDifficultyEasy:
                    finishScale = 1.0f;
                    gapScale = 0.600729f;
                    break;
                case kDifficultyMedium:
                    finishScale = 0.5f;
                    gapScale = 0.4006506f;
                    break;
                case kDifficultyHard:
                    finishScale = 0.0f;
                    gapScale = 0.3501341f;
                    break;
                }
            }
            if (target->RaceRanking > rider->RaceRanking) {
                float limit = mode == kGameModePracticeRace ? raceBehind[computers[i] % 6] : circuitBehind[computers[i] % 6];
                if (limit < 0.0f) {
                    limit = length;
                } else {
                    limit += gapScale * gap;
                }
                rider->HiCheckOffset =
                    limit + (target->MinDistanceLeft < finish ? target->MinDistanceLeft * (1.0f - finishScale)
                        : slack * done);
            } else if (target->MinDistanceLeft < finish) {
                rider->LoCheckOffset = -length;
            } else {
                float limit = mode == kGameModePracticeRace ? raceAhead[computers[i] % 6] : circuitAhead[computers[i] % 6];
                if (limit > 0.0f) {
                    limit = -length;
                } else {
                    limit += gapScale * gap;
                }
                rider->LoCheckOffset = limit - slack * done;
            }
            if ((i + 1) % group == 0) {
                player++;
            }
        }
        break;

    }
    default:
        for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
            ai.Boarders[i]->CheckID = -1;
        }
        break;
    }
}

// Works out how far apart the riders are, and in which direction from each other.
void UpdateGroupAI(cAI& ai)
{
    for (int i = 0; i < ai.NumberOfRidersAllocated; i++) {
        cBoarder* rider = ai.Boarders[i];
        t4Vector position = rider->SphereTree.boundCen;
        for (int j = i + 1; j < ai.NumberOfRidersAllocated; j++) {
            cBoarder* other = ai.Boarders[j];
            t4Vector otherPosition = other->SphereTree.boundCen;
            t4Vector between;
            between = position - otherPosition;
            float distance = EA::Math::fSqrt(between.Vector.X * between.Vector.X + between.Vector.Y * between.Vector.Y);
            rider->Slots[j].XYDist = distance;
            other->Slots[i].XYDist = distance;
            float angle = EA::Math::fATan2(between.Vector.Y, between.Vector.X);
            rider->Slots[j].Theta = minradian(angle + EA::Math::kPi);
            other->Slots[i].Theta = angle;
        }
    }
}

} // namespace ssx::online::tricky::ride
