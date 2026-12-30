// SSX 3 as an SSX Universe game module: the module table the host loads (host/host_api.h) and the port's platform
// interface (game/port_game.h) on top of the host's table. Takes the place of SSX3AR's port/desktop/game_host.cpp
// and desktop_main.cpp: the window, the controllers and the audio device are the host's.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>

#include "ssx/host/host_api.h"

#include "../core/arena.h"
#include "../core/log.h"
#include "../core/threads.h"
#include "../game/cheats.h"
#include "../game/port_game.h"
#include "../vfs/game_files.h"

#if defined(_WIN32)
#define SSX_MODULE_EXPORT extern "C" __declspec(dllexport)
#else
#define SSX_MODULE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

const SsxHostApi* g_host = nullptr;
std::atomic<bool> g_quit{false};
std::atomic<int64_t> g_present_start{0}; // when the game thread started waiting in present (steady clock), 0 outside
std::string g_save_dir;
std::string g_card_dir;

// The audio the host pulls (stereo s16 at kAudioRate), from the callback sound_output.cpp registers.
constexpr int kAudioRate = 48000;
port::AudioPull g_audio_pull = nullptr;
void* g_audio_user = nullptr;

void audio_pull(int16_t* frames, int count, void* user)
{
    (void)user;
    if (g_audio_pull) {
        g_audio_pull(frames, count, g_audio_user);
    } else {
        memset(frames, 0, (size_t)count * 4);
    }
}

bool commit(void* address, size_t size)
{
    return g_host && g_host->commit_memory && g_host->commit_memory(g_host->host, address, size) != 0;
}

uint8_t axis_byte(float v)
{
    int b = 0x80 + (int)(v * 127.5f);
    return (uint8_t)(b < 0 ? 0 : b > 255 ? 255 : b);
}

void set_env(const char* name, const char* value)
{
#if defined(_WIN32)
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

// Testing options (the launcher's --game-option=key=value) as the switches the game code reads (SSX3AR's names):
// quick_race=<location file, or 1 for Snow Jam> boots through the debug front end straight into a race,
// quick_race_char=<n> picks the rider and quick_race_mode a freeride, a career race or a slopestyle. quick_race_ai=1 lets the
// computer drive the player's rider, and quick_race_seed=<n> picks other random numbers than the usual fixed ones.
// quick_race_players=2 is a split screen race.
// quick_race_loop=<n> leaves each race after n seconds and starts the next, to look for leaks (memory_watch.h).
// record_ride=<file> writes down how the riders of a race move, for SSX Online's physics to be checked against
// (docs/adr/0006-ssx-online-engine.md), and record_view=<file> what the first rider looks like and from where.
// test_speed=<n> runs the game up to n times as fast, so that a test gets to the end of a race sooner.
void apply_test_options(const SsxHostApi* host)
{
    static const struct {
        const char* option;
        const char* env;
    } kSwitches[] = {
        {"quick_race", "SSX3AR_RACE"},
        {"quick_race_char", "SSX3AR_RACE_CHAR"},
        {"quick_race_mode", "SSX3AR_RACE_MODE"},
        {"quick_race_ai", "SSX3AR_RACE_AI"},
        {"quick_race_seed", "SSX3AR_RACE_SEED"},
        {"quick_race_loop", "SSX3AR_RACE_LOOP"},
        {"quick_race_players", "SSX3AR_RACE_PLAYERS"},
        {"test_speed", "SSX3AR_TEST_SPEED"},
        {"slow_reads", "SSX3AR_SLOW_READS"},
        {"record_ride", "SSX3AR_RECORD_RIDE"},
        {"record_view", "SSX3AR_RECORD_VIEW"},
    };
    if (!host->option) {
        return;
    }
    for (const auto& s : kSwitches) {
        const char* value = host->option(host->host, s.option);
        if (value && *value) {
            set_env(s.env, value);
            PORT_LOGI("test option %s=%s", s.option, value);
        }
    }
}

// Settings > Games options the game code reads, as switches. skip_intros (default off) leaves the front end's
// intro movies out (SSX3AR_SKIP_INTROS, read by port::run_game). The others are read as they are used, so that they can
// change while the game runs: terrain_detail (port/game/tick.cpp).
void apply_options(const SsxHostApi* host)
{
    const char* skip = host->option ? host->option(host->host, "skip_intros") : nullptr;
    const bool skipIntros = skip && strcmp(skip, "true") == 0;
    set_env("SSX3AR_SKIP_INTROS", skipIntros ? "1" : "0");
    PORT_LOGI("intro videos %s", skipIntros ? "skipped" : "on");
}

int run(const SsxHostApi* host, int argc, char** argv)
{
    if (!host || host->version != SSX_HOST_API_VERSION || host->size < sizeof(SsxHostApi)) {
        return 1;
    }
    g_host = host;
    g_quit = false;
    // The arena: the game's own memory, which its 32-bit references can reach (up to 2 GB, ps2/ptr32.h).
    constexpr uint64_t kArenaSize = 2048ull << 20;
    void* arena = host->reserve_memory ? host->reserve_memory(host->host, kArenaSize) : nullptr;
    if (!arena) {
        PORT_LOGE("the host could not reserve %llu MB for the game", (unsigned long long)(kArenaSize >> 20));
        return 1;
    }
    port::arena_set_committer(commit);
    port::arena_init(arena, (size_t)kArenaSize);

    const char* save = host->save_directory ? host->save_directory(host->host) : nullptr;
    g_save_dir = save ? save : "";
    const char* cards = host->memory_card_directory ? host->memory_card_directory(host->host) : nullptr;
    g_card_dir = cards && *cards ? cards : g_save_dir;
    const char* install = host->install_directory ? host->install_directory(host->host) : nullptr;
    std::string files = std::string(install ? install : "") + "files";
    if (!port::game_files().open(files)) {
        PORT_LOGE("could not open the game's files in %s", files.c_str());
        return 1;
    }
    if (const char* mods = host->mod_list ? host->mod_list(host->host) : nullptr) port::game_files().add_mods(mods);
    PORT_LOGI("running from %s, saves in %s", files.c_str(), g_save_dir.c_str());
    apply_test_options(host);
    apply_options(host);
    int result = port::run_until_left(port::run_game, argc, argv);
    g_quit = true; // whichever way it ended, its other threads end too
    if (!port::stop_threads(std::chrono::seconds(4))) {
        PORT_LOGE("a thread of the game did not stop");
        return SSX_RUN_STILL_BUSY;
    }
    port::close_files();
    port::close_card_files();
    PORT_LOGI("the game ended (%d)", result);
    return result;
}

SsxGameModule make_module()
{
    SsxGameModule m = {};
    m.version = SSX_HOST_API_VERSION;
    m.size = sizeof(SsxGameModule);
    m.game_id = "ssx3";
    m.run = run;
    m.cheats = port::cheats::list(&m.cheat_count);
    m.get_cheat = port::cheats::get;
    m.set_cheat = port::cheats::set;
    return m;
}

const SsxGameModule kModule = make_module();

} // namespace

