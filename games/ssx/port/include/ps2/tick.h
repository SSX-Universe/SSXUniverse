// The game's update rate (the launcher's Display > Frame rate, port/game/tick.cpp). After SSX 3's (games/ssx3/port).
//
// The PS2 game updates 60 times a second and most of its code has that built in: a 1/60 s step, or an amount per update.
// The port can update races more often, so the game code spells those with the helpers below; at 60 they give the original
// values exactly.
//
// Counters that the rest of the game reads as time (cAI::Tick and EventTimer, so race times, time limits and records, and
// cAppMan::TimerTick) stay in 60ths of a second: they count only on updates where tickFrame60() is true, and so do the
// race's states, the scripts, the lessons, the menus and the HUD. Everything outside a race always updates at 60.
#ifndef PS2_TICK_H
#define PS2_TICK_H
#ifdef __cplusplus

extern int port_tick_hz;       // updates a second, 60 or more (it needn't be a multiple of 60)
extern float port_tick_dt;     // 1 / port_tick_hz
extern float port_tick_scale;  // 60 / port_tick_hz
extern bool port_tick_frame60; // this update starts a new 60th of a second

// The time step, in seconds.
#define TICK_DT port_tick_dt

// True once every 60th of a second: for code that counts frames or has to run at the original rate.
static inline bool tickFrame60() { return port_tick_frame60; }
// An amount added per 60 Hz update, for this update.
static inline float tickStep(float amount) { return amount * port_tick_scale; }
// A factor applied per 60 Hz update (x *= keep, or x = keep * x + (1 - keep) * target).
static inline float tickKeep(float keep)
{
    return port_tick_scale == 1.0f ? keep : powf(keep, port_tick_scale);
}
// The part of the way to a target covered per 60 Hz update (x += part * (target - x)).
static inline float tickPart(float part) { return port_tick_scale == 1.0f ? part : 1.0f - tickKeep(1.0f - part); }
// What to divide the way to a target by, where 60 Hz code covers 1 / frames of it per update.
static inline float tickDivisor(float frames)
{
    return port_tick_scale == 1.0f || frames <= 1.0f ? frames : 1.0f / tickPart(1.0f / frames);
}
// A number of 60 Hz frames as updates, for counters that count updates.
static inline int tickFrames(int frames) { return frames * port_tick_hz / 60; }

// A counter kept by one object that is due once per 60 Hz frame, starting at once (unlike tickFrame60, whose frames are
// the same for all).
struct tTickGate {
    int mWait = 0; // in 1 / (60 * port_tick_hz) s: an update is 60 of them, a 60 Hz frame port_tick_hz
    bool due()
    {
        if (mWait > 0) {
            mWait -= 60;
            if (mWait > 0) return false;
        }
        mWait += port_tick_hz;
        return true;
    }
};

// cAppMan's main loop: the next update's input, 0 when no update is due yet, as cPadCache::GetInputs.
class cPadCache;
int port_tick_next_update(cPadCache* pads);
// The timer thread: a tick of the clock, and whether it starts a 60th of a second (cAppMan::TimerTick counts those).
bool port_tick_clock();
// Whether a race is on (its rate from the setting) or something else (60).
//
// The setting can change during a race. The replay counts in updates, saves the race at whole seconds and plays the input
// back update by update, so the rate changes on one of those seconds, which are remembered: playback changes its rate at the
// same places.
void port_tick_race(bool race);
// cReplay::update while recording, at an update (RecordTick): whether it starts a second of the race, and so of the
// recording; a new rate takes effect there. It and port_tick_playback also settle by the update's number whether it starts a
// 60 Hz frame, so playback has those where recording had them.
bool port_tick_record(int tick);
// While playing back, as playback moves on to an update.
void port_tick_playback(int tick);
// Whether an update of the recording starts a second of it.
bool port_tick_is_second(int tick);
// An update of the recording as time in 60ths of a second, and back.
int port_tick_to_time(int tick);
int port_tick_from_time(int time);
// The rates of the recording, for a saved replay: how many there are, and each one's first update and rate, with the rules
// below in its upper half.
int port_tick_num_rates();
void port_tick_get_rate(int index, int* tick, int* hz);
void port_tick_set_rates(const int* pairs, int count);
// Settings and cheats that change how a race goes. They change only where the rate does, on a second of the recording, and are
// kept and saved with it, so a replay changes them where the race did. Outside a race all of them are off.
class cBoarder;
bool port_rule_boost(const cBoarder* rider); // Unlimited boost: this rider, a player, always has a full boost bar
bool port_rule_speed(const cBoarder* rider); // Uncapped speed: no top speed for this rider, a player
int port_rule_difficulty();                  // Racer difficulty: 0 the event's own, 1 easy, 2 medium, 3 hard
bool port_rule_no_catch_up();                // computer riders neither catch up with the others nor wait for them
// Notes how big a replay to save is, and whether that is more than its file has room for.
void port_tick_save_size(int size, int room);

