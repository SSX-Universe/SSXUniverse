// The benchmark mode (Frame rate on Unlimited, ps2/tick.h), as SSX 3's: draws race frames again and again between updates, and
// logs where the game thread's time goes.
#include <stdio.h>

#include <chrono>

#include "../core/log.h"
#include "port_game.h"
#include "ssx/host/host_api.h"
#include "ps2/tick.h"

bool port_profile_on = false;

namespace {

using Clock = std::chrono::steady_clock;

bool& g_on = port_profile_on;
bool g_logs = false;   // the benchmark; else the times are only for the launcher, which shows them (F3)
bool g_tells = false;  // that
int g_stage = kProfileIdle;
double g_spent[kProfileStages] = {};
double g_worst = 0.0;  // the longest update and frame together, in seconds
double g_busy = 0.0;   // this update and frame so far
int g_updates = 0, g_frames = 0;
Clock::time_point g_since, g_start;

double seconds(Clock::time_point from, Clock::time_point to)
{
    return std::chrono::duration<double>(to - from).count();
}

// Frames longer than this and twice the usual are logged.
const double kLongFrame = 0.006;
double g_usual = 0.005;

struct Piece {
    const char* name;
    double spent;
    int times;
    double total; // since the benchmark's last line
};
Piece g_pieces[64];
int g_pieceCount = 0;
int g_frameUpdates = 0;
double g_frameSpent[kProfileStages] = {}; // this frame's g_spent

// The longest stretch this frame between two pieces starting or ending, for time no piece accounts for.
long long g_lastMark = 0, g_gap = 0;
int g_lastPiece = 0, g_gapFrom = 0, g_gapTo = 0;

void mark(int piece, long long now)
{
    if (g_lastMark && now - g_lastMark > g_gap) {
        g_gap = now - g_lastMark;
        g_gapFrom = g_lastPiece;
        g_gapTo = piece;
    }
    g_lastMark = now;
    g_lastPiece = piece;
}

// What took this frame's time.
void log_long_frame()
{
    char text[600];
    int at = snprintf(text, sizeof(text), "long frame %.1f ms: update %.1f, draw %.1f, build %.1f, host %.1f;", g_busy * 1000.0,
                      g_frameSpent[kProfileUpdate] * 1000.0, g_frameSpent[kProfileDraw] * 1000.0,
                      g_frameSpent[kProfileBuild] * 1000.0, g_frameSpent[kProfileHost] * 1000.0);
    for (int i = 0; i < g_pieceCount && at < (int)sizeof(text) - 120; i++) {
        const Piece& p = g_pieces[i];
        if (p.spent > 0.0004) {
            at += snprintf(text + at, sizeof(text) - at, " %s %.1f (%d)", p.name, p.spent * 1000.0, p.times);
        }
    }
    if (g_pieceCount) {
        snprintf(text + at, sizeof(text) - at, "; longest stretch %.1f, %s to %s", g_gap * 1e-6, g_pieces[g_gapFrom].name,
                 g_pieces[g_gapTo].name);
    }
    PORT_LOGI("%s", text);
}

// Tells the launcher what this frame's time went on.
void tell_timings()
{
    static const char* const kNames[kProfileStages] = {"Waiting for the next update", "Updating the game", "Its drawing code",
                                                       "Building the frame", "Handing it over"};
    static const int kOrder[kProfileStages] = {kProfileUpdate, kProfileDraw, kProfileBuild, kProfileHost, kProfileIdle};
    SsxTiming timings[kProfileStages + 64];
    uint32_t count = 0;
    for (int stage : kOrder) {
        timings[count++] = {kNames[stage], (float)(g_frameSpent[stage] * 1000.0),
                            stage == kProfileUpdate ? (uint32_t)g_frameUpdates : 1u, 0};
    }
    for (int i = 0; i < g_pieceCount; i++) {
        timings[count++] = {g_pieces[i].name, (float)(g_pieces[i].spent * 1000.0), (uint32_t)g_pieces[i].times, 1};
    }
    port::frame_timings(timings, count);
}

} // namespace

