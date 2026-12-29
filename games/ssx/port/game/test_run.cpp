// Test runs that get to a race and ride it by themselves (--game-option=quick_race=1): the port presses Start and Cross in
// the menus and on whatever comes before a race, then holds the stick forward. --game-option=test_course=<n> picks the
// course, test_mode=<n> the kind of event (1 freeride, 2 race, 3 showoff, 6 lessons with course 10, 8 the demo), test_players=2 a split
// screen, test_finish=<n> ends the race after n seconds, and test_stay=true presses nothing after it. The log has where the
// player is every 10 seconds of a race.
#include "common.h"
#include "ai/ai.h"
#include "ai/aimanager.h"
#include "ai/boarder.h"
#include "bx/appman.h"
#include "main/game.h"

#include "../core/log.h"
#include "port_game.h"

namespace {
int g_reads = 0;   // of the first controller
int g_racing = 0;  // of them during this race
float g_place[3];  // where the player was a while ago
int g_reset = 0;   // reads that Select is still held for
}

void port::test_ride_second(PadState* state)
{
    if (g_racing > 0) {
        state->ly = 0;
        return;
    }
    const int step = g_reads % 80; // between the first one's presses
    if (step >= 20 && step < 24) state->buttons &= (uint16_t)~(1 << 3);       // Start
    else if (step >= 60 && step < 64) state->buttons &= (uint16_t)~(1 << 14); // Cross
}

void port::test_ride(PadState* state)
{
    static const bool on = !port::option_text("quick_race").empty();
    if (!on) return;
    const int read = g_reads++;
    cGame* game = gApplication.Game;
    cAI* ai = game ? game->AI : nullptr;
    const bool started = ai && (ai->CurrentAIState == AIS_StartRace || ai->CurrentAIState == AIS_Countdown ||
                                ai->CurrentAIState == AIS_Race);
    static const bool stay = port::option_on("test_stay"); // what follows the first race is left to --game-keys
    static bool raced = false;
    raced = raced || g_racing > 0;
    if (!started) {
        g_racing = 0;
        if (stay && raced) return;
        // Long enough apart for a menu to have moved on, and never both at once.
        const int step = read % 80;
        if (step < 4) state->buttons &= (uint16_t)~(1 << 3);                    // Start
        else if (step >= 40 && step < 44) state->buttons &= (uint16_t)~(1 << 14); // Cross
        return;
    }
    if (ai->CurrentAIState != AIS_Race || ai->NumberOfRidersAllocated == 0 || game->isPaused()) return;
    const cBoarder* rider = ai->Boarders[0];
    const int second = port::tick_clock_hz(); // the pad is read once for each update
    if (rider->FinishTime < 0) state->ly = 0;
    if (g_racing % (5 * second) == 5 * second - 1) { // got no further than 15 m in 5 seconds: back onto the course
        const float x = rider->Position.Vector.X - g_place[0], y = rider->Position.Vector.Y - g_place[1],
                    z = rider->Position.Vector.Z - g_place[2];
        if (x * x + y * y + z * z < 1500.0f * 1500.0f) g_reset = second / 6;
        g_place[0] = rider->Position.Vector.X;
        g_place[1] = rider->Position.Vector.Y;
        g_place[2] = rider->Position.Vector.Z;
    }
    const int finish = port::test_finish() * second;
    // In a large race the player comes in a second after the others, to see a place far back.
    const int late = ai->NumberOfRidersAllocated > PORT_FIRST_RIDERS ? second : 0;
    if (finish > 0 && g_racing == finish) {
        for (int i = late > 0; i < ai->NumberOfRidersAllocated; i++) ai->Boarders[i]->doFinishEvent();
    }
    if (finish > 0 && late > 0 && g_racing == finish + late) ai->Boarders[0]->doFinishEvent();
    if (g_reset > 0) {
        g_reset--;
        state->buttons &= (uint16_t)~(1 << 0); // Select
    }
    // test_boost: Square for a second of every one and a half, by the race's clock.
    static const bool boost = port::option_on("test_boost");
    if (boost && g_racing % (3 * second / 2) < second) state->buttons &= (uint16_t)~(1 << 15);
    if (g_racing++ % (10 * second) == 0) {
        PORT_LOGI("test ride: %d s, at %.0f %.0f %.0f, speed %.0f, place %d, laps left %d, finished %d", g_racing / second,
                  rider->Position.Vector.X, rider->Position.Vector.Y, rider->Position.Vector.Z,
                  (double)rider->Speed, rider->RaceRanking, rider->LapsLeft, rider->FinishTime);
    }
}
