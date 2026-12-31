// Copied from SSX (2000)'s decomp (ai/aistate.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "ai/riderplayer.h"
#include "intersect/worldboarder.h"
#include "ai/computer.h"
#include "math/eamath.h"
#include "path/pathsys.h"
#include "main/gametable.h"
#include "outside.h"

namespace ssx::online::ssx1::ride {
// Descriptive name: the statistics in the rider's scoring state. Retail works out the state's address first, which
// cBoarder's getRaceStats doesn't.
static inline const tRiderResult* getStats(const cRiderMetrix* scoring)
{
    return ps2_ptr_cast<const tRiderResult*>(&scoring->SpinDegs);
}

// Descriptive name: the middle of the rider's spheres.
static inline const t4Vector& getCentre(const cBoarder* rider)
{
    return rider->SphereTree.boundCen;
}
// Descriptive name: the angle of the vector (x, y), from fATan.
static inline float arcTangent(float y, float x)
{
    if (x == 0.0f) {
        if (y == 0.0f) {
            return y;
        }
        if (0.0f <= y) {
            return 1.57079637f;
        }
        return -1.57079637f;
    }
    float angle = EA::Math::fATan(y / x);
    if (x < 0.0f) {
        if (0.0f < y) {
            angle += 3.1415927f;
        } else {
            angle -= 3.1415927f;
        }
    }
    return angle;
}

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

// Every sixth tick: ranks the riders by the race's mode, and tells each computer rider whom to race and how far from
// him to stay.
void UpdateRankingPlacement(cAI& ai)
{
    if (ai.Tick % 6 != 0 ||
        ai.NumberOfRidersAllocated < 2 || ai.NumberOfPlayersAllocated == 0) {
        return;
    }
    // One loop counter for the whole function: the match depends on it.
    int i;
    int order[kMaxRiders];
    int keys[kMaxRiders];
    int mode = gRoster.Mode;
    for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
        order[i] = i;
        const tRiderResult* score = getStats(&ai.Boarders[i]->RiderMetrix);
        switch (mode) {
        case kGameModePracticeKnockdown:
            keys[i] = score->Hits - score->Falls;
            break;
        case kGameModePracticeShowoff:
        case kGameModeCircuitShowoff:
            keys[i] = score->Score;
            break;
        case kGameModeLesson:
            keys[i] = i;
            break;
        default: {
            cBoarder* rider = ai.Boarders[i];
            bool finished = rider->FinishTime >= 0;
            if (finished) {
                keys[i] = 0x7FFFFFFF - rider->FinishTime;
            } else {
                keys[i] = -EA::Math::floatToInt(rider->getDistanceLeft() + static_cast<float>(rider->RaceRanking * 20));
            }
            break;
        }
        }
    }
    SORT_shell(ai.NumberOfRidersAllocated, keys, order);
    cBoarder* leader = ai.Boarders[order[0]];
    if (leader->RaceRanking) {
        gpBXAudio->PlayTookLeadSound(leader);
    }
    for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
        ai.Boarders[order[i]]->RaceRanking = i;
    }

    // How far the computer riders may fall behind (below 0) and run ahead of a player, by their number.
    float behindPractice[6] = { -403.714844f, -3173.94507f, -15475.6348f, -52518.0234f, -63606.4102f, -75230.2109f };
    float aheadPractice[6] = { 70059.2891f, 55643.793f, 33994.9609f, 20096.416f, 7315.45166f, 3338.27124f };
    float behindCircuit[6] = { -10.1100044f, -7465.17871f, -22944.1875f, -44159.5781f, -61101.7578f, -88903.2656f };
    float aheadCircuit[6] = { 100000.0f, 81163.1953f, 52716.8945f, 21452.5566f, 3172.0747f, 893.559937f };
    switch (mode) {
    case kGameModePracticeKnockdown: {
        int first = order[0];
        int second = order[1];
        for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
            ai.Boarders[i]->LoCheckOffset = -517.343933f;
            ai.Boarders[i]->HiCheckOffset = 517.343933f;
        }
        ai.Boarders[first]->CheckID = second;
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
    }
    case kGameModePracticeRace:
    case kGameModeCircuitRace: {
        int computers[kMaxRiders];
        int players[kMaxRiders];
        int numComputers = 0;
        int numPlayers = 0;
        for (i = 0; i < ai.NumberOfRidersAllocated; i++) {
            if (!ai.Boarders[order[i]]->Driver) {
                computers[numComputers++] = order[i];
            } else {
                players[numPlayers++] = order[i];
            }
        }
        int player = 0;
        int perPlayer = ai.NumberOfRidersAllocated / ai.NumberOfPlayersAllocated;
        float length = gPaths.getMainPath()->BaseDistanceLeft;
        if (length <= 0.0f) {
            length = 1.0f;
        }
        if (!numPlayers) {
            break; // ONLINE: only computer riders
        }
        for (i = 0; i < numComputers; i++) {
            cBoarder* rider = ai.Boarders[computers[i]];
            cBoarder* other = ai.Boarders[players[player]];
            rider->CheckID = players[player];
            float left = (length - rider->MinDistanceLeft) / length;
            int numbered = computers[i] < 5 ? computers[i] : 5; // ONLINE: there can be more of them than the game has
            rider->HiCheckOffset = length;
            rider->LoCheckOffset = -length;
            if (rider->RaceRanking < other->RaceRanking) {
                float limit = mode == kGameModePracticeRace ? aheadPractice[numbered] : aheadCircuit[numbered];
                if (limit < 0.0f) {
                    limit = length;
                }
                rider->HiCheckOffset = limit + left * 206.383484f;
            } else {
                float limit = mode == kGameModePracticeRace ? behindPractice[numbered] : behindCircuit[numbered];
                if (0.0f < limit) {
                    limit = -length;
                }
                rider->LoCheckOffset = limit - left * 206.383484f;
            }
            if ((i + 1) % perPlayer == 0) {
                if (player + 1 < numPlayers) player++; // ONLINE: the last one takes who is left over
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

// Works out, for each pair of riders, how far apart they are on the ground and the direction from each to the other.
void UpdateGroupAI(cAI& ai)
{
    for (int i = 0; i < ai.NumberOfRidersAllocated; i++) {
        cBoarder* rider = ai.Boarders[i];
        t4Vector position = getCentre(rider);
        for (int j = i + 1; j < ai.NumberOfRidersAllocated; j++) {
            cBoarder* rival = ai.Boarders[j];
            t4Vector other = getCentre(rival);
            t4Vector offset;
            offset = position - other;
            float x = offset.Vector.X;
            float y = offset.Vector.Y;
            float distance = EA::Math::fSqrt(x * x + y * y);
            rider->Slots[j].XYDist = distance;
            rival->Slots[i].XYDist = distance;
            float angle = arcTangent(offset.Vector.Y, offset.Vector.X);
            rider->Slots[j].Theta = angle + 3.1415927f;
            rival->Slots[i].Theta = angle;
        }
    }
}
} // namespace ssx::online::ssx1::ride