int port_profile_piece(const char* name)
{
    if (g_pieceCount >= 64) return 63;
    g_pieces[g_pieceCount].name = name;
    return g_pieceCount++;
}

long long port_profile_clock()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch()).count();
}

long long port_profile_begin(int piece)
{
    const long long now = port_profile_clock();
    mark(piece, now);
    return now;
}

void port_profile_add(int piece, long long start)
{
    const long long now = port_profile_clock();
    mark(piece, now);
    g_pieces[piece].spent += (now - start) * 1e-9;
    g_pieces[piece].times++;
}

int port_profile_stage(int stage)
{
    const int previous = g_stage;
    if (!g_on) {
        g_stage = stage;
        return previous;
    }
    const Clock::time_point now = Clock::now();
    const double spent = seconds(g_since, now);
    g_spent[g_stage] += spent;
    g_frameSpent[g_stage] += spent;
    if (g_stage != kProfileIdle) g_busy += spent;
    g_since = now;
    if (stage == kProfileUpdate && previous != stage) {
        g_updates++;
        g_frameUpdates++;
    }
    g_stage = stage;
    return previous;
}

void port_profile_frame()
{
    static int recheck = 0;
    if (!(recheck++ & 31)) {
        g_logs = port::frame_rate_unlimited();
        g_tells = port::timings_wanted();
        const bool on = g_logs || g_tells;
        if (on != g_on) {
            g_on = on;
            g_since = g_start = Clock::now();
            g_worst = g_busy = 0.0;
            g_updates = g_frames = 0;
            for (double& s : g_spent) s = 0.0;
        }
    }
    if (!g_on) return;
    port_profile_stage(g_stage);
    g_frames++;
    if (g_busy > g_worst) g_worst = g_busy;
    if (g_tells) tell_timings();
    g_frameUpdates = 0;
    if (g_logs && g_busy > kLongFrame && g_busy > g_usual * 2.0) log_long_frame();
    g_usual = g_usual * 0.98 + (g_busy < 0.02 ? g_busy : 0.02) * 0.02;
    for (int i = 0; i < g_pieceCount; i++) {
        g_pieces[i].total += g_pieces[i].spent;
        g_pieces[i].spent = 0.0;
        g_pieces[i].times = 0;
    }
    for (double& s : g_frameSpent) s = 0.0;
    g_busy = 0.0;
    g_gap = 0;
    const double span = seconds(g_start, g_since);
    if (span < 5.0) {
        g_since = Clock::now(); // the logging above isn't the game's
        g_lastMark = port_profile_clock();
        return;
    }
    const double frame = 1000.0 / g_frames;
    if (g_logs) PORT_LOGI("benchmark: %.0f frames, %.0f updates a second; per frame: draw %.2f ms, build %.2f, host %.2f; "
              "per update %.2f; idle %.0f%%; longest frame %.1f ms",
              g_frames / span, g_updates / span, g_spent[kProfileDraw] * frame, g_spent[kProfileBuild] * frame,
              g_spent[kProfileHost] * frame, g_updates ? g_spent[kProfileUpdate] * 1000.0 / g_updates : 0.0,
              g_spent[kProfileIdle] * 100.0 / span, g_worst * 1000.0);
    char text[600] = "";
    int at = 0;
    for (int i = 0; i < g_pieceCount; i++) {
        if (g_pieces[i].total * frame >= 0.005 && at < (int)sizeof(text) - 80)
            at += snprintf(text + at, sizeof(text) - at, "%s %s %.3f", at ? "," : "", g_pieces[i].name, g_pieces[i].total * frame);
        g_pieces[i].total = 0.0;
    }
    if (g_logs && at) PORT_LOGI("benchmark: of a frame, in ms:%s", text);
    g_start = g_since = Clock::now();
    g_lastMark = port_profile_clock();
    g_worst = 0.0;
    g_updates = g_frames = 0;
    for (double& s : g_spent) s = 0.0;
}