SSX_MODULE_EXPORT const SsxGameModule* ssx_game_module(void)
{
    return &kModule;
}

namespace port {

void log(int level, const char* format, ...)
{
    char line[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    if (g_host && g_host->log) {
        g_host->log(g_host->host, level, line);
    } else {
        fprintf(stderr, "[ssx3] %s\n", line);
    }
}

bool option_on(const char* key, bool fallback)
{
    const char* value = g_host && g_host->option ? g_host->option(g_host->host, key) : nullptr;
    return value ? strcmp(value, "true") == 0 : fallback;
}

bool option_is(const char* key, const char* choice)
{
    const char* value = g_host && g_host->option ? g_host->option(g_host->host, key) : nullptr;
    return value && strcmp(value, choice) == 0;
}

int option_int(const char* key, int fallback)
{
    const char* value = g_host && g_host->option ? g_host->option(g_host->host, key) : nullptr;
    return value && *value ? atoi(value) : fallback;
}

void present_frame(const SsxGfxFrame& frame)
{
    tell_now_playing();
    g_present_start = std::chrono::steady_clock::now().time_since_epoch().count();
    if (g_host && g_host->present && g_host->present(g_host->host, &frame) != 0) {
        g_quit = true;
    }
    g_present_start = 0;
}

bool host_holding()
{
    using Clock = std::chrono::steady_clock;
    const int64_t start = g_present_start.load();
    return start != 0 && Clock::now() - Clock::time_point(Clock::duration(start)) > std::chrono::milliseconds(150);
}

int render_scale()
{
    return (g_host && g_host->render_scale) ? g_host->render_scale(g_host->host) : 1;
}

int frame_rate()
{
    const int rate = (g_host && g_host->frame_rate) ? g_host->frame_rate(g_host->host) : 60;
    return option_int("frame_rate", rate); // the option: test runs only (--game-option)
}

bool timings_wanted()
{
    return g_host && g_host->timings_wanted && g_host->timings_wanted(g_host->host);
}

void frame_timings(const SsxTiming* timings, uint32_t count)
{
    if (g_host && g_host->frame_timings) g_host->frame_timings(g_host->host, timings, count);
}

bool frame_rate_unlimited()
{
    return (g_host && g_host->frame_rate_unlimited && g_host->frame_rate_unlimited(g_host->host)) ||
           option_on("uncapped", false); // the option: test runs only (--game-option)
}

void set_activity(const char* text)
{
    if (g_host && g_host->set_activity) {
        g_host->set_activity(g_host->host, text);
    }
}

void open_menu()
{
    if (g_host && g_host->open_menu) {
        g_host->open_menu(g_host->host);
    }
}

void save_picture()
{
    if (g_host && g_host->save_picture) {
        g_host->save_picture(g_host->host);
    }
}

float sound_volume(int kind)
{
    return g_host && g_host->sound_volume ? g_host->sound_volume(g_host->host, kind) : 1.0f;
}

uint32_t button_pictures()
{
    return g_host && g_host->button_pictures ? g_host->button_pictures(g_host->host) : 0;
}

bool button_picture(int button, uint32_t width, uint32_t height, uint8_t* rgba)
{
    return g_host && g_host->button_picture && g_host->button_picture(g_host->host, button, width, height, rgba) != 0;
}

float display_aspect()
{
    float aspect = (g_host && g_host->display_aspect) ? g_host->display_aspect(g_host->host) : 0.0f;
    return aspect > 0.0f ? aspect : 4.0f / 3.0f;
}

bool quit_requested()
{
    if (!g_quit && g_host && g_host->quit_requested && g_host->quit_requested(g_host->host)) {
        g_quit = true;
    }
    return g_quit;
}

void rumble(int port, float large, float small)
{
    if (g_host && g_host->rumble) {
        g_host->rumble(g_host->host, port, large, small);
    }
}

bool read_pad(int port, PadState* state)
{
    SsxPadState in;
    memset(&in, 0, sizeof(in));
    if (!g_host || !g_host->read_pad || !g_host->read_pad(g_host->host, port, &in)) {
        return false;
    }
    PadState s;
    memset(&s, 0, sizeof(s));
    uint16_t down = 0;
    // The DualShock's bits and pressure bytes (see port_game.h): south is Cross, east Circle, west Square, north
    // Triangle; the analog triggers are L2 and R2.
    auto press = [&](int bit, bool on, int pressure, float amount) {
        if (on) {
            down |= (uint16_t)(1u << bit);
        }
        if (pressure >= 0) {
            s.pressure[pressure] = on ? (uint8_t)(amount * 255.0f) : 0;
        }
    };
    press(0, (in.buttons & SSX_PAD_BACK) != 0, -1, 1.0f);
    press(1, (in.buttons & SSX_PAD_LEFT_STICK) != 0, -1, 1.0f);
    press(2, (in.buttons & SSX_PAD_RIGHT_STICK) != 0, -1, 1.0f);
    press(3, (in.buttons & SSX_PAD_START) != 0, -1, 1.0f);
    press(4, (in.buttons & SSX_PAD_UP) != 0, 2, 1.0f);
    press(5, (in.buttons & SSX_PAD_RIGHT) != 0, 0, 1.0f);
    press(6, (in.buttons & SSX_PAD_DOWN) != 0, 3, 1.0f);
    press(7, (in.buttons & SSX_PAD_LEFT) != 0, 1, 1.0f);
    press(8, in.left_trigger > 0.25f, 10, in.left_trigger);
    press(9, in.right_trigger > 0.25f, 11, in.right_trigger);
    press(10, (in.buttons & SSX_PAD_LEFT_SHOULDER) != 0, 8, 1.0f);
    press(11, (in.buttons & SSX_PAD_RIGHT_SHOULDER) != 0, 9, 1.0f);
    press(12, (in.buttons & SSX_PAD_NORTH) != 0, 4, 1.0f);
    press(13, (in.buttons & SSX_PAD_EAST) != 0, 5, 1.0f);
    press(14, (in.buttons & SSX_PAD_SOUTH) != 0, 6, 1.0f);
    press(15, (in.buttons & SSX_PAD_WEST) != 0, 7, 1.0f);
    s.buttons = (uint16_t)~down;
    s.lx = axis_byte(in.left_x);
    s.ly = axis_byte(in.left_y);
    s.rx = axis_byte(in.right_x);
    s.ry = axis_byte(in.right_y);
    *state = s;
    return true;
}

void start_audio(AudioPull pull, void* user)
{
    static std::once_flag started;
    g_audio_pull = pull;
    g_audio_user = user;
    std::call_once(started, [] {
        if (g_host && g_host->start_audio) {
            g_host->start_audio(g_host->host, audio_pull, nullptr, kAudioRate, 2);
        }
    });
}

int audio_rate()
{
    return kAudioRate;
}

const char* save_directory()
{
    return g_save_dir.c_str();
}

const char* memory_card_directory()
{
    return g_card_dir.c_str();
}

} // namespace port