// For code that runs per drawn frame: whether a 60th of a second has begun since it last asked. Only cGame::render asks.
bool port_tick_new_frame60();
// For what moves on as it is drawn (a menu's pulsing text): true for one drawn frame every 60th of a second at most, for
// everybody who asks while it is drawn.
bool port_tick_drawn_frame60();

// The pads, for code that only runs on the 60 Hz frames: between begin and end their buttons also show the presses of the
// updates since the last one.
void port_tick_pads_begin();
void port_tick_pads_end();

// The picture's settings (Settings > Games > SSX), read as each frame is drawn; what the riders do is the same at all.
float port_terrain_detail();  // how much further away than on the PS2 the course's surface stays fine
float port_render_distance(); // how many times the PS2's distance the course is drawn to
// The Field of view setting: half the angle a race's camera sees from side to side, in radians, from the game's own. What the
// setting widens is the picture, not the angle, so that it does the same to every camera.
float port_field_of_view(float half);
bool port_test_snow();         // for test runs: snow falls whatever the course and the riders (test_snow=true)
int port_rider_lod(int lod);  // the model a rider is drawn with, 0 the finest, from the one the PS2 would take

// Whether the race on is shown mirrored, left for right (the mirror_mode setting). The course and the riders stay as they
// are: the picture, the stereo sound and the players' sideways input are what is swapped. Never in a lesson, which shows
// what to press.
bool port_mirror_mode();

// Frame rate on Unlimited: draw the race again now instead of waiting for the next update.
bool port_uncapped();

// The benchmark mode (port/game/profile.cpp). The game thread says what it is doing; port_profile_stage returns what it
// did before.
enum {
    kProfileIdle,
    kProfileUpdate, // the game's update
    kProfileDraw,   // its drawing code
    kProfileBuild,  // sorting and building the host's frame
    kProfileHost,   // handing the frame over: the launcher plays it into GPU commands
    kProfileStages
};
int port_profile_stage(int stage);
// Times a piece of work by name while the benchmark mode is on; frames that take long are logged with the pieces that
// took it. A piece inside another counts in both.
extern bool port_profile_on;
int port_profile_piece(const char* name); // its index
long long port_profile_clock();           // nanoseconds
long long port_profile_begin(int piece);  // the clock, for port_profile_add
void port_profile_add(int piece, long long start);
struct tProfilePiece {
    int piece;
    long long start;
    explicit tProfilePiece(int p) : piece(p), start(port_profile_on ? port_profile_begin(p) : 0) {}
    ~tProfilePiece()
    {
        if (start) port_profile_add(piece, start);
    }
};
#define PORT_PROFILE(name) \
    static const int profilePieceIndex = port_profile_piece(name); \
    tProfilePiece profilePiece(profilePieceIndex)
void port_profile_frame();

// Test runs (the launcher's --game-option=test_seed=<n>): the race's random numbers, so that the same options give the same
// race. Every ten seconds of a race with it the log says where the riders are and how they have ridden, to compare races at
// different update rates.
bool port_test_seed(unsigned int* seed);
// Whether the computer rides for the player as well (--game-option=quick_race_ai=1): the race has no player then, as in the
// game's demo, and the screen follows the last rider of the list.
bool port_test_race_ai();
void port_test_race_start();
void port_test_race_update();
// Recordings of a race, to hold SSX Online's copy of the riding against (--game-option=record_ride=<file> and
// record_view=<file>, described in port/game/tick.cpp): the command a rider got in this update, and the end of the update,
// once the cameras have moved.
void port_test_note_command(int rider, int control, unsigned int command);
void port_test_race_view();

#endif // __cplusplus
#endif // PS2_TICK_H
