// The game's update rate (ps2/tick.h): 60 in the front end, the launcher's Frame rate setting (60 to 240) in a race.
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vector>

#include "../core/log.h"
#include "../core/open_file.h"
#include "ai/ai.h"
#include "ai/rider.h"
#include "ai/riderhandler.h"
#include "ai/rideranim.h"
#include "animation/animmodel.h"
#include "animation/animsequencer.h"
#include "camera/camera.h"
#include "render/irradiance.h"
#include "intersect/intersectinfo.h"
#include "intersect/overlaplist.h"
#include "intersect/riderspheretree.h"
#include "be/be.h"
#include "be/beintnewrace.h"
#include "be/beintplayer.h"
#include "be/beintsavefile.h"
#include "be/beintstat.h"
#include "be/belibrary.h"
#include "bx/appman.h"
#include "bx/bxutil.h"
#include "input/inputpad.h"
#include "ps2/cheats.h"
#include "ps2/options.h"
#include "main/game.h"
#include "main/gamemode.h"
#include "main/loadscreens.h"
#include "main/ssxapp.h"
#include "memory_watch.h"
#include "port_game.h"
#include "race_rules.h"
#include "replay/replay.h"

int port_tick_hz = 60;
float port_tick_dt = 1.0f / 60.0f;
float port_tick_scale = 1.0f;
bool port_tick_frame60 = true;

namespace {

tTickGate g_frame60;
bool g_newFrame60 = true;

struct tPadEdges {
    bool pressed[24], released[24], repeated[24];
};
tPadEdges g_seen[2];  // since the last 60 Hz frame
tPadEdges g_saved[2]; // this update's, while the pads show g_seen
bool g_clearSeen = false;
bool g_race = false;   // a race is loading or on
std::atomic<bool> g_mirror{false}; // read by the sound thread too
int g_sinceReplay = 0; // updates since the replay last asked

int wanted_hz();
void set_rate(int hz);

void collect_pads()
{
    for (int i = 0; i < 2; i++) {
        if (g_clearSeen) {
            memset(&g_seen[i], 0, sizeof(g_seen[i]));
        }
        const cInputPad* pad = SSXApp ? SSXApp->InputPads[i] : 0;
        for (int b = 0; pad && b < pad->NumButtons && b < 24; b++) {
            g_seen[i].pressed[b] |= pad->Buttons[b].IsPressed;
            g_seen[i].released[b] |= pad->Buttons[b].IsReleased;
            g_seen[i].repeated[b] |= pad->Buttons[b].IsRepeated;
        }
    }
    g_clearSeen = port_tick_frame60;
}

} // namespace

void port_tick_begin_update()
{
    g_mirror.store(g_race && port::option_on("mirror_mode", false), std::memory_order_relaxed);
    port::memory_watch_tick();
    port_update_options();
    port_cheats_before_update();
    // Races that aren't being recorded, and pauses, take a new rate at once.
    if (g_race && ++g_sinceReplay > 2 * port_tick_hz && wanted_hz() != port_tick_hz) {
        set_rate(wanted_hz());
    }
    port_tick_frame60 = g_frame60.due();
    g_newFrame60 |= port_tick_frame60;
    if (port_tick_hz != 60) {
        collect_pads();
    }
}

bool port_tick_new_frame60()
{
    bool frame = g_newFrame60;
    g_newFrame60 = false;
    return frame;
}

static int g_ai_riders = 5;

// Takes the setting for the event being set up: it stays until the next one, so a change can't leave a restarted
// race with another number of riders than it has.
void port_choose_riders()
{
    cBESaveInterface* save = cBESaveInterface::getThis();
    if (cBESaveInterface::bDoReplay && save->replayBuffer) { // as many as the saved replay has
        const int saved = reinterpret_cast<tReplayManSaveHeader*>(save->getGameReplayBuffer())->Player;
        g_ai_riders = saved < 1 ? 1 : saved > PORT_MAX_RIDERS - 1 ? PORT_MAX_RIDERS - 1 : saved;
        return;
    }
    const int riders = port::option_int("race_riders", 6);
    g_ai_riders = (riders < 2 ? 2 : riders > PORT_MAX_RIDERS ? PORT_MAX_RIDERS : riders) - 1;
}

