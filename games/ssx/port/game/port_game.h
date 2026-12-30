// What the SSX port's game-side code asks of the module (host/module.cpp). After SSX 3's game/port_game.h.
#pragma once

#include <stdint.h>

#include <string>

struct SsxTiming; // ssx/host/host_api.h

namespace port {

// The game itself: the boot sequence, then the game's main loop (game/boot_native.cpp).
int run_game(int argc, char** argv);

// The host holds the game (its in-game menu is open): the game's time waits.
bool host_holding();

// The host has asked the game to end.
bool quit_requested();

// The shape the picture is shown at (the launcher's Display > Aspect ratio), width over height; 4:3 when not known.
float display_aspect();

// How many pixels wide and high the host draws each of a frame's (Settings > Graphics > Game resolution).
int render_scale();

// The course a test run wants (--game-option=test_course=<n>, its place in main/gamedata.cpp's list: 0 Snowdream, 1 Mesablanca,
// 3 Pipedream, 4 Tokyo Megaplex, 5 Elysium Alps, 6 Aloha Ice Jam, 8 Merqury City, 9 Untracked), whichever the menu chose and
// whether it is open yet; -1 for the menu's.
int test_course();
// The kind of event a test run wants (--game-option=test_mode=<n>, the game's Roster.Mode), or -1; and how many play
// (--game-option=test_players=2: split screen, with a second controller that only pushes forward).
int test_mode();
int test_players();
// How many times as fast a test run plays (--game-option=test_speed=<n>, 1 to 16; vsync has to be off in its settings).
// The same updates, only sooner; the sound is not sped up.
int test_speed();
// Seconds after which a test run's races end for everybody (--game-option=test_finish=<n>), to get to what follows; 0
// for never.
int test_finish();

// The race's random numbers in a test run (--game-option=test_seed=<n>, above 0), so that the same options give the same
// race; its log then has "race check" and "race ride" lines (game/tick.cpp). 0 for none.
int test_seed();

// The launcher's Display > Frame rate, updates a second, and whether it is on Unlimited; a test run's
// --game-option=frame_rate=<n> and uncapped=true go before it.
int frame_rate();
bool frame_rate_unlimited();
// Whether the launcher wants to know what each frame's time goes on, and what the last one's went on (the host API's
// timings_wanted and frame_timings); from game/profile.cpp.
bool timings_wanted();
void frame_timings(const SsxTiming* timings, uint32_t count);
// How often the timer thread ticks now (game/tick.cpp).
int tick_clock_hz();

// A short sleep in the film player's own loop (video/ps2videoplayer.cpp), which ends the thread if the player leaves.
void film_wait();
// A film's start (pictures -1) or end, for the log.
void film_note(const char* name, int pictures, bool skipped);

// Opens the launcher's menu; the game is paused at its next present (the host API's open_menu).
void open_menu();
// Tells the host what the player is doing now, in words (now_playing.cpp). On the game's thread.
void tell_now_playing();
// The host API's set_activity.
void set_activity(const char* text);

// An option's text as it is, empty when the host doesn't say; for test runs' own (--game-option).
std::string option_text(const char* key);

// An on/off option of Settings > Games (games/ssx/src/options.cpp); off when the host doesn't say.
bool option_on(const char* key);
// Whether a choice option is set to this choice.
bool option_is(const char* key, const char* choice);

// Player port's controller as a DualShock 2 reports it: the buttons active low, the sticks 0..255 with 0x80 in the
// middle, and the 12 pressure bytes (right, left, up, down, triangle, circle, cross, square, L1, R1, L2, R2). False
// when no controller is there. SSX 3's port's.
struct PadState {
    uint16_t buttons;
    uint8_t rx, ry, lx, ly;
    uint8_t pressure[12];
};
bool read_pad(int port, PadState* state);
// What a test run that rides by itself does with the first controller (game/test_run.cpp).
void test_ride(PadState* state);
// The same for the second one (test_players=2): it joins in the menus and pushes forward in the race.
void test_ride_second(PadState* state);
// Runs the pad's two motors, 0..1, until the next call.
void rumble(int port, float large, float small);
// Stops the motors of the players who have switched vibration off (Settings > Controls); rumble leaves them still then.
void update_vibration();
// How loud the player wants a kind of sound (host_api.h's SsxSoundKind), 0..1 without the master volume. SSX 3's port's.
float sound_volume(int kind);

// Audio output: the host pulls interleaved signed 16-bit stereo PCM at audio_rate() Hz from the game's mixer through
// this callback, on its own audio thread. port/game registers the callback when its sound back end starts. SSX 3's
// port's.
using AudioPull = void (*)(int16_t* frames, int count, void* user);
void start_audio(AudioPull pull, void* user);
int audio_rate();

// The console's memory cards, shared with its other games (the host API's memory_card_directory); card 1 is mc0/.
const char* memory_card_directory();
// The port's own save folder (the host API's save_directory), which may not be there yet.
const char* save_directory();
// Closes the card files the game left open (sdk_mc.cpp).
void close_card_files();

} // namespace port
