// The game's update rate (ps2/tick.h): 60 outside races, the launcher's Frame rate setting (60 to 240) in one. After
// SSX Tricky's port's (games/tricky/port/game/tick.cpp).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <vector>

#include "common.h"
#include "ai/ai.h"
#include "ai/boarder.h"
#include "ai/boarderstate.h"
#include "ai/player.h"
#include "animation/boardermodel.h"
#include "bx/appman.h"
#include "camera/bxcamera.h"
#include "camera/camera.h"
#include "input/padcache.h"
#include "main/game.h"
#include "replay/replay.h"
#include "ps2/tick.h"

#include "../core/log.h"
#include "../core/open_file.h"
#include "options_native.h"
#include "port_game.h"

int port_tick_hz = 60;
float port_tick_dt = 1.0f / 60.0f;
float port_tick_scale = 1.0f;
bool port_tick_frame60 = true;

extern cPadCache gPadCache;

namespace {

constexpr int kMostHz = 240;

tTickGate g_frame60;
bool g_newFrame60 = true;
bool g_drawnFrame60 = true; // what port_tick_new_frame60 said last
bool g_race = false;
int g_rules = 0; // tRaceRule, those of this update
int g_sinceReplay = 0; // updates since the replay last asked
bool g_uncapped = false;
std::atomic<bool> g_mirror{false}; // read by the sound thread too
std::atomic<int> g_clockHz{60}; // port_tick_hz for the timer thread

struct tPadEdges {
    int pressed, released, key;
};
tPadEdges g_seen[4];  // since the last 60 Hz frame
tPadEdges g_saved[4]; // this update's buttons, while the pads show g_seen: Buttons, LastButtons and Key
tPadEdges g_shown[4]; // the same as shown then
bool g_clearSeen = false;

int wanted_rules()
{
    return g_race ? port::race_rules() : 0;
}

int wanted_hz()
{
    const int hz = g_race ? port::frame_rate() : 60;
    return hz < 60 ? 60 : hz > kMostHz ? kMostHz : hz;
}

void set_mirror()
{
    const cGame* game = gApplication.getGame();
    g_mirror = g_race && game && !game->LessonMan && port::option_on("mirror_mode");
}

void set_rate(int hz)
{
    if (hz == port_tick_hz) return;
    port_tick_hz = hz;
    port_tick_dt = hz == 60 ? 1.0f / 60.0f : 1.0f / (float)hz;
    port_tick_scale = 60.0f / (float)hz;
    g_frame60 = tTickGate();
    port_tick_frame60 = true;
    g_clearSeen = true;
    g_clockHz = hz;
    PORT_LOGI("the game updates %d times a second", hz);
}

void collect_pads(cPadCache* pads)
{
    for (int i = 0; i < pads->NumPads && i < 4; i++) {
        if (g_clearSeen) memset(&g_seen[i], 0, sizeof(g_seen[i]));
        cPadDevice* pad = pads->GetPad(i);
        g_seen[i].pressed |= pad->Buttons & ~pad->LastButtons;
        g_seen[i].released |= ~pad->Buttons & pad->LastButtons;
        if (pad->Key) g_seen[i].key = pad->Key;
    }
    g_clearSeen = false;
}

// The race's rates: each from the update it was set at.
struct tRate {
    int tick, hz, rules;
};
std::vector<tRate> g_rates;

// The rate an update ran at: the last one set at or before it.
tRate rate_at(int tick)
{
    tRate rate = g_rates.empty() ? tRate{0, port_tick_hz, g_rules} : g_rates[0];
    for (const tRate& r : g_rates) {
        if (r.tick <= tick) rate = r;
    }
    return rate;
}

// Makes the current update the given one of the recording: at its rate, and starting a 60 Hz frame or not by its number
// alone. (Counting updates isn't enough: while playback is paused or jumps, they pass without the race moving on.)
void set_replay_update(int tick)
{
    if (tick < 0) return;
    const tRate rate = rate_at(tick);
    set_rate(rate.hz);
    g_rules = rate.rules;
    const int update = (tick - rate.tick) % rate.hz;
    const int frame = update * 60 / rate.hz;
    port_tick_frame60 = (frame * rate.hz + 59) / 60 == update;
    g_newFrame60 |= port_tick_frame60;
    g_frame60.mWait = (frame + 1) * rate.hz - update * 60; // and the updates after it go on from there
}

} // namespace