int port_ai_riders()
{
    return g_ai_riders;
}

// The race has to be set up with as many riders, and the same ones. The back end's own data holds only the first six.
void port_save_replay_riders(tReplayManSaveHeader* header)
{
    header->Player = g_ai_riders;
    const int riders = SSXApp->getGame()->getAI()->NumberOfRidersAllocated;
    memset(header->Characters, 0, sizeof(header->Characters));
    for (int i = 0; i < riders && i < PORT_MAX_RIDERS; i++) {
        header->Characters[i][0] = (unsigned char)cBELibrary::getCharacterID(i);
        header->Characters[i][1] = (unsigned char)cBELibrary::getCheatCharacterID(i);
    }
}

void port_load_replay_riders(const tReplayManSaveHeader* header)
{
    cBENewRaceInterface* race = static_cast<cBENewRaceInterface*>(cBE::getBE()->getInterface(kInt_Newrace));
    cBENewPlayerInterface* players = static_cast<cBENewPlayerInterface*>(cBE::getBE()->getInterface(kInt_Newplayer));
    const int riders = race->getAIRiders_Num() + cBENewRaceInterface::newRace.iNumberHumans;
    for (int i = 6; i < riders && i < PORT_MAX_RIDERS; i++) {
        race->assignPlayer(i, i);
        race->submit();
        players->setRiderCharID(i, header->Characters[i][0]);
        players->setRiderCheatCharID(i, header->Characters[i][1]);
    }
    players->submit();
}

bool port_test_auto_player()
{
    return getenv("SSX3AR_RACE_AI");
}

void port_test_race_start()
{
    if (!getenv("SSX3AR_RACE")) return;
    const char* option = getenv("SSX3AR_RACE_SEED");
    const unsigned int seed = option ? (unsigned int)strtoul(option, nullptr, 10) : 1;
    BXsrand(seed);
    GMsrand(seed);
    cRandom random;
    random.seed(seed);
    unsigned int state[6];
    random.getSeed(state);
    AIsetseed(state);
    g_frame60 = tTickGate();
    port_tick_frame60 = g_frame60.due();
}

