// The port's native pieces that plug into the game's own interfaces (compiled with the game's settings), and the
// small interface between them and the host bridge (host/module.cpp). From SSX3AR's port/game/port_game.h, without
// its AR parts; the frame now goes to the host as an SsxGfxFrame (graphics_record.cpp) instead of a GL texture.
//
// Threading: the game runs on one thread of its own, the "game thread" (the PS2's main thread): the host's call to
// the module's run function.
#pragma once

#include <stdint.h>

class cExecutionMan;
struct SsxGfxFrame;

struct SsxTiming; // ssx/host/host_api.h

namespace port {

// --- provided by port/game ---------------------------------------------------------------------------------

// The native execution manager (timer and load threads), used in place of cPS2ExecutionMan.
cExecutionMan* create_execution_man();

// Boots the game (the native systemInit) and runs its main loop; returns when the game exits. Called on
// the game thread, through run_until_left (core/threads.h), which ends it when the host asks to quit.
int run_game(int argc, char** argv);

// Closes the files the game still has open, once its threads have stopped.
void close_files();      // filesys_device.cpp
void close_card_files(); // sdk_mc.cpp

// --- provided by the host bridge (host/module.cpp) ------------------------------------------------------------

// Hands a finished frame to the host (cPS2GraphicsMan::FlipDisplayBuffers), on the game thread. Returns once the host
// has taken it.
void present_frame(const SsxGfxFrame& frame);

// Whether the host is holding the game: it took no frame for a while (the in-game menu is open). The game's clocks and its
// mixer wait too, or a movie or the music would run on without its picture. Any thread.
bool host_holding();

// True once the player has asked to leave the game.
bool quit_requested();

// The shape the host shows the picture in (width / height).
float display_aspect();

// How many pixels wide and high the host draws each of a frame's (Settings > Graphics > Game resolution).
int render_scale();

// Controller state for pad port 0..1 in the PS2 pad's own format, so the game's pad code reads it unchanged:
// buttons active-low (bit set = released) in the DualShock order (bit 0 Select, 3 Start, 4 Up, 5 Right, 6 Down,
// 7 Left, 8 L2, 9 R2, 10 L1, 11 R1, 12 Triangle, 13 Circle, 14 Cross, 15 Square), sticks 0..255 centred on 0x80,
// and the pressure bytes (0..255) of the analog buttons in DualShock 2 order: right, left, up, down, triangle,
// circle, cross, square, L1, R1, L2, R2. Returns false when no pad is there.
struct PadState {
    uint16_t buttons;
    uint8_t rx, ry, lx, ly;
    uint8_t pressure[12];
};
bool read_pad(int port, PadState* state);
// Runs the pad's two motors, 0..1, until the next call.
void rumble(int port, float large, float small);

// Audio output: the host pulls interleaved signed 16-bit stereo PCM at audio_rate() Hz from the game's mixer through
// this callback, on its own audio thread. port/game registers the callback when its sound back end starts.
using AudioPull = void (*)(int16_t* frames, int count, void* user);
void start_audio(AudioPull pull, void* user);
int audio_rate();

// A directory the game may write (memory card saves, settings), with a trailing separator.
const char* save_directory();
// The console's memory cards, shared with its other games (the host API's memory_card_directory); card 1 is mc0/.
const char* memory_card_directory();

// Whether a Settings > Games option of this game is on now ("true"; the player may change it while the game runs),
// or fallback when the host doesn't have it.
bool option_on(const char* key, bool fallback);
// The same for an option whose value is a number.
bool option_is(const char* key, const char* choice);
int option_int(const char* key, int fallback);

// The calls that led here, skipping the innermost, as offsets into this module (0 beyond the first call): for
// diagnostics, named by tools/ssx3/memory_report.py.
void call_stack(uintptr_t* calls, int count, int skip);

// The frame rate the player asked for in the launcher (it may change while the game runs).
int frame_rate();

// Opens the launcher's in-game menu on its settings; the game stops at its next present until the player goes on.
void open_menu();

// Tells the host what the player is doing now, in words (now_playing.cpp). On the game's thread.
void tell_now_playing();
// The host API's set_activity.
void set_activity(const char* text);

// Has the host keep the next frame handed to it as a picture of the player's (the photo mode).
void save_picture();

// How loud the player wants a kind of sound (host_api.h's SsxSoundKind), 0..1 without the master volume.
float sound_volume(int kind);

// Whether to draw as often as the machine can (the launcher's Frame rate on Unlimited, or the test option uncapped).
bool frame_rate_unlimited();
// Whether the launcher wants to know what each frame's time goes on, and what the last one's went on (the host API's
// timings_wanted and frame_timings); from game/profile.cpp.
bool timings_wanted();
void frame_timings(const SsxTiming* timings, uint32_t count);

} // namespace port