int port_tick_next_update(cPadCache* pads)
{
    if (pads->CacheReadPos == pads->CacheWritePos) return pads->GetInputs(); // waits a moment
    g_uncapped = g_race && port::frame_rate_unlimited();
    set_mirror();
    // Races that aren't being recorded, and pauses, take a new rate and rules at once.
    if (g_race && ++g_sinceReplay > 2 * port_tick_hz) {
        if (wanted_hz() != port_tick_hz) set_rate(wanted_hz());
        g_rules = wanted_rules();
    }
    port_tick_frame60 = g_frame60.due();
    g_newFrame60 |= port_tick_frame60;
    const int found = pads->GetInputs();
    if (port_tick_hz != 60) collect_pads(pads);
    return found;
}

bool port_tick_clock()
{
    static int passed = 0; // in 1 / (60 * the rate) s
    const int hz = g_clockHz;
    passed += 60;
    if (passed < hz) return false;
    passed = passed - hz < hz ? passed - hz : 0;
    return true;
}

int port::tick_clock_hz()
{
    return g_clockHz;
}

bool port_tick_new_frame60()
{
    const bool frame = g_newFrame60;
    g_newFrame60 = false;
    g_drawnFrame60 = frame;
    return frame;
}

bool port_tick_drawn_frame60()
{
    return !g_race || g_drawnFrame60;
}

bool port_mirror_mode()
{
    return g_mirror.load(std::memory_order_relaxed);
}

bool port_uncapped()
{
    return g_uncapped;
}

void port_tick_race(bool race)
{
    if (g_race && !race) g_rates.clear(); // not when one begins: a saved replay has brought its own
    g_race = race;
    if (!race) g_uncapped = false;
    set_mirror();
    g_sinceReplay = 0;
    set_rate(wanted_hz());
    g_rules = wanted_rules();
}

bool port_tick_record(int tick)
{
    g_sinceReplay = 0;
    // An instant replay may have gone past a change, and a new recording starts the list again.
    while (!g_rates.empty() && g_rates.back().tick > tick) g_rates.pop_back();
    if (tick == 0 || g_rates.empty()) {
        g_rates.assign(1, {0, tick == 0 ? wanted_hz() : port_tick_hz, tick == 0 ? wanted_rules() : g_rules});
    }
    const tRate now = g_rates.back();
    const bool second = (tick - now.tick) % now.hz == 0;
    if (second && (wanted_hz() != now.hz || wanted_rules() != now.rules)) {
        const tRate next = {tick, wanted_hz(), wanted_rules()};
        if (now.tick == tick) {
            g_rates.back() = next;
        } else {
            g_rates.push_back(next);
        }
    }
    set_replay_update(tick);
    return second;
}

bool port_tick_is_second(int tick)
{
    const tRate rate = rate_at(tick);
    return (tick - rate.tick) % rate.hz == 0;
}

int port_tick_to_time(int tick)
{
    int time = 0;
    for (size_t i = 0; i < g_rates.size() && g_rates[i].tick < tick; i++) {
        const int end = i + 1 < g_rates.size() && g_rates[i + 1].tick < tick ? g_rates[i + 1].tick : tick;
        time += (int)((long long)(end - g_rates[i].tick) * 60 / g_rates[i].hz);
    }
    return g_rates.empty() ? tick : time;
}

int port_tick_from_time(int time)
{
    if (g_rates.empty()) return time;
    int left = time;
    for (size_t i = 0; i + 1 < g_rates.size(); i++) {
        const int length = (int)((long long)(g_rates[i + 1].tick - g_rates[i].tick) * 60 / g_rates[i].hz);
        if (left < length) return g_rates[i].tick + (left * g_rates[i].hz + 59) / 60;
        left -= length;
    }
    return g_rates.back().tick + (left * g_rates.back().hz + 59) / 60;
}

void port_tick_playback(int tick)
{
    g_sinceReplay = 0;
    set_replay_update(tick - 1); // the one that led there
}

int port_tick_num_rates()
{
    return (int)g_rates.size();
}

void port_tick_get_rate(int index, int* tick, int* hz)
{
    *tick = g_rates[index].tick;
    *hz = g_rates[index].hz | g_rates[index].rules << 16;
}

void port_tick_set_rates(const int* pairs, int count)
{
    g_rates.clear();
    for (int i = 0; i < count; i++) {
        const tRate rate = {pairs[i * 2], pairs[i * 2 + 1] & 0xFFFF, pairs[i * 2 + 1] >> 16 & port::kRule_All};
        const bool ordered = g_rates.empty() ? rate.tick == 0 : rate.tick > g_rates.back().tick;
        if (rate.hz < 60 || rate.hz > kMostHz || !ordered) break;
        g_rates.push_back(rate);
    }
    if (g_rates.empty()) g_rates.assign(1, {0, 60, 0});
}