namespace {
// Over all the riders of a test race, since its start.
struct tRideTotals {
    double updates, speed;
    int air, rail, wipeout;                      // updates spent so
    int takeoffs, hops, rails, wipeouts, resets; // hops: landings within 40 60ths of taking off, which cost speed
    int last[PORT_MAX_RIDERS], left[PORT_MAX_RIDERS], control[PORT_MAX_RIDERS];
    // Rail rides by how they ended: jumped off, ran off (the rail's end), slid off sideways, knocked off.
    int railJumps, railEnds, railSlips, railFalls;
    int railBumps, railStuck;        // bumps while on a rail, and updates held in place by the ground beside it
};
tRideTotals g_ride;

// For a rider that has just left a rail: whether the rail goes on beside them, not behind (its end) or nowhere near.
bool beside_rail(cRider* rider)
{
    const t4Vector board = rider->AnimModel->getSkelPose()[rider->BoardRootSkelIndex].P;
    tIntersectInfo info;
    if (!rider->OverlapList->splineIntersect(board, &info, 1, 300.0f)) return false;
    const t4Vector away = board - info.Ipos;
    return fabsf(away * info.Inorm) < 0.5f * ~away;
}

// record_ride: a line for each rider and update, with everything the next one of theirs starts from. Read by SSX
// Online's online/src/ssx3/ride_check.cpp: keep the two in step.
void record_ride(cAI* ai, const char* path)
{
    static FILE* file = port::open_file(path, "w");
    if (!file) return;
    cBEStatInterface* stats = static_cast<cBEStatInterface*>(cBE::getBE()->getInterface(kInt_Stat));
    for (int i = 0; i < ai->NumberOfRidersAllocated; i++) {
        cRider* r = ai->Riders[i];
        fprintf(file, "%d %d %d %d %d %d %d", ai->getAITick(), i, r->getMotionState(), r->getControlState(), int(r->SurfaceType),
                int(r->IsRidingFakie), int(r->IsGoofyStance));
        const t4Vector vectors[] = {r->Orientation.P, r->getFront(), r->getUp(), r->Velocity, r->GroundNormal, r->LastGroundNormal,
                                    r->SlipDir, r->DigDir};
        for (const t4Vector& v : vectors) fprintf(file, " %.9g %.9g %.9g", v.x, v.y, v.z);
        const float heading = minradian(EA::Math::fATan2(r->getFront().y, r->getFront().x) - r->PathHeading);
        const float numbers[] = {r->Lean.Value, r->Crouch.Value, r->Brake.Value, r->BoostWarp, r->SnowOffset, r->TerminalVelocity,
                                 r->SpinAngVel, heading, r->SpeedBoostSec, r->TimeWarp, r->AnimModel->ScaleVect.x,
                                 stats->getSpeedAttrib(i, r->mForcedAttribLevel), stats->getAccelerationAttrib(i, r->mForcedAttribLevel),
                                 stats->getBrakingAttrib(i, r->mForcedAttribLevel), stats->getEdgingAttrib(i, r->mForcedAttribLevel)};
        for (const float v : numbers) fprintf(file, " %.9g", v);
        // Where the rider's body is for collisions, seen from the board.
        for (int k = 0; k < r->SphereTree->listLen; k++) {
            const t4Vector to = r->SphereTree->sphList[k].cen - r->Orientation.P;
            fprintf(file, " %.5g %.5g %.5g", to * r->RiderRoot.getXAxis(), to * r->getFront(), to * r->getUp());
        }
        fputc('\n', file);
    }
    fflush(file);
}

// record_view: a line for each update with what the first rider looks like and from where they are seen, for SSX Online's
// animation and lighting to be compared with: the tick, motion and control, the camera (place, forward, field of view),
// the animations playing (count, then id, time, weight, mirrored), the light on them (ten rows of three and the rim's ten)
// and every bone (place and quaternion).
void record_view(cAI* ai, const char* path)
{
    static FILE* file = port::open_file(path, "w");
    if (!file) return;
    cRider* r = ai->Riders[0];
    cCamera* camera = SSXApp->Game->getViewMan()->getView(0);
    const t4Vector eye = camera->getPosition(), forward = camera->getDirection();
    fprintf(file, "%d %d %d %.9g %.9g %.9g %.9g %.9g %.9g %.9g", ai->getAITick(), r->getMotionState(), r->getControlState(), eye.x, eye.y, eye.z,
            forward.x, forward.y, forward.z, camera->getFOV());
    cAnimSequencer* body = r->getRiderAnim()->getSequencer(kSEQR_Body);
    fprintf(file, " %d", body->NumPlaying);
    for (int i = 0; i < body->NumPlaying; i++) {
        cAnimSequence* s = body->getSequence(i);
        fprintf(file, " %d %.5g %.5g %d", s->SequenceID, s->getTime(0), s->CurrentWeight, int(s->IsFlipped));
    }
    for (int i = 0; i < 10; i++) fprintf(file, " %.5g %.5g %.5g %.5g", r->PlayerIrradiance.Data[i][0], r->PlayerIrradiance.Data[i][1], r->PlayerIrradiance.Data[i][2], r->PlayerIrradiance.Data[i][3]);
    const int bones = r->AnimModel->TotalBones;
    fprintf(file, " %d", bones);
    for (int i = 0; i < bones; i++) {
        const tPose& p = r->AnimModel->getSkelPose()[i];
        fprintf(file, " %.7g %.7g %.7g %.6g %.6g %.6g %.6g", p.P.x, p.P.y, p.P.z, p.Q.x, p.Q.y, p.Q.z, p.Q.w);
    }
    fputc('\n', file);
    fflush(file);
}
} // namespace

