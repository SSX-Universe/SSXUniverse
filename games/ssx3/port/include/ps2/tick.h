// The game's update rate (the launcher's Display > Frame rate, port/game/tick.cpp).
//
// The PS2 game updates 60 times a second and most of its code has that built in: a 1/60 s step, or an amount per
// update. The port can update races more often, so the game code spells those with the helpers below; at 60 they
// give the original values exactly. Which places needed it was worked out with the help of the tick-rate tables in
// https://github.com/andersfischernielsen/ssx3-decomp (docs/plans/tick, MIT licence).
//
// Counters the rest of the game reads as time (cAI::AITick and EventTimerTick, so race times, time limits and
// records) stay in 60ths of a second: they count only on updates where tickFrame60() is true, and so do scripts,
// the race's states and the replay. The front end always updates at 60.
#ifndef PS2_TICK_H
#define PS2_TICK_H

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
// A number of 60 Hz frames as updates, for counters that count updates.
static inline int tickFrames(int frames) { return frames * port_tick_hz / 60; }

// A counter kept by one object that is due once per 60 Hz frame, starting at once (unlike tickFrame60, whose frames
// are the same for all).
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

// For code the scripts and menus call on the 60 Hz frames that shares its time steps with the race's updates (a rider's
// animation): while one of these exists, the steps are those of a 60 Hz update.
struct tTickAs60 {
    int hz = port_tick_hz;
    float dt = port_tick_dt, scale = port_tick_scale;
    tTickAs60()
    {
        port_tick_hz = 60;
        port_tick_dt = 1.0f / 60.0f;
        port_tick_scale = 1.0f;
    }
    ~tTickAs60()
    {
        port_tick_hz = hz;
        port_tick_dt = dt;
        port_tick_scale = scale;
    }
    tTickAs60(const tTickAs60&) = delete;
    tTickAs60& operator=(const tTickAs60&) = delete;
};

// cAppMan::mainLoop: before each update. The load screens: whether a race (its rate from the setting) or the front
// end (60) is next.
//
// The setting can change during a race. The replay counts in updates, saves the race at whole seconds and plays the
// input back update by update, so the rate changes on one of those seconds, which are remembered: playback changes
// its rate at the same places.
void port_tick_begin_update();
void port_tick_race(bool race);
// cReplay::update while recording, at an update (RecordTick): whether it starts a second of the race, and so of the
// recording; a new rate takes effect there. It and port_tick_playback also settle by the update's number whether it
// starts a 60 Hz frame, so playback has those where recording had them. Then that time in 60ths of a second.
bool port_tick_record(int tick);
int port_tick_record_time(int tick);
double port_tick_record_seconds(int tick); // the same as it is, for any update recorded so far
// While playing back, as playback moves on to an update.
void port_tick_playback(int tick);
void port_tick_jump(int tick); // as it jumps to one, whose saved state is back but which hasn't run yet
// The rates in a saved replay, and the race's settings and cheats (race_rules.h): puts them in out (size bytes) and returns how many bytes that took, and takes them back.
int port_tick_save_rates(char* out, int size);
void port_tick_load_rates(const char* data);
// The terrain detail setting: what the distances of the coarser grids are multiplied by.
float port_terrain_detail();
// Whether the race on is shown mirrored, left for right (the mirror_mode setting). The course and the riders stay as
// they are: the picture, the stereo sound and the players' sideways input are what is swapped.
bool port_mirror_mode();
// The rider detail setting: the level of detail a rider is drawn at, given the PS2's choice for its distance.
int port_rider_lod(int lod);
// How many times the PS2's distance scenery is drawn to, and streamed in for (Settings > Games > Render distance).
float port_render_distance();
// The Field of view setting: half the angle a race's camera sees from side to side, in radians, from the game's own. What the
// setting widens is the picture, not the angle, so that it does the same to every camera.
float port_field_of_view(float half);
// Whether the default playlist may play any of its songs anywhere, not only those meant for the kind of event.
bool port_any_music();
// Whether a race's computer riders may be anyone, the hidden characters included.
bool port_any_characters();

// For code that runs per drawn frame: whether a 60th of a second has begun since it last asked.
bool port_tick_new_frame60();

// Test races (the launcher's --game-option=quick_race): whether the computer drives the player's rider (quick_race_ai),
// the start of a race, which sets the random numbers so that the same options give the same race, and each 60th of a
// second of it, which logs a check of where the riders are every ten seconds.
bool port_test_auto_player();
void port_test_race_start();
void port_test_race_tick();
// Every update of a test race: adds up how the riders ride, which the ten-second log shows ("race ride"), to compare
// races at different update rates.
void port_test_race_update();

// The pads, for code that only runs on the 60 Hz frames: between begin and end their buttons also show the presses of
// the updates since the last one.
void port_tick_pads_begin();
void port_tick_pads_end();

// The benchmark mode (port/game/profile.cpp). The game thread says what it is doing; port_profile_stage returns what it
// did before. port_uncapped: draw the race again now instead of waiting for the next update.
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
bool port_uncapped();

#endif // PS2_TICK_H