bool port_rule_boost(const cBoarder* rider)
{
    return (g_rules & port::kRule_Boost) && rider->Driver != kDriver_Computer;
}

bool port_rule_speed(const cBoarder* rider)
{
    return (g_rules & port::kRule_Speed) && rider->Driver != kDriver_Computer;
}

int port_rule_difficulty()
{
    return g_rules >> port::kRule_DifficultyShift & 7;
}

bool port_rule_no_catch_up()
{
    return (g_rules & port::kRule_NoCatchUp) != 0;
}

float port_terrain_detail()
{
    return port::option_is("terrain_detail", "original") ? 1.0f : port::option_is("terrain_detail", "maximum") ? 4.0f : 2.0f;
}

float port_field_of_view(float half)
{
    const int percent = atoi(port::option_text("field_of_view").c_str());
    return percent < 70 || percent > 150 || percent == 100 ? half : atanf(tanf(half) * (float)percent / 100.0f);
}

float port_render_distance()
{
    return port::option_is("render_distance", "maximum")    ? 8.0f
           : port::option_is("render_distance", "very_far") ? 4.0f
           : port::option_is("render_distance", "far")      ? 2.0f
                                                            : 1.0f;
}

bool port_test_snow()
{
    static const bool on = port::option_on("test_snow");
    return on;
}

int port_rider_lod(int lod)
{
    return port::option_is("rider_detail", "original") ? lod : 0;
}

void port_tick_save_size(int size, int room)
{
    PORT_LOGI("the replay takes %d bytes of the %d there are", size, room);
    if (size > room) PORT_LOGW("the replay takes %d bytes, more than the %d there are in its file: it won't load", size, room);
}

void port_tick_pads_begin()
{
    cPadCache* pads = &gPadCache;
    for (int i = 0; port_tick_hz != 60 && i < pads->NumPads && i < 4; i++) {
        cPadDevice* pad = pads->GetPad(i);
        g_saved[i] = {pad->Buttons, pad->LastButtons, pad->Key};
        const int buttons = pad->Buttons | g_seen[i].pressed;
        pad->LastButtons = (buttons & ~g_seen[i].pressed) | (g_seen[i].released & ~buttons);
        pad->Buttons = buttons;
        pad->Key = g_seen[i].key;
        g_shown[i] = {pad->Buttons, pad->LastButtons, pad->Key};
    }
}

void port_tick_pads_end()
{
    cPadCache* pads = &gPadCache;
    for (int i = 0; port_tick_hz != 60 && i < pads->NumPads && i < 4; i++) {
        cPadDevice* pad = pads->GetPad(i);
        // What the code between let nobody else see (clearKey, clearPressed) stays so.
        const int taken = pad->LastButtons & ~g_shown[i].released;
        pad->LastButtons = g_saved[i].released | (taken & g_saved[i].pressed);
        g_seen[i].pressed &= ~taken;
        if (pad->Key != g_shown[i].key) {
            g_saved[i].key = 0;
            g_seen[i].key = 0;
        }
        pad->Key = g_saved[i].key;
        pad->Buttons = g_saved[i].pressed;
    }
    g_clearSeen = true;
}

bool port_test_seed(unsigned int* seed)
{
    const int option = port::test_seed();
    if (option <= 0) return false;
    *seed = (unsigned int)option;
    return true;
}

bool port_test_race_ai()
{
    static const bool on = port::option_text("quick_race_ai") == "1";
    return on;
}