void port_test_race_update()
{
    if ((!getenv("SSX3AR_RACE") && !getenv("SSX3AR_RACE_AI")) || !SSXApp || !SSXApp->Game) return;
    cAI* ai = SSXApp->Game->getAI();
    if (!ai) return;
    if (ai->getAITick() < 240) { // the start gate
        memset(&g_ride, 0, sizeof(g_ride));
        return;
    }
    if (const char* path = getenv("SSX3AR_RECORD_RIDE")) record_ride(ai, path);
    if (const char* path = getenv("SSX3AR_RECORD_VIEW")) record_view(ai, path);
    for (int i = 0; i < ai->NumberOfRidersAllocated; i++) {
        cRider* rider = ai->Riders[i];
        const int state = rider->getMotionState(), control = rider->getControlState();
        g_ride.updates++;
        g_ride.speed += ~rider->Velocity * 0.036;
        g_ride.air += state == MS_Air;
        g_ride.rail += state == MS_Railslide;
        g_ride.wipeout += state == MS_Wipeout;
        if (state == MS_Railslide) {
            g_ride.railBumps += control == CS_Bump && g_ride.control[i] != CS_Bump;
            g_ride.railStuck += rider->getRiderHandler()->StuckSec > 0.5f;
        } else if (g_ride.last[i] == MS_Railslide) {
            if (state == MS_Wipeout) {
                g_ride.railFalls++;
            } else if (rider->DidPop) {
                g_ride.railJumps++;
            } else if (beside_rail(rider)) {
                g_ride.railSlips++;
            } else {
                g_ride.railEnds++;
            }
        }
        if (state != g_ride.last[i]) {
            if (state == MS_Air && g_ride.last[i] == MS_Ground) {
                g_ride.takeoffs++;
                g_ride.left[i] = ai->getAITick();
            }
            g_ride.hops += state == MS_Ground && g_ride.last[i] == MS_Air && ai->getAITick() - g_ride.left[i] <= 40;
            g_ride.rails += state == MS_Railslide;
            g_ride.wipeouts += state == MS_Wipeout;
            g_ride.last[i] = state;
        }
        g_ride.resets += control == CS_Reset && g_ride.control[i] != CS_Reset;
        g_ride.control[i] = control;
    }
}

void port_test_race_tick()
{
    if ((!getenv("SSX3AR_RACE") && !getenv("SSX3AR_RACE_AI")) || !SSXApp || !SSXApp->Game) return;
    cAI* ai = SSXApp->Game->getAI();
    if (!ai) return;
    const char* loop = getenv("SSX3AR_RACE_LOOP");
    if (loop && ai->getAITick() == 60 * ps2_max(atoi(loop), 1)) {
        SSXApp->setNextModule(new ("PreFELoad", 0x100, 0) cPreFELoadScreen); // as the pause menu's Quit
        return;
    }
    if (ai->getAITick() % 600 != 0) return;
    char text[200];
    int at = 0;
    unsigned int hash = 2166136261u;
    for (int i = 0; i < ai->NumberOfRidersAllocated && i < 6; i++) {
        const float left = ai->Riders[i]->getDistanceLeft();
        unsigned int bits;
        memcpy(&bits, &left, 4);
        hash = (hash ^ bits) * 16777619u;
        at += snprintf(text + at, sizeof(text) - at, " %.0f", left / 100.0f);
    }
    PORT_LOGI("race check at %d s: %08x, metres left%s", ai->getAITick() / 60, hash, text);
    const double updates = ps2_max(g_ride.updates, 1.0);
    PORT_LOGI("race ride at %d s: %.1f km/h, air %.1f%%, rails %.1f%%, down %.1f%%; %d take-offs, %d quick landings, "
              "%d rails, %d wipe-outs, %d resets",
              ai->getAITick() / 60, g_ride.speed / updates, 100.0 * g_ride.air / updates, 100.0 * g_ride.rail / updates,
              100.0 * g_ride.wipeout / updates, g_ride.takeoffs, g_ride.hops, g_ride.rails, g_ride.wipeouts,
              g_ride.resets);
    PORT_LOGI("race rails at %d s: %d rides of %.2f s; %d jumped off, %d ran off, %d slid off, %d knocked off; %d bumps, "
              "%d updates stuck",
              ai->getAITick() / 60, g_ride.rails, g_ride.rail / double(port_tick_hz) / ps2_max(g_ride.rails, 1),
              g_ride.railJumps, g_ride.railEnds, g_ride.railSlips, g_ride.railFalls, g_ride.railBumps, g_ride.railStuck);
}