namespace {
// Over all the riders of a test race, since its start.
constexpr int kResetWait = 0x17; // the ControlState while a rider is put back on the course

struct tRideTotals {
    double updates, speed;
    int air, rail, wipeout;                       // updates spent so
    int takeoffs, hops, rails, wipeouts, resets;  // hops: landings within 40 60ths of taking off, which cost speed
    int last[PORT_MAX_RIDERS], left[PORT_MAX_RIDERS], control[PORT_MAX_RIDERS];
    int ticks;
};
tRideTotals g_ride;
bool g_riding = false;

// Where the riders were at each update of the recording, to hold its playback against.
std::vector<t4Vector> g_ridden;
int g_playedTo = -1, g_playedFrom = 0, g_firstOff = 0;
float g_furthest = 0.0f;

void check_replay(const cReplay& replay, const cAI& ai)
{
    const int riders = ai.NumberOfRidersAllocated;
    if (!replay.isPlayback()) {
        if (replay.EndReplay) return;
        g_ridden.resize((size_t)(replay.RecordTick + 1) * riders, t4Vector(0.0f, 0.0f, 0.0f, 0.0f));
        for (int i = 0; i < riders; i++) g_ridden[(size_t)replay.RecordTick * riders + i] = ai.Boarders[i]->Position;
        return;
    }
    const int tick = (int)replay.PlaybackTick;
    if (tick == g_playedTo || (size_t)(tick + 1) * riders > g_ridden.size()) return;
    if (tick != g_playedTo + 1) {
        if (g_playedTo >= 0) {
            PORT_LOGI("replay check: played from update %d to %d of %d, off by up to %g cm, first at %d", g_playedFrom,
                      g_playedTo, (int)replay.EndRecordTick, g_furthest, g_firstOff);
        }
        g_playedFrom = tick;
        g_firstOff = 0;
        g_furthest = 0.0f;
    }
    g_playedTo = tick;
    // The riders stand still in the last update of a part.
    if (tick == 0 || replay.isPauseAI()) return;
    if (tick % (10 * port_tick_hz) == 0) {
        PORT_LOGI("replay check: update %d of %d, off by up to %g cm, first at %d", tick, (int)replay.EndRecordTick, g_furthest,
                  g_firstOff);
    }
    for (int i = 0; i < riders; i++) {
        const t4Vector& was = g_ridden[(size_t)tick * riders + i];
        if (was.x() == 0.0f && was.y() == 0.0f) continue; // before this began to watch
        const float off = ~(ai.Boarders[i]->Position - was);
        if (off > 0.0f && !g_firstOff) {
            g_firstOff = tick;
            PORT_LOGI("replay check: rider %d is %g cm off at update %d (motion %d, control %d; %.0f %.0f %.0f, was %.0f %.0f %.0f)", i, off, tick,
                      (int)ai.Boarders[i]->MotionState, (int)ai.Boarders[i]->ControlState,
                      ai.Boarders[i]->Position.x(), ai.Boarders[i]->Position.y(), ai.Boarders[i]->Position.z(), was.x(), was.y(), was.z());
        }
        if (off > g_furthest) g_furthest = off;
    }
}
} // namespace

void port_test_race_start()
{
    const cGame* game = gApplication.getGame();
    if (game && game->Replay && game->Replay->isPlayback()) return; // the race's start in its replay
    unsigned int seed;
    g_riding = port_test_seed(&seed);
    memset(&g_ride, 0, sizeof(g_ride));
    g_ridden.clear();
    g_playedTo = -1;
    g_furthest = 0.0f;
}

namespace {
struct tCommand {
    int control; // the ControlState it is for
    unsigned int bits;
};
tCommand g_commands[PORT_MAX_RIDERS];

// The file a recording goes to, opened the first time; null when there is none to make. Several races of one run follow each
// other in it.
struct tRecording {
    const char* option;
    bool asked = false;
    FILE* file = nullptr;

    FILE* get()
    {
        if (!asked) {
            asked = true;
            const std::string path = port::option_text(option);
            if (!path.empty()) {
                file = port::open_file(path.c_str(), "w");
                if (!file) PORT_LOGW("%s: can't write %s", option, path.c_str());
            }
        }
        return file;
    }
};
tRecording g_rideFile{"record_ride"}, g_viewFile{"record_view"};

// The race to record: once the riders have been let out of the gate, not while it is paused nor in its replay.
// cAI::Tick starts again one update after the race does, so that one is left out.
bool g_wasRace = false, g_letOut = false;
cAI* recorded_race()
{
    cGame* game = gApplication.getGame();
    if (!game || !game->AI || game->IsLeaving || game->isPaused()) return nullptr;
    if (game->Replay && game->Replay->isPlayback()) return nullptr;
    return game->AI->CurrentAIState == AIS_Race && g_letOut ? game->AI : nullptr;
}

void write(FILE* file, const float* values, int count)
{
    for (int i = 0; i < count; i++) fprintf(file, " %.9g", values[i]);
}

// record_ride: after each update of the race, a line for each rider, its values separated by spaces. The numbers are those of
// cBoarderState (ai/boarder.h), in the game's units (cm, seconds, radians). With test_course and test_seed the same race can
// be recorded again; record at frame_rate=60, as the tick counts 60ths of a second. The columns:
//   1-7    cAI::Tick, the rider's index, MotionState, ControlState, SurfaceType, IsRidingFakie, IsGoofyStance
//   8-31   x y z of each: Position, Forward, Up, Velocity, GroundNormal, DampGroundNormal, SlipDir, DigDir
//   32-35  Rotation x y z w
//   36-44  X Y Z (value, speed, target) of each: Lean, Crouch, Brake
//   45-50  BoostWarp, TimeWarp, SpeedBoostSec, TrickBoostSec, BoostPowerBar, SnowOffset
//   51-57  KneeOffset, TerminalVelocity, SpinAngle, FlipAngle, LeanAngle, RideHeight, LaunchAmount
//   58-60  Heading, PathParam, DistanceLeft
//   61     the ControlState the rider got this update's command in, which says which of tControlCmd's structs it is: 4 is that
//          after the update, and landing or running into something changes it before the command is asked for
//   62     that command, tControlCmd::Data[0] in hex (8 digits)
void record_ride()
{
    const cAI* ai = recorded_race();
    FILE* file = ai ? g_rideFile.get() : nullptr;
    if (!file) return;
    for (int i = 0; i < ai->NumberOfRidersAllocated; i++) {
        const cBoarder& r = *ai->Boarders[i];
        fprintf(file, "%d %d %d %d %d %d %d", ai->Tick, i, (int)r.MotionState, (int)r.ControlState, r.SurfaceType,
                (int)r.IsRidingFakie, (int)r.IsGoofyStance);
        for (const t4Vector* v : {&r.Position, &r.Forward, &r.Up, &r.Velocity, &r.GroundNormal, &r.DampGroundNormal, &r.SlipDir,
                                  &r.DigDir}) {
            write(file, &v->Vector.X, 3);
        }
        const float numbers[] = {
            r.Rotation.X, r.Rotation.Y, r.Rotation.Z, r.Rotation.W,
            r.Lean.X, r.Lean.Y, r.Lean.Z, r.Crouch.X, r.Crouch.Y, r.Crouch.Z, r.Brake.X, r.Brake.Y, r.Brake.Z,
            r.BoostWarp, r.TimeWarp, r.SpeedBoostSec, r.TrickBoostSec, r.BoostPowerBar, r.SnowOffset,
            r.KneeOffset, r.TerminalVelocity, r.SpinAngle, r.FlipAngle, r.LeanAngle, r.RideHeight, r.LaunchAmount,
            r.Heading, r.PathParam, r.DistanceLeft};
        write(file, numbers, sizeof(numbers) / sizeof(numbers[0]));
        fprintf(file, " %d %08x\n", g_commands[i].control, g_commands[i].bits);
    }
    fflush(file);
}

// record_view: at the end of the same updates, a line with what whom the first view follows looks like and from where they are seen:
//   1-4    cAI::Tick, the rider's index as in record_ride, MotionState, ControlState
//   5-11   the first view's camera: its place x y z, the direction it looks in x y z, its field of view in radians
//   12     the number of bones, then 13 values for each, those of the finest model in the order of its parts:
//          the part it belongs to (tModelPartId: 0 the body, 1 the board), its place x y z in the world, and the directions of
//          its x, y and z axes, x y z each (the rows of the bone's matrix)
void record_view()
{
    const cAI* ai = recorded_race();
    FILE* file = ai && ai->NumberOfRidersAllocated > 0 ? g_viewFile.get() : nullptr;
    const cGame* game = gApplication.getGame();
    if (!file || !game->Views[0].Camera) return;
    cBoarder& r = *game->Views[0].Boarder;
    // The parts on the body are otherwise posed as they are drawn (cBoarder::render), which not every update is.
    if (!*reinterpret_cast<const int*>(&r.Entry->WalksWithoutBoard)) {
        memcpy(static_cast<void*>(&r.DefaultBones[19]), &r.BoardMatrix, sizeof(r.DefaultBones[19]));
    }
    r.Model.poseMeshes(2);
    const tCamShot& shot = *reinterpret_cast<const tCamShot*>(getSharedShot(reinterpret_cast<char*>(game->Views[0].Camera)));
    // As cGame::updateViews turns it.
    t3Matrix rotation;
    rotation.setIdentity();
    rotation.rotate(t3Vector(0.0f, 0.0f, 1.0f), -shot.Yaw - EA::Math::kPi / 2.0f);
    rotation.rotate(t3Vector(1.0f, 0.0f, 0.0f), shot.Pitch);
    const t3Vector forward = rotation * t3Vector(0.0f, -1.0f, 0.0f);
    fprintf(file, "%d %d %d %d", ai->Tick, r.AIIndex, (int)r.MotionState, (int)r.ControlState);
    write(file, &shot.Position.Vector.X, 3);
    write(file, &forward.Vector.X, 3);
    write(file, &shot.FieldOfView, 1);
    const tCharModel* model = r.Model.Models;
    int bones = 0;
    for (int i = 0; i < model->NumParts; i++) bones += model->Parts[i].Header->NumBones;
    fprintf(file, " %d", bones);
    for (int i = 0; i < model->NumParts; i++) {
        const cBoarderModelPart& part = model->Parts[i];
        for (int j = 0; j < part.Header->NumBones; j++) {
            const t4Matrix& m = part.Matrices[j].matrix();
            fprintf(file, " %d", (int)part.Header->PartId);
            for (const int row : {3, 0, 1, 2}) write(file, &m.Rows[row].Vector.X, 3);
        }
    }
    fputc('\n', file);
    fflush(file);
}
} // namespace