void port_tick_pads_begin()
{
    for (int i = 0; port_tick_hz != 60 && i < 2; i++) {
        cInputPad* pad = SSXApp->InputPads[i];
        for (int b = 0; b < pad->NumButtons && b < 24; b++) {
            tButton& button = pad->Buttons[b];
            g_saved[i].pressed[b] = button.IsPressed;
            g_saved[i].released[b] = button.IsReleased;
            g_saved[i].repeated[b] = button.IsRepeated;
            button.IsPressed = g_seen[i].pressed[b];
            button.IsReleased = g_seen[i].released[b];
            button.IsRepeated = g_seen[i].repeated[b];
        }
    }
}

void port_tick_pads_end()
{
    for (int i = 0; port_tick_hz != 60 && i < 2; i++) {
        cInputPad* pad = SSXApp->InputPads[i];
        for (int b = 0; b < pad->NumButtons && b < 24; b++) {
            tButton& button = pad->Buttons[b];
            button.IsPressed = g_saved[i].pressed[b];
            button.IsReleased = g_saved[i].released[b];
            button.IsRepeated = g_saved[i].repeated[b];
        }
    }
}

namespace {

// The race's rates: each from the update it was set at.
struct tRate {
    int tick, hz;
};
std::vector<tRate> g_rates;
std::vector<tRate> g_loadedRates; // a saved replay's, while g_loaded
std::atomic<bool> g_loaded{false};

int wanted_hz()
{
    const int hz = g_race ? port::frame_rate() : 60;
    return hz < 60 ? 60 : hz > 240 ? 240 : hz;
}

void set_rate(int hz)
{
    if (hz == port_tick_hz) {
        return;
    }
    port_tick_hz = hz;
    port_tick_dt = hz == 60 ? 1.0f / 60.0f : 1.0f / (float)hz;
    port_tick_scale = 60.0f / (float)hz;
    g_frame60 = tTickGate();
    g_clearSeen = true;
    cAppMan* app = cAppMan::getAppMan();
    app->TimerHz = hz;
    app->TimerPeriod = port_tick_dt;
    app->MaxUpdateSteps = ps2_min(tickFrames(12), 24); // the pad cache holds 30
    app->ExecutionMan->setTimerHz(hz);
    PORT_LOGI("the game updates %d times a second", hz);
}

// The rate an update ran at: the last one set at or before it.
tRate rate_at(int tick)
{
    tRate rate = g_rates.empty() ? tRate{0, port_tick_hz} : g_rates[0];
    for (const tRate& r : g_rates) {
        if (r.tick <= tick) rate = r;
    }
    return rate;
}

// Makes the current update the given one of the recording: at its rate, and starting a 60 Hz frame or not by its number
// alone. (Counting updates isn't enough: while playback is paused or jumps, they pass without the race moving on.)
void set_replay_update(int tick)
{
    const tRate rate = rate_at(tick);
    set_rate(rate.hz);
    const int update = (tick - rate.tick) % rate.hz;
    const int frame = update * 60 / rate.hz;
    port_tick_frame60 = (frame * rate.hz + 59) / 60 == update;
    g_newFrame60 |= port_tick_frame60;
    g_frame60.mWait = (frame + 1) * rate.hz - update * 60; // and the updates after it go on from there
}

void take_loaded()
{
    if (g_loaded.exchange(false, std::memory_order_acquire)) {
        g_rates.swap(g_loadedRates);
        port::race_rules_take_loaded();
    }
}

} // namespace

void port_tick_race(bool race)
{
    port::memory_watch_stage(race);
    g_race = race;
    g_rates.clear();
    port::race_rules_end_playback();
    g_sinceReplay = 0;
    set_rate(wanted_hz());
}