void port_test_note_command(int rider, int control, unsigned int command)
{
    if (rider >= 0 && rider < PORT_MAX_RIDERS) g_commands[rider] = {control, command};
}

void port_test_race_view()
{
    record_view();
}

void port_test_race_update()
{
    cGame* game = gApplication.getGame();
    const bool race = game && game->AI && game->AI->CurrentAIState == AIS_Race;
    g_letOut = race && g_wasRace;
    g_wasRace = race;
    record_ride();
    if (!g_riding || !game) return;
    cAI* ai = game->AI;
    if (game->Replay) check_replay(*game->Replay, *ai);
    if (game->Replay && game->Replay->isPlayback()) return;
    if (ai->CurrentAIState != AIS_Race) return;
    for (int i = 0; i < ai->NumberOfRidersAllocated; i++) {
        cBoarder* rider = ai->Boarders[i];
        if (rider->FinishTime >= 0) continue;
        const int state = rider->MotionState, control = rider->ControlState;
        g_ride.updates++;
        g_ride.speed += ~rider->Velocity * 0.036;
        g_ride.air += state == MS_Air;
        g_ride.rail += state == MS_Railslide;
        g_ride.wipeout += state == MS_Wipeout;
        if (state != g_ride.last[i]) {
            if (state == MS_Air && g_ride.last[i] == MS_Ground) {
                g_ride.takeoffs++;
                g_ride.left[i] = g_ride.ticks;
            }
            g_ride.hops += state == MS_Ground && g_ride.last[i] == MS_Air && g_ride.ticks - g_ride.left[i] <= 40;
            g_ride.rails += state == MS_Railslide;
            g_ride.wipeouts += state == MS_Wipeout;
            g_ride.last[i] = state;
        }
        g_ride.resets += control == kResetWait && g_ride.control[i] != kResetWait;
        g_ride.control[i] = control;
    }
    if (!tickFrame60() || ++g_ride.ticks % 600 != 0) return;
    char text[600]; // of a large race only as many riders as fit
    int at = 0;
    unsigned int hash = 2166136261u;
    for (int i = 0; i < ai->NumberOfRidersAllocated; i++) {
        const float left = ai->Boarders[i]->getDistanceLeft();
        unsigned int bits;
        memcpy(&bits, &left, 4);
        hash = (hash ^ bits) * 16777619u;
        if (at + 40 > (int)sizeof(text)) continue;
        at += snprintf(text + at, sizeof(text) - at, " %.0f", left / 100.0f);
        if (ai->Boarders[i]->FinishTime >= 0) {
            at += snprintf(text + at, sizeof(text) - at, " (finished in %.2f)", ai->Boarders[i]->FinishTime / 100.0);
        }
    }
    const double updates = g_ride.updates > 1.0 ? g_ride.updates : 1.0;
    PORT_LOGI("race check at %d s: %08x, metres left%s", g_ride.ticks / 60, hash, text);
    PORT_LOGI("race ride at %d s: %.1f km/h, air %.1f%%, rails %.1f%%, down %.1f%%; %d take-offs, %d quick landings, %d rails, "
              "%d wipe-outs, %d resets",
              g_ride.ticks / 60, g_ride.speed / updates, 100.0 * g_ride.air / updates, 100.0 * g_ride.rail / updates,
              100.0 * g_ride.wipeout / updates, g_ride.takeoffs, g_ride.hops, g_ride.rails, g_ride.wipeouts, g_ride.resets);
}