bool port_tick_record(int tick)
{
    g_loaded.store(false, std::memory_order_relaxed);
    g_sinceReplay = 0;
    // An instant replay may have gone past a change, and a new recording starts the list again.
    while (!g_rates.empty() && g_rates.back().tick > tick) g_rates.pop_back();
    if (tick == 0 || g_rates.empty()) {
        g_rates.assign(1, {0, tick == 0 ? wanted_hz() : port_tick_hz});
    }
    const tRate& now = g_rates.back();
    const bool second = (tick - now.tick) % now.hz == 0;
    if (second && wanted_hz() != now.hz) {
        if (now.tick == tick) {
            g_rates.back().hz = wanted_hz();
        } else {
            g_rates.push_back({tick, wanted_hz()});
        }
    }
    set_replay_update(tick);
    port::race_rules_record(tick);
    return second;
}

int port_tick_record_time(int tick)
{
    int seconds = 0;
    for (size_t i = 0; i < g_rates.size(); i++) {
        const int end = i + 1 < g_rates.size() ? g_rates[i + 1].tick : tick;
        if (end > g_rates[i].tick) seconds += (end - g_rates[i].tick) / g_rates[i].hz;
    }
    return seconds * 60;
}

double port_tick_record_seconds(int tick)
{
    double seconds = 0.0;
    for (size_t i = 0; i < g_rates.size(); i++) {
        const int end = i + 1 < g_rates.size() && g_rates[i + 1].tick < tick ? g_rates[i + 1].tick : tick;
        if (end > g_rates[i].tick) seconds += (double)(end - g_rates[i].tick) / g_rates[i].hz;
    }
    return seconds;
}

void port_tick_playback(int tick)
{
    g_sinceReplay = 0;
    take_loaded();
    set_replay_update(tick - 1); // the one that led there
    port::race_rules_playback(tick - 1);
}

void port_tick_jump(int tick)
{
    take_loaded();
    port::race_rules_jump(tick);
}

// How many, then each (native byte order, as the rest of the file).
int port_tick_save_rates(char* out, int size)
{
    // More changes than fit would take pressing the setting hundreds of times in one race: keep the latest.
    const size_t room = (size / 2 - sizeof(int)) / sizeof(tRate);
    const int count = (int)(g_rates.size() < room ? g_rates.size() : room);
    memcpy(out, &count, sizeof(count));
    memcpy(out + sizeof(count), g_rates.data() + g_rates.size() - count, count * sizeof(tRate));
    const int used = (int)(sizeof(count) + count * sizeof(tRate));
    return used + port::race_rules_save(out + used, size - used);
}

// Comes from the thread that loads the race, while the load screen still runs: playback takes them when it starts.
void port_tick_load_rates(const char* data)
{
    g_loaded.store(false, std::memory_order_relaxed);
    int count;
    memcpy(&count, data, sizeof(count));
    std::vector<tRate> rates;
    for (int i = 0; i < count && i < 4096; i++) {
        tRate rate;
        memcpy(&rate, data + sizeof(count) + i * sizeof(rate), sizeof(rate));
        if (rate.hz < 60 || rate.hz > 240) return;
        rates.push_back(rate);
    }
    g_loadedRates.swap(rates);
    port::race_rules_load(data + sizeof(count) + (count > 0 ? count : 0) * sizeof(tRate));
    g_loaded.store(true, std::memory_order_release);
}

bool port_mirror_mode()
{
    return g_mirror.load(std::memory_order_relaxed);
}

int port_rider_lod(int lod)
{
    return port::option_is("rider_detail", "original") ? lod : 0;
}

float port_field_of_view(float half)
{
    const int percent = port::option_int("field_of_view", 100);
    return percent < 70 || percent > 150 || percent == 100 ? half : atanf(tanf(half) * (float)percent / 100.0f);
}

float port_render_distance()
{
    return port::option_is("render_distance", "maximum")    ? 8.0f
           : port::option_is("render_distance", "very_far") ? 4.0f
           : port::option_is("render_distance", "far")      ? 2.0f
                                                             : 1.0f;
}

bool port_any_music()
{
    return port::option_on("no_music_restrictions", false);
}

bool port_any_characters()
{
    return port::option_on("no_ai_restrictions", false);
}

float port_terrain_detail()
{
    const int detail = port::option_is("terrain_detail", "original") ? 1 : port::option_is("terrain_detail", "maximum") ? 4 : 2;
    return (float)detail;
}
