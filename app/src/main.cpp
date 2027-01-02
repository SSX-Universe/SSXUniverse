// SSX Universe entry point. Boots the platform layer, a render device, and the in-engine launcher.
#include "account_link.h"
#include "button_prompts.h"
#include "console.h"
#include "discord_status.h"
#include "event_types.h"
#include "input_mapper.h"
#include "chat_reports.h"
#include "idle_watch.h"
#include "launcher_sound.h"
#include "online_view.h"
#include "frame_times.h"
#include "board_pictures.h"
#include "lobby_room.h"
#include "frame_debug.h"
#include "outfit_room.h"
#include "ssx/core/image.h"
#include "outfit_sharing.h"
#include "character_maker.h"
#include "made_characters.h"
#include "outfit_studio.h"
#include "memory_cards.h"
#include "mod_files.h"
#include "pad_tracker.h"
#include "own_room.h"
#include "party_link.h"
#include "ssx/net/transport.h"
#include "screenshot.h"
#include "replays.h"
#include "shared_ghosts.h"
#include "touch_controls.h"
#include "updater.h"
#include "ssx/core/log.h"
#include "ssx/core/sha256.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/ontour/importer.h"
#include "ssx/games/ssx/events.h"
#include "ssx/games/ssx/importer.h"
#include "ssx/games/ssx/module.h"
#include "ssx/games/ssx3/importer.h"
#include "ssx/games/tricky/events.h"
#include "ssx/games/tricky/importer.h"
#include "ssx/games/ssx/options.h"
#include "ssx/games/tricky/options.h"
#include "ssx/games/ssx3/module.h"
#include "ssx/games/tricky/module.h"
#include "ssx/online/ghost.h"
#include "ssx/online/made_character.h"
#include "ssx/online/records.h"
#include "ssx/online/ssx3/content.h"
#include "ssx/online/ssx/content.h"
#include "ssx/online/ssx/style.h"
#include "ssx/online/tricky/content.h"
#include "ssx/online/tricky/style.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/games/ssx3/options.h"
#include "ssx/host/game_session.h"
#include "ssx/host/gfx_player.h"
#include "ssx/install/library.h"
#include "ssx/install/prepare.h"
#include "ssx/launcher/install_controller.h"
#include "ssx/launcher/launcher_app.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/module.h"
#include "ssx/platform/process.h"
#include "ssx/platform/system_info.h"
#include "ssx/platform/file.h"
#include "ssx/platform/time.h"
#include "ssx/platform/window.h"
#include "ssx/render/button_images.h"
#include "ssx/render/canvas.h"
#include "ssx/render/font_atlas.h"
#include "ssx/rhi/device.h"
#include "ssx/ui/context.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <deque>
#include <format>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

using namespace ssx;

// The launcher's fonts (assets/fonts), built in by app/CMakeLists.txt.
extern const unsigned char kFontRegular[], kFontSemiBold[], kFontBold[];
extern const unsigned kFontRegularSize, kFontSemiBoldSize, kFontBoldSize;


// Written at every build (cmake/BuildVersion.cmake, app/CMakeLists.txt).
extern const char kBuildVersion[];
extern const char kVersionNumber[];  // of it, "0.0.1" alone
extern const char kSsx3DecompCommit[];

namespace {

#ifdef SSX_DEV_BUILD
constexpr bool kDevBuild = true;  // for testers (CMakeLists.txt): the window says so, and the version
#else
constexpr bool kDevBuild = false;
#endif
// SSX Universe's id at Discord. It is no secret: signing in shows it in the address of Discord's page.
constexpr const char* kDiscordClient = "947837110436634624";
#ifdef SSX_BUILD_KEY
constexpr const char* kBuildKey = SSX_BUILD_KEY;  // never logged or shown
#else
constexpr const char* kBuildKey = "";
#endif

// A key of the keyboard held from one game frame to another.
struct ScriptedKey {
  platform::Key key;
  int from, to;
};

struct Options {
  rhi::Backend backend = rhi::Backend::SdlGpu;
  std::string gpuDriver;  // overrides the saved Graphics API setting for this run
#ifdef NDEBUG
  bool validation = false;
#else
  bool validation = true;
#endif
  int width = 0;  // 0 = use the saved windowed size
  int height = 0;
  std::string settingsFile;    // empty = user data folder
  bool noSave = false;
  std::string libraryPath;     // empty = <local data>/Library
  bool admin = false, adminYes = false;  // --admin: no window, but commands for the official server, `adminLine` or typed ones
  std::string adminLine;
  bool room = false;           // --room: no window, but a room of SSX Online that the account signed in here owns
  std::vector<std::string> roomArgs;
  std::string exportText;      // --export-text: a folder for the installed games' texts as tables, for who makes mods
  std::string exportTextures;  // --export-textures: the same for their textures, as PNGs
  std::string installPath;     // offer to install this image at start (like dropping it on the window)
  bool watchDiscs = true;
  bool openOnline = false;     // start on the SSX Online menu
  bool openSingleEvent = false;  // start in the Single Event lobby
  std::string onlineCourse;    // open this SSX Online course at once, by its content id (testing)
  int lobbyCrowd = 0;          // this many more in an online party's lobby, who are only pretended (testing)
  std::string lobbyCamera;     // how the room they are in is looked at, "TURN,TILT" in degrees (testing)
  std::string lobbyCrowdAs;    // all of them as this rider (testing)
  int onlineHost = 0;          // host a party and start it once this many are in it and ready (testing)
  std::string onlineJoin;      // join the party at this address, ready at once (testing)
  double idle = app::IdleWatch::kLeaves;  // seconds until somebody has gone away (testing)
  std::optional<net::Trouble> onlineNet;  // what an internet connection does, put on what this one sends (testing)
  std::string onlineSound;     // write what is heard of the ride to this WAV file (testing)
  std::string onlineGhostTo;   // write the finished run there as a ghost (testing)
  std::string onlineGhost;     // ride by that ghost, and log whether it is the same run (testing)
  u32 onlineSeed = 1;          // of a scripted ride's chance; a player's event gets another each time
  std::string onlineWatch, onlineValidate;  // show that run again, or find out whether it is what it says (testing)
  std::string onlineRival;     // race against that ghost (testing)
  std::string onlineCheck;     // hold its riding against this ride recorded in the game, and leave (testing)
  std::string onlineRide;      // how to ride there (testing)
  std::array<std::string, online::kMostPlayersHere - 1> onlineGuestRides, onlineGuestRiders;  // likewise of players 2 to 4, and as whom
  online::EventChoices onlineChoices;  // of the options of the game it is played as (testing)
  launcher::EventType onlineEvent = launcher::EventType::Race;
  int onlineOpponents = 0;     // against this many computer riders (testing)
  std::string onlineRider;     // and as whom, by their content id (testing)
  std::string onlineGame;  // which game is played; none: the rider's
  std::string onlineOutfit;    // in what, as the settings file has it (testing)
  std::optional<online::CameraView> onlineStart;   // set off from there, the yaw being the way they face (testing)
  std::optional<online::CameraView> onlineCamera;  // look at it from here (testing)
  std::optional<launcher::SettingsPage> settingsPage;  // open settings on this page at start
  std::string screenshotPath;  // when set: render, save a PNG, exit
  int screenshotFrame = 40;    // frame to capture, so animations have settled
  int select = -1;             // preselect an entry (testing)
  std::vector<std::string> keys;  // scripted navigation, one per frame (testing)
  std::string play;            // start this game at once (its id, e.g. ssx3)
  bool log = false;            // keep what is logged in a file
  bool logDetails = false;     // the play-by-play too
  std::string logPath;         // which; empty = a new one in <user data>/Logs
  bool leaderboards = false;    // start on SSX Online's leaderboards (testing)
  bool serverPreview = false;   // start on the official server's screen, with made-up parties (testing)
  bool serverSignedIn = false;  // and signed in
  std::string discordPipe;      // a pretend Discord's pipe (testing); empty: the real one, if it runs
  std::string server;           // where the official server is (testing); empty: there is none
  bool workshop = false, workshopPreview = false;  // start in the Workshop, also with made-up mods (testing)
  int workshopPage = 0;
  bool memoryCards = false;     // start on the memory cards (testing)
  bool prepare = false;         // only get the games ready, without a window (docs/recomplauncher.md)
  std::vector<install::PrepareDisc> discs;  // for it
  std::string stylesPath;      // the player's own launcher styles; empty = <user data>/Styles
  std::string savesPath;       // empty = <user data>/Saves; each game writes in <saves>/<game id>/
  std::vector<std::pair<int, u32>> gameKeys;  // scripted game presses: (game frame, SSX_PAD_* button) (testing)
  std::vector<ScriptedKey> gameKeyboard;  // the same for keys of the keyboard; the real one and controllers are then ignored
  int gameLeaveFrame = -1;     // scripted leave (testing)
  int playAgain = 0;           // how often --play starts its game again after leaving it (testing)
  std::vector<int> gameMenuFrames;  // scripted in-game menu toggles (testing)
  std::vector<std::pair<int, std::string>> consoleFrames;  // console@frame of --game-keys: ` is pressed; console-help@frame: that is run
  std::vector<int> pictureFrames;  // when F12 is pressed: picture@frame of --game-keys
  std::vector<int> loadingPictures;  // the same of a party's race while it loads: picture-loading@frame
  std::vector<std::pair<int, std::string>> gameMenuKeys;  // scripted menu navigation: (frame, --keys name) (testing)
  bool background = false;     // the window is never shown and never takes the focus (testing)
  bool mute = false;           // a running game plays no sound (testing)
  bool allGames = false;       // list the games whose work hasn't begun too (U toggles it)
  bool label = false;          // the picture says what is running, to tell screenshots apart (testing)
  bool showFps = false;        // the frame-rate counter starts shown (F3 toggles it; testing)
  bool showDebug = false;      // and all of the frame (F3 twice)
  std::vector<std::pair<std::string, std::string>> gameOptions;  // passed to the game as its options (testing)
  std::string updateFrom;      // look for updates of SSX Universe at this address (testing)
  std::string updateKey;       // signed with the key in this file (testing)
  int renderScale = 0;         // a running game's frame is drawn this many times its own size, whatever the settings say
  std::vector<std::string> args;  // the command line, for starting the launcher again after a game
};

void PrintUsage() {
  std::puts(
      "\"SSX Universe\" [options]\n"
      "  --backend=sdlgpu|null   render backend (default sdlgpu)\n"
      "  --gpu-driver=NAME       vulkan or direct3d12 for this run (default: the saved setting)\n"
      "  --size=WxH              window size for this run (default: the saved setting)\n"
      "  --no-validation         disable the Vulkan validation layer\n"
      "  --settings-file=PATH    read and write settings here instead of the user data folder\n"
      "  --no-save               never write the settings file\n"
      "  --room [--game ssx|tricky|ssx3] [--most N] [--next vote|random|pick] [--next-game ...] [--next-map ...] [--event KIND] [--port N] [--private]\n"
      "                          hold a room for others on the official server, without a window, until Ctrl+C\n"
      "  --export-text=PATH      write the installed games' texts to a folder as CSV files, for mods, and stop\n"
      "  --export-textures=PATH  the same for their textures, as PNG files\n"
      "  --library=PATH          game library folder (default: local app data)\n"
      "  --install=PATH          offer to install this disc image, as if dropped on the window\n"
      "  --no-disc-watch         do not watch the optical drives\n"
      "  --online                start on the SSX Online menu\n"
      "  --server-preview        start on the official server's screen, filled with made-up parties (=signed-in: as a player)\n"
      "  --single-event          start in the Single Event lobby\n"
      "  --online-course=ID      open an SSX Online course at once (e.g. ssx3/course/ARA1)\n"
      "  --online-host=N         host an online party on --online-course, which starts once N players are in it\n"
      "  --lobby-camera=TURN,TILT turn the camera in an online party's lobby by so many degrees\n"
      "  --lobby-crowd=N[,ID]    pretend that N more players are in an online party's lobby (all as that rider)\n"
      "  --online-join=ADDRESS   join the online party hosted there, and be ready (with --background, both only on this machine)\n"
      "  --online-net=D,J,L      hold what is sent back D ms and up to J more, and lose L% of it, as over the internet\n"
      "                          (without a party: log how this rider would look over that)\n"
      "  --online-record-sound=FILE  write what there is to hear of an SSX Online ride to a WAV file, step by step\n"
      "  --online-record-ghost=FILE  write the finished run there as a ghost\n"
      "  --online-ghost=FILE     race against that ghost, on its course and as its game; best: against the best\n"
      "                          run kept of the event, and each better one after it\n"
      "  --online-seed=N         other chance for a scripted ride, as every event of a player's has (1)\n"
      "  --online-watch=FILE     show that run again, as Watch replay on the leaderboards does\n"
      "  --online-validate=FILE  find out whether that run is what it says, as Validate run does\n"
      "  --online-check-ghost=FILE  ride by that ghost, and log whether it is the same run\n"
      "  --online-check-ride=FILE  hold SSX Online's riding against one recorded with --game-option=record_ride=FILE\n"
      "  --online-rider=ID       ride as this one, by their content id (e.g. ssx3/rider/mac), and by their game's rules\n"
      "  --online-game=ID        play it as this game (ssx3, tricky or ssx), not the rider's\n"
      "  --online-outfit=TEXT    in this outfit, as the settings file has it, instead of the one chosen\n"
      "  --online-opponents=N    with this many computer riders\n"
      "  --online-options=LIST   with these of its game's event options (abilities=11;difficulty=2)\n"
      "  --online-event=KIND     race (the usual), slopestyle, mirror-race, mirror-slopestyle, freeride, knockdown or time-challenge\n"
      "  --online-rider2=ID      with another player as this rider, in a part of the window; 3 and 4 likewise\n"
      "  --online-ride2=LIST     and how that one rides\n"
      "  --online-ride=LIST      ride there by a script, a step a frame (e.g. right@60-120,jump@200-230)\n"
      "  --online-start=X,Y,Z,YAW      set off from there (metres and degrees)\n"
      "  --online-camera=X,Y,Z,YAW,PITCH  look at it from there (metres and degrees; for screenshots)\n"
      "  --settings=PAGE         open settings at start: games, display, graphics, audio, controls, mods or launcher\n"
      "  --screenshot=PATH       render a few frames, save a PNG and exit\n"
      "  --frames=N              frame to capture with --screenshot (default 40)\n"
      "  --select=N              preselect launcher entry N (for testing)\n"
      "  --memory-cards          start on the memory cards\n"
      "  --keys=a,b,c            scripted nav: up,down,left,right,accept,back, or join, join2, join3 (Start on another controller)\n"
      "                          pad-added shows the controller notice, console opens or closes the console,\n"
      "                          console-help runs its command help\n"
      "  --play=GAME             start an installed game at once (its id, e.g. ssx3)\n"
      "  --play-again=N          start --play's game again N times after leaving it (for testing)\n"
      "  --saves=PATH            games write their saves under PATH instead of the user data folder\n"
      "  --game-keys=B@F,...     press pad button B (start, south, east, west, north, up, down, left, right, l1, r1,\n"
      "                          back; leave leaves the game; menu opens or closes the in-game menu, ui-K presses\n"
      "                          --keys name K in it) at game frame F (testing); with --screenshot, --frames counts\n"
      "                          game frames, and frames with the menu open; key-K@F-G holds key K of the keyboard\n"
      "                          (Space, A, Left, ...) from frame F to G\n"
      "  --render-scale=N        draw a running game at N times its own resolution (1-8), whatever the settings say\n"
      "  --log                   also write the log to a file: a new one for each run in Logs, in the user data folder\n"
      "  --log=PATH              or to this one\n"
      "  --log-details           log the play-by-play too: each time a controller shakes, what a course sounds like, ...\n"
      "  --prepare               only get the games in the library ready, without a window, and say how far that is\n"
      "  --disc=GAME:PATH        with it: install that game from this disc image first, if it isn't yet\n"
      "  --background            never show the window, take the focus or use a controller (for test runs)\n"
      "  --mute                  a running game plays no sound\n"
      "  --workshop              start in the Workshop; --workshop-preview=N on its page N, with made-up mods\n"
      "  --all-games             list the games that aren't started yet (U toggles it)\n"
      "  --fps                   show the frame-rate counter (F3 toggles it)\n"
      "  --fps=full              and where each frame's time goes (F3 twice)\n"
      "  --label                 write on the picture what is running: the game itself, SSX Online or the launcher\n"
#ifndef SSX_RELEASE_BUILD
      "  --discord-pipe=NAME     tells what is played to a pretend Discord on that pipe (testing)\n"
      "  --server=ADDRESS        take that for SSX Online's official server: https, or http from 127.0.0.1 (testing)\n"
      "  --update-from=ADDRESS   look for a newer SSX Universe there: https, or http from 127.0.0.1 (testing)\n"
      "  --update-key=FILE       the public key it has to be signed with, 65 bytes in hex; one or two, a line each\n"
#endif
      "  --game-option=KEY=VAL   give the game this option, over its saved one (testing; e.g. SSX 3's\n"
      "                          quick_race=1 starts a race on Snow Jam at once)");
}

bool StartsWith(const std::string& s, const char* prefix, std::string& value) {
  const std::string p(prefix);
  if (s.rfind(p, 0) != 0) return false;
  value = s.substr(p.size());
  return true;
}

bool ParseOptions(std::vector<std::string> args, Options& opt) {
  opt.args = std::move(args);
  bool roomValue = false;  // the next one belongs to the one before
  bool adminLine = false;  // and may, if it is no option
  for (const std::string& arg : opt.args) {
    std::string v;
    if (std::exchange(roomValue, false)) {
      opt.roomArgs.push_back(arg);
    } else if (std::exchange(adminLine, false) && !arg.starts_with("--")) {
      opt.adminLine = arg;
    } else if (arg == "--help" || arg == "-h") {
      PrintUsage();
      return false;
    } else if (arg == "--log") {
      opt.log = true;
    } else if (arg == "--log-details") {
      opt.logDetails = true;
    } else if (StartsWith(arg, "--log=", v)) {
      opt.log = true;
      opt.logPath = v;
    } else if (StartsWith(arg, "--backend=", v)) {
      if (!rhi::ParseBackend(v, opt.backend)) {
        std::fprintf(stderr, "Unknown backend '%s'\n", v.c_str());
        return false;
      }
    } else if (StartsWith(arg, "--size=", v)) {
      if (std::sscanf(v.c_str(), "%dx%d", &opt.width, &opt.height) != 2 || opt.width < 320 || opt.height < 240) {
        std::fprintf(stderr, "Bad --size '%s'\n", v.c_str());
        return false;
      }
    } else if (StartsWith(arg, "--gpu-driver=", v)) {
      opt.gpuDriver = v;
    } else if (arg == "--no-validation") {
      opt.validation = false;
    } else if (StartsWith(arg, "--settings-file=", v)) {
      opt.settingsFile = v;
    } else if (arg == "--no-save") {
      opt.noSave = true;
    } else if (StartsWith(arg, "--export-text=", v)) {
      opt.exportText = v;
    } else if (StartsWith(arg, "--export-textures=", v)) {
      opt.exportTextures = v;
    } else if (StartsWith(arg, "--library=", v)) {
      opt.libraryPath = v;
    } else if (StartsWith(arg, "--install=", v)) {
      opt.installPath = v;
    } else if (arg == "--prepare") {
      opt.prepare = true;
    } else if (StartsWith(arg, "--disc=", v) && v.find(':') != std::string::npos) {
      opt.discs.push_back({v.substr(0, v.find(':')), v.substr(v.find(':') + 1)});
    } else if (arg == "--launcher") {
      // The main screen, as without any options: for RecompLauncher, which wants to know what it starts (docs/recomplauncher.md).
    } else if (arg == "--online") {
      opt.openOnline = true;
    } else if (arg == "--single-event") {
      opt.openSingleEvent = true;
    } else if (StartsWith(arg, "--online-course=", v)) {
      opt.onlineCourse = v;
    } else if (StartsWith(arg, "--online-host=", v)) {
      opt.onlineHost = std::max(1, std::atoi(v.c_str()));
#ifndef SSX_RELEASE_BUILD
    } else if (StartsWith(arg, "--online-idle=", v)) {
      opt.idle = std::max(2.0, std::atof(v.c_str()));
#endif
    } else if (StartsWith(arg, "--online-net=", v)) {
      float delay = 0.0f, jitter = 0.0f, loss = 0.0f;
      if (std::sscanf(v.c_str(), "%f,%f,%f", &delay, &jitter, &loss) >= 1) {
        opt.onlineNet = net::Trouble{.delay = std::clamp(delay, 0.0f, 5000.0f) / 1000.0, .jitter = std::clamp(jitter, 0.0f, 5000.0f) / 1000.0,
                                     .loss = std::clamp(loss, 0.0f, 100.0f) / 100.0};
      }
    } else if (StartsWith(arg, "--lobby-camera=", v)) {
      opt.lobbyCamera = v;
    } else if (StartsWith(arg, "--lobby-crowd=", v)) {
      opt.lobbyCrowd = std::clamp(std::atoi(v.c_str()), 0, static_cast<int>(online::Party::kMostPlayers) - 1);
      if (const size_t comma = v.find(','); comma != std::string::npos) opt.lobbyCrowdAs = v.substr(comma + 1);
    } else if (StartsWith(arg, "--online-join=", v)) {
      opt.onlineJoin = v;
    } else if (StartsWith(arg, "--online-record-sound=", v)) {
      opt.onlineSound = v;
    } else if (StartsWith(arg, "--online-record-ghost=", v)) {
      opt.onlineGhostTo = v;
    } else if (StartsWith(arg, "--online-ghost=", v)) {
      opt.onlineRival = v;
    } else if (StartsWith(arg, "--online-seed=", v)) {
      opt.onlineSeed = static_cast<u32>(std::strtoul(v.c_str(), nullptr, 10));
    } else if (StartsWith(arg, "--online-watch=", v)) {
      opt.onlineWatch = v;
    } else if (StartsWith(arg, "--online-validate=", v)) {
      opt.onlineValidate = v;
    } else if (StartsWith(arg, "--online-check-ghost=", v)) {
      opt.onlineGhost = v;
    } else if (StartsWith(arg, "--online-check-ride=", v)) {
      opt.onlineCheck = v;
    } else if (StartsWith(arg, "--online-event=", v)) {
      using launcher::EventType;
      const std::pair<std::string_view, EventType> kEvents[] = {{"race", EventType::Race}, {"slopestyle", EventType::Slopestyle}, {"mirror-race", EventType::MirrorRace},
                                                                {"mirror-slopestyle", EventType::MirrorSlopestyle}, {"freeride", EventType::Freeride}, {"knockdown", EventType::Knockdown}, {"time-challenge", EventType::TimeChallenge}};
      const auto event = std::find_if(std::begin(kEvents), std::end(kEvents), [&](const auto& e) { return e.first == v; });
      if (event != std::end(kEvents)) opt.onlineEvent = event->second;
      else log::Warn("--online-event is race, slopestyle, mirror-race, mirror-slopestyle, freeride, knockdown or time-challenge, not {}", v);
    } else if (StartsWith(arg, "--online-options=", v)) {
      opt.onlineChoices = online::ReadChoices(v);
    } else if (StartsWith(arg, "--online-opponents=", v)) {
      opt.onlineOpponents = std::clamp(std::atoi(v.c_str()), 0, launcher::kMostOpponents);
    } else if (StartsWith(arg, "--online-game=", v)) {
      opt.onlineGame = v;
    } else if (StartsWith(arg, "--online-rider=", v)) {
      opt.onlineRider = v;
    } else if (StartsWith(arg, "--online-outfit=", v)) {
      opt.onlineOutfit = v;
    } else if (StartsWith(arg, "--online-ride=", v)) {
      opt.onlineRide = v;
    } else if (arg.size() > 15 && (arg.starts_with("--online-ride") || arg.starts_with("--online-rider")) && arg.find('=') != std::string::npos && arg[arg.find('=') - 1] >= '2' &&
               arg[arg.find('=') - 1] <= '4') {
      const size_t at = arg.find('=');
      (arg.starts_with("--online-rider") ? opt.onlineGuestRiders : opt.onlineGuestRides)[static_cast<size_t>(arg[at - 1] - '2')] = arg.substr(at + 1);
    } else if (StartsWith(arg, "--online-start=", v)) {
      online::CameraView from;
      const std::string text(v);
      if (std::sscanf(text.c_str(), "%f,%f,%f,%f", &from.position.x, &from.position.y, &from.position.z, &from.yaw) != 4) {
        std::fprintf(stderr, "Bad --online-start: %s\n", text.c_str());
        return false;
      }
      from.yaw *= 3.14159265f / 180.0f;
      opt.onlineStart = from;
    } else if (StartsWith(arg, "--online-camera=", v)) {
      online::CameraView view;
      const std::string text(v);
      if (std::sscanf(text.c_str(), "%f,%f,%f,%f,%f", &view.position.x, &view.position.y, &view.position.z, &view.yaw, &view.pitch) != 5) {
        std::fprintf(stderr, "Bad --online-camera: %s\n", text.c_str());
        return false;
      }
      view.yaw *= 0.0174532925f;
      view.pitch *= 0.0174532925f;
      opt.onlineCamera = view;
    } else if (arg == "--no-disc-watch") {
      opt.watchDiscs = false;
    } else if (StartsWith(arg, "--settings=", v)) {
      if (v == "launcher") opt.settingsPage = launcher::SettingsPage::Launcher;
      else if (v == "mods") opt.settingsPage = launcher::SettingsPage::Mods;
      else if (v == "graphics") opt.settingsPage = launcher::SettingsPage::Graphics;
      else if (v == "display") opt.settingsPage = launcher::SettingsPage::Display;
      else if (v == "audio") opt.settingsPage = launcher::SettingsPage::Audio;
      else if (v == "controls") opt.settingsPage = launcher::SettingsPage::Controls;
      else if (v == "games") opt.settingsPage = launcher::SettingsPage::Games;
      else {
        std::fprintf(stderr, "Unknown settings page '%s'\n", v.c_str());
        return false;
      }
    } else if (StartsWith(arg, "--screenshot=", v)) {
      opt.screenshotPath = v;
    } else if (StartsWith(arg, "--frames=", v)) {
      opt.screenshotFrame = std::max(1, std::atoi(v.c_str()));
    } else if (StartsWith(arg, "--play=", v)) {
      opt.play = v;
    } else if (arg == "--background") {
      opt.background = true;
    } else if (arg == "--mute") {
      opt.mute = true;
    } else if (arg == "--all-games") {
      opt.allGames = true;
    } else if (arg == "--label") {
      opt.label = true;
    } else if (arg == "--fps") {
      opt.showFps = true;
    } else if (arg == "--fps=full") {
      opt.showFps = opt.showDebug = true;
    } else if (arg == "--leaderboards") {
      opt.leaderboards = true;
    } else if (arg == "--server-preview" || arg == "--server-preview=signed-in") {
      opt.serverPreview = true;
      opt.serverSignedIn = arg.ends_with("signed-in");
    } else if (StartsWith(arg, "--discord-pipe=", v)) {
      opt.discordPipe = v;
    } else if (StartsWith(arg, "--server=", v)) {
      opt.server = v;
    } else if (arg == "--admin") {
      opt.admin = true, adminLine = true;
    } else if (opt.admin && arg == "--yes") {
      opt.adminYes = true;
    } else if (arg == "--room") {
      opt.room = true;
    } else if (opt.room && arg == "--private") {
      opt.roomArgs.push_back(arg);
    } else if (opt.room && (arg == "--game" || arg == "--most" || arg == "--next" || arg == "--next-game" || arg == "--next-map" || arg == "--event" || arg == "--port")) {
      opt.roomArgs.push_back(arg), roomValue = true;
    } else if (arg == "--workshop" || StartsWith(arg, "--workshop-preview=", v)) {
      opt.workshop = true;
      opt.workshopPreview = arg != "--workshop";
      if (opt.workshopPreview) opt.workshopPage = std::clamp(std::atoi(std::string(v).c_str()), 0, launcher::kWorkshopPages - 1);
    } else if (arg == "--memory-cards") {
      opt.memoryCards = true;
    } else if (StartsWith(arg, "--game-option=", v)) {
      const size_t eq = v.find('=');
      if (eq == std::string::npos || eq == 0) {
        std::fprintf(stderr, "Bad --game-option '%s' (want KEY=VALUE)\n", v.c_str());
        return false;
      }
      opt.gameOptions.emplace_back(v.substr(0, eq), v.substr(eq + 1));
    } else if (StartsWith(arg, "--saves=", v)) {
      opt.savesPath = v;
    } else if (StartsWith(arg, "--styles=", v)) {
      opt.stylesPath = v;
    } else if (StartsWith(arg, "--game-keys=", v)) {
      static const std::pair<const char*, u32> kButtons[] = {
          {"start", SSX_PAD_START}, {"back", SSX_PAD_BACK},   {"south", SSX_PAD_SOUTH}, {"east", SSX_PAD_EAST},
          {"west", SSX_PAD_WEST},   {"north", SSX_PAD_NORTH}, {"up", SSX_PAD_UP},       {"down", SSX_PAD_DOWN},
          {"left", SSX_PAD_LEFT},   {"right", SSX_PAD_RIGHT}, {"l1", SSX_PAD_LEFT_SHOULDER}, {"r1", SSX_PAD_RIGHT_SHOULDER},
      };
      size_t start = 0;
      while (start <= v.size()) {
        const size_t comma = std::min(v.find(',', start), v.size());
        const std::string item = v.substr(start, comma - start);
        start = comma + 1;
        const size_t at = item.find('@');
        if (at == 5 && item.compare(0, 5, "leave") == 0) {
          opt.gameLeaveFrame = std::atoi(item.c_str() + 6);
          continue;
        }
        if (item.starts_with("picture-loading@")) {
          opt.loadingPictures.push_back(std::atoi(item.c_str() + 16));
          continue;
        }
        if (at == 7 && item.compare(0, 7, "picture") == 0) {
          opt.pictureFrames.push_back(std::atoi(item.c_str() + 8));
          continue;
        }
        if (at != std::string::npos && (item.starts_with("console@") || item.starts_with("console-"))) {
          opt.consoleFrames.emplace_back(std::atoi(item.c_str() + at + 1), at > 8 ? item.substr(8, at - 8) : std::string());
          continue;
        }
        if (at == 4 && item.compare(0, 4, "menu") == 0) {
          opt.gameMenuFrames.push_back(std::atoi(item.c_str() + 5));
          continue;
        }
        if (at != std::string::npos && at > 3 && item.compare(0, 3, "ui-") == 0) {
          opt.gameMenuKeys.emplace_back(std::atoi(item.c_str() + at + 1), item.substr(3, at - 3));
          continue;
        }
        if (at != std::string::npos && at > 4 && item.compare(0, 4, "key-") == 0) {
          const platform::Key key = platform::KeyFromId(item.substr(4, at - 4));
          const size_t dash = item.find('-', at);
          const int from = std::atoi(item.c_str() + at + 1);
          if (key == platform::Key::Unknown) {
            std::fprintf(stderr, "Bad --game-keys item '%s'\n", item.c_str());
            return false;
          }
          opt.gameKeyboard.push_back({key, from, dash == std::string::npos ? from + 5 : std::atoi(item.c_str() + dash + 1)});
          continue;
        }
        u32 bit = 0;
        for (const auto& [name, b] : kButtons) {
          if (at != std::string::npos && item.compare(0, at, name) == 0 && std::strlen(name) == at) bit = b;
        }
        if (!bit) {
          std::fprintf(stderr, "Bad --game-keys item '%s'\n", item.c_str());
          return false;
        }
        opt.gameKeys.emplace_back(std::atoi(item.c_str() + at + 1), bit);
      }
    } else if (StartsWith(arg, "--update-from=", v)) {
      opt.updateFrom = v;
    } else if (StartsWith(arg, "--update-key=", v)) {
      opt.updateKey = v;
    } else if (StartsWith(arg, "--render-scale=", v)) {
      opt.renderScale = std::clamp(std::atoi(v.c_str()), 1, 8);
    } else if (StartsWith(arg, "--play-again=", v)) {
      opt.playAgain = std::atoi(v.c_str());
    } else if (StartsWith(arg, "--select=", v)) {
      opt.select = std::atoi(v.c_str());
    } else if (StartsWith(arg, "--keys=", v)) {
      std::stringstream ss(v);
      std::string token;
      while (std::getline(ss, token, ',')) opt.keys.push_back(token);
    } else {
      std::fprintf(stderr, "Unknown option '%s'\n", arg.c_str());
      PrintUsage();
      return false;
    }
  }
  return true;
}

bool InjectKey(app::InputMapper& mapper, const std::string& key) {
  if (key == "up") mapper.Inject(app::NavAction::Up);
  else if (key == "down") mapper.Inject(app::NavAction::Down);
  else if (key == "left") mapper.Inject(app::NavAction::Left);
  else if (key == "right") mapper.Inject(app::NavAction::Right);
  else if (key == "accept") mapper.Inject(app::NavAction::Accept);
  else if (key == "back") mapper.Inject(app::NavAction::Cancel);
  else if (key == "prev-tab") mapper.Inject(app::NavAction::PrevTab);
  else if (key == "next-tab") mapper.Inject(app::NavAction::NextTab);
  else if (key == "pick-up") mapper.Inject(app::NavAction::PickUp);
  else if (key.starts_with("join") || key.starts_with("guest")) {
    // Start on a second controller, "join2" and "join3" on others; "guest-left", "guest2-left" and so on press on them.
    size_t at = key.starts_with("join") ? 4 : 5;
    const u32 guest = at < key.size() && key[at] >= '1' && key[at] <= '3' ? static_cast<u32>(key[at++] - '1') : 0;
    const std::string rest = key.substr(at);
    if (key.starts_with("join") && rest.empty()) mapper.InjectJoin(guest);
    else if (rest == "-left") mapper.InjectGuest(app::NavAction::Left, guest);
    else if (rest == "-right") mapper.InjectGuest(app::NavAction::Right, guest);
    else if (rest == "-up") mapper.InjectGuest(app::NavAction::Up, guest);
    else if (rest == "-down") mapper.InjectGuest(app::NavAction::Down, guest);
    else if (rest == "-accept") mapper.InjectGuest(app::NavAction::Accept, guest);
    else if (rest == "-back") mapper.InjectGuest(app::NavAction::Cancel, guest);
    else if (rest == "-character") mapper.InjectGuest(app::NavAction::PickUp, guest);
    else if (rest == "-outfit") mapper.InjectGuest(app::NavAction::Extra, guest);
    else return false;
  }
  else if (key.starts_with("type@")) mapper.InjectText(key.substr(5));
  else if (key == "enter") mapper.InjectKey(platform::Key::Enter);
  else if (key == "chat") mapper.Inject(app::NavAction::PickUp), mapper.InjectKey(platform::Key::M);  // as M does
  else if (key == "wheel-up") mapper.InjectWheel(1.0f);
  else if (key == "wheel-down") mapper.InjectWheel(-1.0f);
  else if (float x = 0, y = 0; std::sscanf(key.c_str(), "mouse-down@%f@%f", &x, &y) == 2) mapper.InjectMouse({x, y}, true);
  else if (std::sscanf(key.c_str(), "mouse-up@%f@%f", &x, &y) == 2) mapper.InjectMouse({x, y}, false);
  else return false;
  return true;
}

// The frame-rate counter (F3, for testing): frames a second, measured over half-second spans, drawn in the
// picture's top-left corner over whatever is there. Not localised: it is a developer readout, like the log.
struct FpsCounter {
  bool shown = false;
  double spanStart = 0.0;
  int spanFrames = 0;
  float rate = 0.0f;

  void CountFrame(double now) {
    if (spanStart == 0.0) spanStart = now;
    ++spanFrames;
    if (now - spanStart >= 0.5) {
      rate = static_cast<float>(spanFrames / (now - spanStart));
      spanStart = now;
      spanFrames = 0;
    }
  }

  void Draw(render::Canvas& canvas, render::FontId font, float scale) const {
    if (!shown || font == render::kInvalidFont) return;
    const std::string text = std::format("{:.0f} FPS", rate);
    const float px = 28.0f * scale;
    const float pad = 8.0f * scale;
    const float w = canvas.MeasureText(font, px, text);
    canvas.FillRect(Rect(pad, pad, w + pad * 2.0f, px + pad), Color(0.0f, 0.0f, 0.0f, 0.6f), 4.0f * scale);
    canvas.DrawTextBaseline(font, px, Vec2(pad * 2.0f, pad + px * 0.85f), Color(0.6f, 1.0f, 0.6f, 1.0f), text);
  }
};

// --label: what the picture is of, bottom centre, for telling screenshots apart. Not localised, like the counter.
void DrawLabel(render::Canvas& canvas, render::FontId font, Vec2 size, const std::string& text) {
  if (font == render::kInvalidFont) return;
  const float s = ui::ScreenScale(size), px = 30.0f * s, pad = 10.0f * s;
  const float w = canvas.MeasureText(font, px, text), x = (size.x - w) * 0.5f, y = size.y - px - pad * 2.0f;
  canvas.FillRect(Rect(x - pad, y, w + pad * 2.0f, px + pad), Color(0.0f, 0.0f, 0.0f, 0.7f), 4.0f * s);
  canvas.DrawTextBaseline(font, px, Vec2(x, y + px * 0.97f), Color(1.0f, 0.85f, 0.3f, 1.0f), text);
}

// The build's version and commit, bottom right, small and dim: in the launcher unless Launcher > Show version is off, over a game with --label or the
// frame counter, so every screenshot says what built it. Not localised, like the label.
void DrawVersion(render::Canvas& canvas, render::FontId font, Vec2 size) {
  if (font == render::kInvalidFont) return;
  static const bool kept = platform::StartedByRecompLauncher();
  const std::string text = std::string("SSX Universe ") + kBuildVersion + (kept ? "  \xC2\xB7  RecompLauncher keeps it up to date" : "");
  const float s = ui::ScreenScale(size), px = 22.0f * s, pad = 8.0f * s;
  const float w = canvas.MeasureText(font, px, text), x = size.x - w - pad * 2.0f, y = size.y - px - pad * 2.0f;
  canvas.FillRect(Rect(x - pad, y, w + pad * 2.0f, px + pad), Color(0.0f, 0.0f, 0.0f, 0.5f), 4.0f * s);
  canvas.DrawTextBaseline(font, px, Vec2(x, y + px * 0.97f), Color(1.0f, 1.0f, 1.0f, 0.75f), text);
}

// Sleeps until `frameStart + 1/limit`. Sleeps coarsely, then yields for the last millisecond.
void LimitFrameRate(double frameStart, int limit) {
  if (limit <= 0) return;
  const double target = frameStart + 1.0 / static_cast<double>(limit);
  for (;;) {
    const double remaining = target - platform::NowSeconds();
    if (remaining <= 0.0) return;
    if (remaining > 0.002) {
      std::this_thread::sleep_for(std::chrono::duration<double>(remaining - 0.001));
    } else {
      std::this_thread::yield();
    }
  }
}

// How the launcher runs each game that can be played (until modules describe themselves through the host API).
struct GameModuleInfo {
  const char* gameId;
  const char* moduleName;  // the library in <app>/modules, without prefix or extension
};
constexpr GameModuleInfo kGameModules[] = {
    {"ssx3", games::ssx3::kModuleName},
    {"tricky", games::tricky::kModuleName},
    {"ssx", games::ssx::kModuleName},
};

// What each game brings to SSX Online: its courses and riders, and how it plays. They are chosen apart from each other, and
// no game stands for the others.
struct OnlineGame {
  const char* id;
  // One goes up with every change to its riding, the other with every change to its courses, that has earlier runs go another way
  // (online::RideVersions): those are then marked as of an old version, and shown from where their rider was. --online-check-ghost
  // says whether they do. A change to its riding alone leaves the runs of other games on its courses as they are.
  // The third is for changes to its riding that only show on other games' courses, the fourth for those that only show in
  // mirrored events.
  u32 riding, courses, abroad, mirrored;
  std::unique_ptr<online::Content> (*content)(std::string filesDir);
  std::unique_ptr<online::Style> (*style)(std::string filesDir);  // null for a game that can't be played yet
  // --online-check-ride: with the player's files, rider and what they wear, on a course.
  bool (*checkRide)(const std::string& filesDir, std::string_view characterId, std::string_view outfit, const online::Ground& ground, const online::CourseRoute& route,
                    const std::string& path);
};
constexpr const char* kOutfitScreen = "outfit_screen";  // among each game's look options in SSX Online

constexpr OnlineGame kOnlineGames[] = {
    {"ssx", 2, 2, 4, 1, online::ssx1::MakeOnlineContent, online::ssx1::MakeOnlineStyle, online::ssx1::CheckRide},
    {"tricky", 3, 2, 4, 1, online::tricky::MakeOnlineContent, online::tricky::MakeOnlineStyle, online::tricky::CheckRide},
    {"ssx3", 1, 1, 2, 0, online::ssx3::MakeOnlineContent, online::ssx3::MakeOnlineStyle,
     [](const std::string&, std::string_view, std::string_view, const online::Ground& ground, const online::CourseRoute&, const std::string& path) { return online::ssx3::CheckRide(ground, path); }},
};

// How runs of an event are ridden now, and what a leaderboard says of one that isn't.
online::RideVersions RidingOf(std::string_view gameId, std::string_view courseId, bool mirrored) {
  const auto of = [](std::string_view id, u32 OnlineGame::* number) {
    const auto at = std::find_if(std::begin(kOnlineGames), std::end(kOnlineGames), [&](const OnlineGame& g) { return id == g.id; });
    return at == std::end(kOnlineGames) ? 1u : (*at).*number;
  };
  const std::string_view home = online::ContentGame(courseId);
  return {of(gameId, &OnlineGame::riding) + (home == gameId ? 0u : of(gameId, &OnlineGame::abroad)) + (mirrored ? of(gameId, &OnlineGame::mirrored) : 0u), of(home, &OnlineGame::courses)};
}
std::string OtherVersion(online::RideVersions run, std::string_view gameId, std::string_view courseId, bool mirrored, std::string_view madeBy = {}) {
  const online::RideVersions now = RidingOf(gameId, courseId, mirrored);
  if (const std::string number = online::VersionNumber(madeBy); run != now && !number.empty()) return "Version " + number;
  return run == now ? "" : run.game > now.game || run.course > now.course ? "Newer version" : "Old version";
}

// The official server's screen filled with made-up parties, on the games' own maps (--server-preview).
launcher::ServerView PreviewServer(const std::vector<launcher::GameEventLists>& lists, bool signedIn) {
  constexpr const char* kHosts[] = {"PowderHound", "Nel", "RailRunner", "Kaz", "SnowOwl", "Backside", "Juno", "IceBreaker", "Tuck", "Summit", "Rook", "Moss"};
  launcher::ServerView server{.state = launcher::ServerView::State::Online, .preview = true, .hasParties = true};
  if (signedIn) server.account = {.state = launcher::ServerAccount::State::SignedIn, .name = "PreviewPlayer", .since = "December 2026"};
  int i = 0;
  for (const char* host : kHosts) {
    if (lists.empty()) break;
    const launcher::GameEventLists& maps = lists[static_cast<size_t>(i) % lists.size()];
    const launcher::GameEventLists& played = lists[static_cast<size_t>(i / 2) % lists.size()];
    std::vector<const launcher::LobbyMap*> there;
    for (const launcher::LobbyMap& m : maps.maps) {
      if (!m.contentId.empty()) there.push_back(&m);
    }
    if (there.empty()) continue;
    const launcher::LobbyMap& map = *there[static_cast<size_t>(i * 3 / 2) % there.size()];
    if (signedIn) server.account.runs.push_back({.courseId = i == 9 ? "other/course/x" : map.contentId, .gameId = played.gameId, .type = map.event, .place = 1 + i * i * 3, .of = 40 + i * 31, .time = 95.0 + i * 7.31, .points = 180000u + static_cast<u32>(i) * 41230u, .old = i == 4});
    server.parties.push_back({.id = host, .host = host, .gameId = played.gameId, .courseId = i == 9 ? "other/course/x" : map.contentId, .type = map.event,
                              .players = i == 5 ? 6 : 1 + i * 7 % 5, .most = 6, .raceOn = i % 4 == 3, .ping = 18 + i * 13});
    server.playersOnline += server.parties.back().players;
    ++i;
  }
  return server;
}

// Made-up mods for every game, to see the Workshop filled (--workshop-preview). Levels borrow the pictures of the game's own maps.
std::vector<launcher::WorkshopMod> PreviewMods(const launcher::LobbyContent& content) {
  using launcher::ModKind;
  struct Sample {
    const char *name, *author, *version, *about;
    ModKind kind;
    int files;
    bool on;
  };
  constexpr Sample kSamples[] = {
      {"Steadier Menus", "SnowOwl", "1.0.2", "Small fixes to the menus. Loads first so that other mods can change the same screens.", ModKind::Other, 3, true},
      {"Sharp Boards", "PowderHound", "2.1.0", "Every board redrawn at four times the size, with the scratches and stickers kept where they were.", ModKind::Texture, 48, true},
      {"Winter Jackets", "Juno", "1.3.0", "Six heavier jackets for the cold end of the mountain, in colours that fit the boards.", ModKind::Outfit, 24, true},
      {"Late Night Mix", "Backside", "1.0.0", "Ten slower songs for riding after dark. Adds to the playlist and replaces nothing.", ModKind::Music, 10, false},
      {"Moonlit Run", "Kaz", "0.9.1", "The first course at night, with lamps along the way down and a clear sky.", ModKind::Level, 61, true},
      {"Deeper Snow", "IceBreaker", "1.1.0", "Softer snow with more grain in it, near and far.", ModKind::Texture, 32, false},
      {"Retro Suits", "RailRunner", "2.0.0", "One-piece suits in loud colours, one for each rider.", ModKind::Outfit, 20, false},
      {"Crowd Noise", "Tuck", "1.0.0", "Louder crowds at the start gate and at the finish.", ModKind::Music, 4, true},
      {"Open Gates", "Summit", "0.4.0", "A shorter way down with the fences moved. Still being worked on.", ModKind::Level, 17, false},
      {"Clear Signs", "Moss", "1.2.0", "Signs along the course that can be read from further away.", ModKind::Texture, 12, true},
      {"Long Way Round", "Rook", "1.0.0", "Opens the closed path at the top of the course.", ModKind::Level, 9, true},
  };
  std::vector<launcher::WorkshopMod> mods;
  for (const launcher::LobbyGame& g : content.games) {
    size_t map = 0;
    for (const Sample& s : kSamples) {
      std::string icon, picture;
      if (s.kind == ModKind::Level && !g.maps.empty()) picture = g.maps[std::min(map++ * 3, g.maps.size() - 1)].image;
      if (s.kind == ModKind::Outfit && !g.characters.empty()) icon = g.characters.front().image;
      launcher::WorkshopMod m;
      m.id = g.id + "." + s.name, m.gameId = g.id;
      m.name = s.name, m.author = s.author, m.version = s.version, m.about = s.about, m.kind = s.kind;
      if (s.files > 20) m.tags = {"Preview", s.files > 40 ? "Large" : "Medium"};
      m.icon = icon, m.picture = picture, m.files = s.files, m.enabled = s.on;
      mods.push_back(std::move(m));
    }
  }
  return mods;
}

const OnlineGame* FindOnlineGame(std::string_view id) {
  for (const OnlineGame& g : kOnlineGames) {
    if (id == g.id) return &g;
  }
  return nullptr;
}

// Whose riding a test run has: --online-game's, else the rider's game, else the course's, else the first there is.
std::string GameToPlay(const Options& opt) {
  if (const OnlineGame* game = FindOnlineGame(opt.onlineGame); game && game->style) return game->id;
  for (const std::string& id : {opt.onlineRider, opt.onlineCourse}) {
    if (const OnlineGame* game = FindOnlineGame(online::ContentGame(id)); game && game->style) return game->id;
  }
  for (const OnlineGame& g : kOnlineGames) {
    if (g.style) return g.id;
  }
  return {};
}

const GameModuleInfo* FindGameModule(std::string_view gameId) {
  for (const GameModuleInfo& m : kGameModules) {
    if (gameId == m.gameId) return &m;
  }
  return nullptr;
}

// The command line for starting the launcher again: on its own menu, with no game and no scripted input carried over.
std::vector<std::string> ArgsToStartAgain(const Options& opt) {
  std::vector<std::string> args;
  for (const std::string& a : opt.args) {
    // With --log=, the new one would write over the log.
    if (a.rfind("--play=", 0) == 0 || a.rfind("--select=", 0) == 0 || a.rfind("--game-keys=", 0) == 0 || a.rfind("--keys=", 0) == 0 || a.rfind("--log=", 0) == 0) continue;
    args.push_back(a);
  }
  return args;
}

// An update of SSX Universe. What StartAfterUpdate found at this start, and whether the program is to be started again at the end.
install::UpdateStarted g_updated;
bool g_startAgain = false;

// Where updates come from and who signs them: what the build was made with (SSX_UPDATE_FROM and SSX_UPDATE_KEY,
// app/CMakeLists.txt), or what a test run says. None without either.
std::optional<app::Updater::Setup> UpdateSource(const Options& opt) {
  if (platform::StartedByRecompLauncher()) return std::nullopt;  // which brings them itself
  app::Updater::Setup setup{.from = {}, .keys = {}, .thisMachine = false, .channel = "test", .running = kVersionNumber, .program = platform::GetExecutablePath()};
  std::string keys;
#ifdef SSX_UPDATE_FROM
  setup.from = SSX_UPDATE_FROM, keys = SSX_UPDATE_KEY, setup.channel = SSX_UPDATE_CHANNEL;
#endif
#ifdef SSX_RELEASE_BUILD
  if (!opt.updateFrom.empty() || !opt.updateKey.empty()) log::Warn("This build takes no --update-from and no --update-key");
#else
  if (!opt.updateFrom.empty()) {
    setup.from = opt.updateFrom, setup.thisMachine = true, setup.channel = "test";
    std::vector<u8> bytes;
    if (!platform::ReadFile(opt.updateKey, bytes)) log::Error("--update-key: {} can't be read", opt.updateKey);
    keys.assign(bytes.begin(), bytes.end());
  }
#endif
  if (setup.from.empty()) return std::nullopt;
  if (!setup.from.ends_with('/')) setup.from += '/';
  std::replace(keys.begin(), keys.end(), ',', '\n');
  std::istringstream lines(keys);
  for (std::string line; std::getline(lines, line) && setup.keys.size() < 2;) {
    if (const auto key = install::ParseUpdateKey(line)) setup.keys.push_back(*key);
  }
  if (setup.keys.empty()) return log::Error("No updates: there is no key to check them with"), std::nullopt;
  return setup;
}

// The way out of a game that would not stop (host::GameSession::Stop): the launcher starts again in a new process, with
// the game's entry selected, and this one ends with the game (docs/adr/0005-decomp-integration.md).
[[noreturn]] void RestartLauncher(const Options& opt, launcher::LauncherApp& app, int entryIndex) {
  app.SaveIfChanged();
  std::vector<std::string> args = ArgsToStartAgain(opt);
  if (entryIndex >= 0) args.push_back(std::format("--select={}", entryIndex));
  log::Warn("Starting the launcher again");
  platform::StartProcess(platform::GetExecutablePath(), args);
  platform::TerminateProcessNow(0);
}

// Everything that is logged: for the console (the ` key), and in the file of --log or Settings > Launcher > Debug log. The last
// lines before a crash are what the file is for, so each goes out at once.
app::Console g_console;
platform::FileWriter g_logFile;
std::string g_logPath;  // empty: none is written

std::string LogsFolder() { return platform::JoinPath(platform::GetUserDataPath(), "Logs"); }

void WriteLogLine(const app::Console::Line& line) {
  const std::string text = std::format("{:9.3f} [{}] {}\n", line.seconds, log::LevelTag(line.level), line.text);
  g_logFile.Write(text.data(), text.size());
}

void KeepLogLine(log::Level level, std::string_view message) {
  const double now = app::Console::Seconds();
  g_console.Add(now, level, message);
  if (g_logPath.empty()) return;
  WriteLogLine({now, level, std::string(message)});
  g_logFile.Flush();
}

// "2027-01-01_14-30-00", the time here, as the log files are called.
std::string TimeForName() {
  const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
#if defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L  // Android's library has no time zones: UTC there
  try {
    return std::format("{:%Y-%m-%d_%H-%M-%S}", std::chrono::current_zone()->to_local(now));
  } catch (const std::exception&) {  // a system without time zones
  }
#endif
  return std::format("{:%Y-%m-%d_%H-%M-%S}", now);
}

// What the log of a crash needs, found out while all is well.
struct {
  std::string path;
  std::vector<std::string> about;  // the build and the machine
  bool box = false;
} g_crash;

// The program is going down: if no log file is written yet, what was logged so far is saved in one, and the crash after it.
std::string SaveLogOfCrash() {
  if (g_logPath.empty() && g_logFile.Open(g_crash.path)) {
    g_logPath = g_crash.path;
    for (const std::string& line : g_crash.about) WriteLogLine({0.0, log::Level::Info, line});
    for (const app::Console::Line& line : g_console.Lines()) {
      if (!line.here) WriteLogLine(line);
    }
    g_logFile.Flush();
  }
  return !g_crash.box ? std::string() : g_logPath.empty() ? "No log of it could be saved." : "What happened was saved in this log: " + g_logPath;
}

void WatchForCrashes(const Options& opt) {
  // A test run leaves nothing in the player's own folder.
  g_crash.path = platform::JoinPath(opt.savesPath.empty() ? LogsFolder() : platform::JoinPath(opt.savesPath, "Logs"), "crash_" + TimeForName() + ".log");
  g_crash.about = {std::format("SSX Universe {}, main built on {} {}", static_cast<const char*>(kBuildVersion), __DATE__, __TIME__)};
  for (std::string& line : platform::DescribeSystem()) g_crash.about.push_back(std::move(line));
  g_crash.box = !opt.background;
  platform::LogCrashes(SaveLogOfCrash);
}

// Can begin at any time: what was logged before is in it, too.
void StartLogFile(const Options& opt) {
  std::string path = opt.logPath;
  if (path.empty()) {
    path = platform::JoinPath(LogsFolder(), TimeForName() + ".log");
  }
  log::SetCopy(nullptr);  // nobody writes meanwhile
  if (!g_logFile.Open(path)) {
    log::SetCopy(KeepLogLine);
    log::Error("The log file {} can't be written", path);
    const std::string image = platform::GetAppImagePath();
    path = platform::JoinPath(image.empty() ? platform::GetBasePath() : image.substr(0, image.rfind('/')), "ssxuniverse.log");  // the user data folder may be what is wrong
    if (!opt.logPath.empty()) return;
    log::SetCopy(nullptr);
    if (!g_logFile.Open(path)) return log::SetCopy(KeepLogLine);
  }
  for (const app::Console::Line& line : g_console.Lines()) {
    if (!line.here) WriteLogLine(line);
  }
  g_logPath = path;
  log::SetCopy(KeepLogLine);
  log::Info("This log is kept in {}", path);
  // Which build: everything is in the one file.
  const std::string exe = platform::GetExecutablePath();
  if (platform::FileReader program; program.Open(exe)) log::Info("Program: {}, {} bytes, main built on {} {}", exe, program.Size(), __DATE__, __TIME__);
  std::string command;
  for (const std::string& arg : opt.args) command += " " + arg;
  log::Info("Started with{}", command);
  for (const std::string& line : platform::DescribeSystem()) log::Info("{}", line);
}

void StopLogFile(const Options& opt) {
  if (g_logPath.empty()) return;
  log::Info("The log ends here: Debug log was switched off");
  log::SetCopy(nullptr);
  g_logFile.Close();
  g_logPath.clear();
  log::SetCopy(KeepLogLine);
}

// Says why there is no launcher. Returns the program's exit code.
struct ServerPlace {
  std::string address;  // without a '/' at its end; empty: none
  bool here = false;    // on this machine, for testing
};
ServerPlace OfficialServer(const Options& opt) {
  ServerPlace out;
#ifdef SSX_SERVER
  out.address = SSX_SERVER;
#endif
#ifdef SSX_RELEASE_BUILD
  if (!opt.server.empty()) log::Warn("This build takes no --server");
#else
  if (!opt.server.empty()) out = {opt.server, true};
#endif
  while (out.address.ends_with('/')) out.address.pop_back();
  return out;
}

int CantStart(const Options& opt, const std::string& why) {
  log::Error("SSX Universe can't start: {}", why);
  if (!opt.background) {
    platform::ShowErrorBox("SSX Universe can't start", why + (!g_logPath.empty() ? "\n\nThe log says more: " + g_logPath : "\n\nStarting it with --log writes a log that says more."));
  }
  return 1;
}

std::vector<const install::GameImporter*> Importers() {
  return {&games::ssx::Importer(), &games::tricky::Importer(), &games::ssx3::Importer(), &games::ontour::Importer()};
}

std::string LibraryPath(const Options& opt) { return opt.libraryPath.empty() ? platform::JoinPath(platform::GetLocalDataPath(), "Library") : opt.libraryPath; }

int Run(Options opt) {
  if (const std::string portable = platform::PortableDataPath(); !portable.empty()) {
    log::Info("{}: settings, saves and games are kept in {}", platform::RecompLauncherDataPath().empty() ? "Portable" : "From RecompLauncher", portable);
  }

  // --- Settings ---
  std::string settingsPath = opt.settingsFile;
  if (settingsPath.empty()) {
    const std::string dataDir = platform::GetUserDataPath();
    if (!dataDir.empty()) settingsPath = platform::JoinPath(dataDir, "settings.cfg");
  }
  launcher::Settings settings;
  if (!settingsPath.empty() && launcher::LoadSettingsFile(settingsPath, settings)) {
    log::Info("Settings loaded from {}", settingsPath);
  }
  if (settings.debugLog && !opt.log) StartLogFile(opt);

  // --- Window ---
  log::Debug("Startup: opening the window");
  platform::WindowDesc windowDesc;
  windowDesc.title = kDevBuild ? "SSX Universe Dev" : "SSX Universe";
  windowDesc.width = opt.width > 0 ? opt.width : settings.display.width;
  windowDesc.height = opt.height > 0 ? opt.height : settings.display.height;
  windowDesc.hidden = opt.background;
  windowDesc.graphicsApi = platform::GraphicsApi::None;  // SDL_GPU sets the window up itself
  std::unique_ptr<platform::Window> window = platform::Window::Create(windowDesc);
  if (!window) return CantStart(opt, "The window can't be opened.");
  if (settings.display.mode != platform::WindowMode::Windowed && opt.width == 0 && !opt.background) {
    window->SetWindowMode(settings.display.mode, settings.display.width, settings.display.height);
  }

  int pixelW = 0, pixelH = 0;
  window->GetPixelSize(pixelW, pixelH);

  // --- Device ---
  rhi::DeviceDesc deviceDesc;
  deviceDesc.backend = opt.backend;
  deviceDesc.surface = window->GetSurfaceInfo();
  deviceDesc.width = static_cast<u32>(pixelW);
  deviceDesc.height = static_cast<u32>(pixelH);
  deviceDesc.enableValidation = opt.validation;
  deviceDesc.vsync = settings.graphics.vsync && settings.graphics.frameLimit != launcher::kUnlimitedFrameRate;
  deviceDesc.offscreen = opt.background;
  deviceDesc.gpuDriver = opt.gpuDriver.empty() ? settings.graphics.gpuDriver : opt.gpuDriver;
  // SDL would take Direct3D 12 first, which Wine only has on top of Vulkan, and not always all of it.
  if (deviceDesc.gpuDriver.empty() && platform::UnderWine()) deviceDesc.gpuDriver = "vulkan";
  std::unique_ptr<rhi::Device> device = rhi::CreateDevice(deviceDesc);
  if (!device && !deviceDesc.gpuDriver.empty()) {
    // The chosen Graphics API is not available on this machine: let SDL pick one.
    log::Warn("Graphics API '{}' is not available; trying the automatic choice", deviceDesc.gpuDriver);
    deviceDesc.gpuDriver.clear();
    device = rhi::CreateDevice(deviceDesc);
  }
  // It found none that will do: ask each by name, so that the log says what is wrong with it.
  if (!device && opt.backend == rhi::Backend::SdlGpu) {
    for (const std::string& driver : rhi::AvailableGpuDrivers()) {
      deviceDesc.gpuDriver = driver;
      if ((device = rhi::CreateDevice(deviceDesc))) break;
    }
  }
  if (!device) return CantStart(opt, "This computer's graphics card can't be used. It needs Vulkan or Direct3D 12 (with Shader Model 6): updating its driver may help.");
  device->SetAnisotropy(static_cast<u32>(settings.graphics.anisotropy));
  log::Info("Backend: {} on {}", rhi::BackendName(device->GetBackend()), device->GetAdapterName());

  const std::string base = platform::GetBasePath();

  log::Debug("Startup: fonts and shaders");
  // Declared in dependency order so they are destroyed in reverse: launcher, canvas, fonts, device, window.
  render::FontAtlas fonts(*device);
  ui::Theme theme;
  const auto addFont = [&](const char* name, const unsigned char* data, unsigned size) {
    return fonts.AddFont(name, std::vector<u8>(data, data + size));
  };
  theme.fontRegular = addFont("BarlowCondensed-Regular", kFontRegular, kFontRegularSize);
  theme.fontSemiBold = addFont("BarlowCondensed-SemiBold", kFontSemiBold, kFontSemiBoldSize);
  theme.fontBold = addFont("BarlowCondensed-Bold", kFontBold, kFontBoldSize);

  render::Canvas canvas(*device, fonts);
  // Settings > Controls > Button prompts, for the launcher's menus and for SSX Online's races.
  render::ButtonImages guestButtons(*device, {kFontBold, kFontBoldSize});
  render::ButtonImages menuButtons(*device, {kFontBold, kFontBoldSize}), outfitButtons(*device, {kFontBold, kFontBoldSize}), raceButtons(*device, {kFontBold, kFontBoldSize}),
      padButtons(*device, {kFontBold, kFontBoldSize});
  if (!canvas.Init()) return CantStart(opt, "The graphics card doesn't take the launcher's shaders.");

  launcher::SettingsEnvironment env;
  if (device->GetBackend() == rhi::Backend::SdlGpu) {
    env.renderer = std::format("{}  \xC2\xB7  {}", launcher::GpuDriverLabel(device->GetDriverName()), device->GetAdapterName());
    env.gpuDrivers = rhi::AvailableGpuDrivers();
  } else {
    env.renderer = device->GetAdapterName();
  }
  env.displayModes = window->GetDisplayModes();
  window->GetDesktopSize(env.desktopWidth, env.desktopHeight);
  env.touchScreen = platform::HasTouchScreen();
  // F12's pictures and those of photo mode; with the saves in a test run.
  const std::string picturesFolder = platform::JoinPath(opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath, "Pictures");
  if (platform::CanOpenFolders()) env.picturesFolder = picturesFolder, env.logsFolder = LogsFolder();
  env.discord = kDiscordClient[0] != 0 && platform::HasLocalPipes();

  log::Debug("Startup: the game library");
  // Game library and installs. Each hosted game contributes its importer.
  const std::string libraryPath = LibraryPath(opt);
  launcher::InstallController installer(libraryPath, Importers());
  installer.Start(opt.watchDiscs);
  if (const bool texts = !opt.exportText.empty(); texts || !opt.exportTextures.empty()) {
    int count = 0;
    const std::string& to = texts ? opt.exportText : opt.exportTextures;
    for (const char* game : {"ssx", "tricky", "ssx3", "ontour"}) {
      const install::Manifest* const installed = installer.InstalledVersion(game);
      if (!installed) continue;
      const std::string files = install::InstallPaths::For(installer.LibraryRoot(), game, installed->versionId).root + "/files", its = platform::JoinPath(to, game);
      count += texts ? app::ExportTexts(files, its) : app::ExportTextures(game, files, its);
    }
    log::Info("{} files written to {}", count, to);
    return count > 0 ? 0 : 1;
  }
  log::Debug("Startup: the launcher");

  launcher::LauncherApp app(launcher::CreateDefaultCatalog(), theme, settings, std::move(env),
                            opt.noSave ? std::string() : settingsPath, &installer);
  if (const std::string own = opt.stylesPath.empty() ? platform::JoinPath(platform::GetUserDataPath(), "Styles") : opt.stylesPath; !own.empty()) {
    if (!opt.noSave) platform::CreateDirectories(own);  // so that the player finds it
    app.SetOwnStylesDir(own);
  }
  std::map<std::string, std::vector<std::pair<std::string, std::string>>> keyInputs;  // by game: options that are keys, and the input each stands for
  std::vector<launcher::GameOptionList> gameOptionLists;  // what each game module offers on Settings > Games
  std::vector<launcher::GameOptionList> onlineLooks;      // and what each lets players choose about its look in SSX Online
  std::vector<launcher::GameOptionList> onlineControls;  // and what there is to do there, with the button and the key for it
  std::map<std::string, std::vector<std::string>> onlineRiders;  // by game: the content ids of whom a computer can ride as
  std::map<std::string, std::string> characterNames, characterPictures;  // by content id; the pictures in their game's art folder
  std::vector<launcher::LobbyMap> onlineMaps;                     // of every game
  // This player's best runs in SSX Online, with the saves (--saves keeps a test run's apart).
  const auto readGhost = [](const std::string& path) {
    std::optional<online::Ghost> ghost;
    std::vector<u8> file;
    std::string error = "it isn't there";
    if (online::Ghost read; platform::ReadFile(path, file) && online::ReadGhost(file, read, &error)) ghost = std::move(read), ghost->player = launcher::SanitizeUsername(ghost->player);
    else log::Error("{} can't be ridden: {}", path, error);
    return ghost;
  };
  std::optional<online::Ghost> ghost, rival;  // --online-check-ghost, --online-ghost
  const bool raceBest = opt.onlineRival == "best";
  if (!opt.onlineRival.empty() && !raceBest && !(rival = readGhost(opt.onlineRival))) return 1;
  if (!opt.onlineGhost.empty()) {
    if (!(ghost = readGhost(opt.onlineGhost))) return 1;
    opt.onlineCourse = ghost->courseId, opt.onlineRider = ghost->characterId, opt.onlineGame = ghost->gameId, opt.onlineOutfit = ghost->outfit;
    opt.onlineChoices = ghost->rules.choices;
    opt.onlineEvent = app::TypeOf(ghost->rules.kind, ghost->rules.mirrored);
  }
  online::Records records("ssx3");  // the only game there was to play when runs didn't say
  const std::string onlineSaves = platform::JoinPath(opt.savesPath.empty() ? platform::JoinPath(platform::GetUserDataPath(), "Saves") : opt.savesPath, "online");
  const std::string ghostFolder = platform::JoinPath(onlineSaves, "ghosts");
  app::MadeCharacters madeCharacters(platform::JoinPath(onlineSaves, "characters"));
  records.Load(platform::JoinPath(onlineSaves, "records.txt"));
  app::Replays replays(platform::JoinPath(onlineSaves, "replays"));
  app::SharedGhosts sharedGhosts(platform::JoinPath(opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath, "Ghosts"));
  app::SharedGhosts serverGhosts(platform::JoinPath(onlineSaves, "server"));  // those that were raced lately, from the server's leaderboards
  serverGhosts.Refresh();
  launcher::LeaderboardRun fetching;  // the run whose ghost comes from there next
  u32 recordsShown = ~u32{0};
  std::map<std::string, std::string> madeBy;  // Ghost::madeBy of the files of old runs
  // Somebody else's custom character, or one that is gone, has no name here.
  static_assert(launcher::kMostOpponentsKept == static_cast<int>(online::kMostOpponentsKept));
  static_assert(std::string_view(launcher::kCustomCharacterIds).substr(0, launcher::kCustomCharacterIds.size() - 1) == online::kMadeGame);
  const auto nameOf = [&](const std::string& characterId) -> std::string {
    if (const auto name = characterNames.find(characterId); name != characterNames.end()) return name->second;
    return characterId.starts_with(launcher::kCustomCharacterIds) ? launcher::kCustomCharacter : characterId;
  };
  const auto sharedRun = [&](const app::SharedGhosts::Entry& e) {
    return launcher::LeaderboardRun{e.run.courseId, e.run.gameId, app::TypeOf(e.run.rules.kind, e.run.rules.mirrored), e.run.characterId, nameOf(e.run.characterId),
                                    e.run.time, e.run.points, e.run.when, e.path, true, e.player, OtherVersion(e.run.riding, e.run.gameId, e.run.courseId, e.run.rules.mirrored, e.run.madeBy)};
  };
  const auto showRecords = [&] {
    if (records.Changes() == recordsShown) return;
    recordsShown = records.Changes();
    std::vector<launcher::LeaderboardRun> runs;
    for (const online::BestRun& run : records.All()) {
      runs.push_back({run.courseId, run.gameId, app::TypeOf(run.kind, run.mirrored), run.characterId, nameOf(run.characterId), run.time, run.points, run.when});
      runs.back().record = online::GhostFileName(run);
      if (std::string file = platform::JoinPath(ghostFolder, runs.back().record); platform::PathExists(file)) runs.back().ghost = std::move(file);
      runs.back().version = OtherVersion(run.riding, run.gameId, run.courseId, run.mirrored);
      if (const std::string& file = runs.back().ghost; !runs.back().version.empty() && !file.empty()) {  // which, its ghost knows
        auto [at, isNew] = madeBy.try_emplace(file);
        if (platform::FileReader in; isNew && in.Open(file)) {
          std::vector<u8> start(static_cast<size_t>(std::min<u64>(in.Size(), online::kGhostStart)));
          if (in.ReadAt(0, start.data(), start.size())) at->second = online::GhostMadeBy(start);
        }
        runs.back().version = OtherVersion(run.riding, run.gameId, run.courseId, run.mirrored, at->second);
      }
    }
    for (const app::SharedGhosts::Entry& e : sharedGhosts.All()) runs.push_back(sharedRun(e));
    for (const app::SharedGhosts::Entry& e : serverGhosts.All()) runs.push_back(sharedRun(e));
    app.SetLeaderboards(std::move(runs));
  };
  // What each game module offers for events (until the host API carries this).
  {
    launcher::GameEventLists ssx3{"ssx3", {}, {}};
    for (const games::ssx3::EventCourse& course : games::ssx3::EventCourses()) {
      ssx3.maps.push_back({course.name, std::format("Peak {}  \xC2\xB7  {}",course.peak, games::ssx3::CourseTypeName(course.type)),
                            *course.code ? std::format("{}/{}.tga", install::kArtCoursesDir, course.code) : std::string(),
                            *course.code ? online::ssx3::OnlineCourseId(course.code)
                            : course.type == games::ssx3::CourseType::PeakRace || course.type == games::ssx3::CourseType::PeakJam ? online::ssx3::OnlinePeakCourseId(course.peak)
                                                                               : std::string(),
                            games::ssx3::ScoredByPoints(course.type) ? launcher::EventType::Slopestyle : launcher::EventType::Race});
    }
    ssx3.maps.push_back({"Big Mountain", "Every peak  \xC2\xB7  Freeride", {}, online::ssx3::OnlineMountainCourseId(), launcher::EventType::Race, true});
    for (const games::ssx3::EventCharacter& character : games::ssx3::EventCharacters()) {
      ssx3.characters.push_back(
          {character.name, *character.artKey ? std::format("{}/{}.tga", install::kArtCharactersDir, character.artKey) : std::string(),
           *character.artKey ? online::ssx3::OnlineRiderId(character.artKey) : std::string(), false, character.id >= games::ssx3::kOwnRiders});
    }
    launcher::GameEventLists tricky{"tricky", {}, {}};
    for (const games::tricky::EventCourse& course : games::tricky::EventCourses()) {
      tricky.maps.push_back({course.name, {}, std::format("{}/{}.tga", install::kArtCoursesDir, course.code), online::tricky::OnlineCourseId(course.code),
                             course.showoffOnly ? launcher::EventType::Slopestyle : launcher::EventType::Race});
    }
    for (const games::tricky::EventCharacter& character : games::tricky::EventCharacters()) {
      tricky.characters.push_back({character.name, std::format("{}/{}.tga", install::kArtCharactersDir, character.artKey), online::tricky::OnlineRiderId(character.artKey), character.cheat, character.cheat});
    }
    launcher::GameEventLists ssx{"ssx", {}, {}};
    for (const games::ssx::EventCourse& course : games::ssx::EventCourses()) {
      ssx.maps.push_back({course.name, {}, std::format("{}/{}.tga", install::kArtCoursesDir, course.code), online::ssx1::OnlineCourseId(course.code), course.showoffOnly ? launcher::EventType::Slopestyle : launcher::EventType::Race});
    }
    for (const games::ssx::EventCharacter& character : games::ssx::EventCharacters()) {
      ssx.characters.push_back({character.name, std::format("{}/{}.tga", install::kArtCharactersDir, character.artKey), online::ssx1::OnlineRiderId(character.artKey), false, character.id >= games::ssx::kOwnRiders});
    }
    std::vector<launcher::GameEventLists> eventLists;
    eventLists.push_back(std::move(ssx));
    eventLists.push_back(std::move(tricky));
    eventLists.push_back(std::move(ssx3));
    for (const launcher::GameEventLists& lists : eventLists) {
      for (const launcher::LobbyCharacter& c : lists.characters) {
        if (c.cheat && !c.contentId.empty()) characterNames[c.contentId] = c.name;
        else if (!c.contentId.empty()) onlineRiders[lists.gameId].push_back(c.contentId), characterNames[c.contentId] = c.name;
      }
    }
    for (const launcher::GameEventLists& lists : eventLists) {
      for (const launcher::LobbyMap& m : lists.maps) if (!m.contentId.empty()) onlineMaps.push_back(m);
      for (const launcher::LobbyCharacter& c : lists.characters) if (!c.contentId.empty()) characterPictures[c.contentId] = c.image;
    }
    for (launcher::GameEventLists& lists : eventLists) {
      const OnlineGame* game = FindOnlineGame(lists.gameId);
      const bool plays = game && game->style;
      lists.listedOnly = !plays;
      for (const online::BoardType& b : game ? game->content({})->BoardTypes() : std::vector<online::BoardType>{}) lists.boards.push_back({b.name, b.id});
      for (online::EventOption& o : plays ? game->style({})->Options() : std::vector<online::EventOption>{}) {
        launcher::LobbyOption& option = lists.options.emplace_back(launcher::LobbyOption{o.key, o.name, {}, o.standard, o.forOpponents, o.modifier});
        for (online::EventOption::Choice& c : o.choices) option.choices.push_back({std::move(c.id), std::move(c.name), std::move(c.about)});
      }
      for (const online::EventOption& o : plays ? online::EveryGamesOptions() : std::vector<online::EventOption>{}) {
        launcher::LobbyOption& option = lists.options.emplace_back(launcher::LobbyOption{.key = o.key, .name = o.name, .choices = {}, .standard = o.standard});
        option.everyGame = true, option.notInKnockdown = o.key == online::kCollisions;
        for (const online::EventOption::Choice& c : o.choices) option.choices.push_back({c.id, c.name, c.about});
      }
    }
    if (opt.serverPreview) app.SetServer(PreviewServer(eventLists, opt.serverSignedIn));
    app.SetEventLists(std::move(eventLists));
    app::MoveSavesToSharedCards(opt.savesPath.empty() ? platform::JoinPath(platform::GetUserDataPath(), "Saves") : opt.savesPath);
    app.SetSaveSource([savesRoot = opt.savesPath.empty() ? platform::JoinPath(platform::GetUserDataPath(), "Saves") : opt.savesPath] {
      return app::GatherMemoryCards(savesRoot);
    });
    if (opt.memoryCards) app.OpenMemoryCards();
    showRecords();

    const auto addGameOptions = [&](const char* gameId, const auto& options) {
      launcher::GameOptionList list{gameId, {}};
      for (const auto& o : options) {
        launcher::GameOption option{o.key, o.label, o.defaultValue, {}, o.defaultChoice, o.category, *o.input != '\0', o.controls || *o.input != '\0', o.about, platform::PadInputFromId(o.input), o.layoutOf, {}, o.least, o.most};
        for (const auto& label : o.labels) option.labels.push_back({label.id, label.label});
        if (option.isKey) keyInputs[gameId].emplace_back(o.key, o.input);
        for (const auto& choice : o.choices) option.choices.push_back({choice.id, choice.label});
        list.options.push_back(std::move(option));
      }
      gameOptionLists.push_back(std::move(list));
    };
    addGameOptions("ssx", games::ssx::Options());
    addGameOptions("ssx3", games::ssx3::Options());
    addGameOptions("tricky", games::tricky::Options());
    app.SetGameOptions(gameOptionLists);
    for (const OnlineGame& game : kOnlineGames) {
      if (!game.style) continue;
      launcher::GameOptionList& list = onlineLooks.emplace_back(launcher::GameOptionList{game.id, {}});
      launcher::GameOptionList& does = onlineControls.emplace_back(launcher::GameOptionList{game.id, {}});
      // They go by the game's own until the player wants others.
      const auto own = std::find_if(gameOptionLists.begin(), gameOptionLists.end(), [&](const launcher::GameOptionList& l) { return l.gameId == game.id; });
      if (own != gameOptionLists.end()) launcher::FollowGameControls(does, *own);
      for (online::Control& c : game.style({})->Controls()) {
        launcher::GameOption& option = does.options.emplace_back();
        option.key = "key_online_" + c.key, option.label = std::move(c.name), option.defaultChoice = platform::KeyId(c.standard), option.plays = c.plays;
        option.isKey = option.controls = true;
        for (auto& [layout, name] : c.under) option.labels.push_back({layout, std::move(name)});
      }
      for (online::LookOption& o : game.style({})->LookOptions()) {
        launcher::GameOption& option = list.options.emplace_back();
        option.key = std::move(o.key), option.label = std::move(o.name), option.about = std::move(o.about), option.defaultValue = o.standard;
        for (online::LookOption::Choice& c : o.choices) option.choices.push_back({std::move(c.id), std::move(c.name)});
        option.defaultChoice = std::move(o.standardChoice);
      }
      // This is of the app's screens, and the same for every game.
      launcher::GameOption& outfits = list.options.emplace_back();
      outfits.key = kOutfitScreen, outfits.label = "Outfit screen", outfits.defaultChoice = "original";
      outfits.about = "Where its riders are dressed, whichever game is played. Original is its own screen for that; Generic is the launcher's plain one, the same for every game.";
      outfits.choices = {{"original", "Original"}, {"generic", "Generic"}};
    }
    app.SetOnlineLooks(onlineLooks);
    app.SetOnlineControls(onlineControls);
  }
  if (!opt.workshopPreview) {  // the mods of a test run are with its saves
    std::vector<std::string> games;
    for (const launcher::GameEntry& e : app.Main().Entries()) {
      if (e.kind == launcher::EntryKind::Game) games.push_back(e.id);
    }
    app.SetModLibrary(std::make_unique<launcher::ModLibrary>(platform::JoinPath(opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath, "Mods"), std::move(games),
        [](const std::string& path, const std::string& zip, std::string& error, const std::function<bool(float)>& say, const std::map<std::string, std::string>& installs) {
          const launcher::Conversion disc = app::ConvertExtraDisc(Importers(), path, zip, error, say, installs);
          return disc == launcher::Conversion::NotOne ? app::ConvertOtherMods(path, zip, error, say, installs) : disc;
        },
        [cache = platform::JoinPath(opt.savesPath.empty() ? platform::GetCachePath() : opt.savesPath, "Mod Cache")](const std::string& game, const std::string& files, const std::string& pack, const std::atomic<bool>& stop) { return app::PlacesOf(cache, game, files, pack, stop); }));
    const ServerPlace listed = OfficialServer(opt);  // which gathers the lists of all sources of mods (ADR 0004)
    app.SetModDownloads(std::make_unique<launcher::ModDownloads>(launcher::ModDownloads::Setup{.list = listed.address.empty() ? std::string() : listed.address + "/v1/site/mods", .thisMachine = listed.here,
        .folder = platform::JoinPath(platform::JoinPath(opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath, "Mods"), ".downloads"), .importers = app::ModImporters()}));
  }
  if (!opt.installPath.empty() && !app::SharedGhosts::IsGhost(opt.installPath)) app.OnFileDropped(opt.installPath);
  app.Main().SetShowUnstarted(opt.allGames);
  if (opt.select >= 0) {
    app.Main().Select(opt.select);
  } else if (app.GetSettings().launcherStyle == launcher::kLastGameStyle) {
    // The look starts as the last game's, so the list does as well: the one it is on shows its own.
    const auto& entries = app.Main().Entries();
    for (size_t i = 0; i < entries.size(); ++i) {
      if (entries[i].id == app.GetSettings().lastGame) app.Main().Select(static_cast<int>(i));
    }
  }
  if (opt.settingsPage) app.OpenSettings(*opt.settingsPage);
  if (opt.openOnline || opt.leaderboards || opt.serverPreview) app.OpenOnline();
  if (opt.leaderboards) app.OpenLeaderboards();
  const auto& chosenMods = app.GetSettings().mods;
  if (opt.play.empty() && std::any_of(chosenMods.begin(), chosenMods.end(), [](const auto& of) { return std::any_of(of.second.begin(), of.second.end(), [](const launcher::ModChoice& m) { return m.enabled; }); }))
    app.LookAtMods();  // so that neither a game nor SSX Online has to wait for it
  if (opt.workshop) {
    app.OpenWorkshop(static_cast<launcher::WorkshopPage>(opt.workshopPage));
    if (opt.workshopPreview) app.WorkshopUi().SetMods(PreviewMods(app.WorkshopUi().Content()));
  }
  if (opt.serverPreview) app.OpenOnlinePlay();
  if (opt.openSingleEvent) app.OpenSingleEvent();

  // A running game (ROADMAP Phase 7): the module on its own thread, its frames drawn by the player.
  std::unique_ptr<host::GfxPlayer> gamePlayer;
  std::unique_ptr<host::GameSession> game;
  app::PadTracker pads;
  app::TouchControls touch;  // a controller on the touch screen, for whoever has no other
  int gameEntry = -1;
  int gameFrames = 0;  // frames the game has handed over
  FpsCounter fps;
  // Display > Show FPS counter, which F3 also switches. --fps shows it for this run without touching the setting.
  bool forceFps = opt.showFps;
  fps.shown = forceFps || settings.graphics.showFps;
  // F3 again: all there is to say of a frame. That is for looking into something, so the settings don't keep it.
  app::FrameDebug frameDebug;
  bool debugShown = opt.showDebug;
  const auto toggleFps = [&] {
    const bool more = fps.shown && !debugShown, show = !fps.shown || more;
    if (more) frameDebug.Clear();
    debugShown = more;
    forceFps = false;
    app.SetShowFps(show);
    fps.shown = show;
  };
  g_console.AddCommand({"crash", "ends the program as a fault would, to see that the log of it is saved", [](const auto&) { *static_cast<volatile int*>(nullptr) = 1; }});
  g_console.AddCommand({"fps", "as F3: the frame rate, then all there is to say of a frame, then nothing", [&](const auto&) { toggleFps(); }});
  // Over the picture, with the counter; `lines` are what there is to say first.
  const auto drawFrameDebug = [&](Vec2 size, std::vector<std::string> lines) {
    if (!fps.shown || !debugShown) return;
    u32 w = 0, h = 0;
    device->GetBackbufferSize(w, h);
    const rhi::FrameStats& drawn = device->GetFrameStats();
    lines.push_back(std::format("Drawn: {} draws in {} passes, {:.0f} thousand vertices, {:.1f} MB sent", drawn.draws, drawn.passes, static_cast<double>(drawn.vertices) / 1000.0,
                                static_cast<double>(drawn.uploadedBytes) / 1048576.0));
    lines.push_back(std::format("Window: {} x {}, VSync {}", w, h, device->GetVSync() ? "on" : "off"));
    lines.push_back(std::format("{}, {}", device->GetAdapterName(), device->GetDriverName()));
    if (const unsigned long long used = platform::UsedMemory()) lines.push_back(std::format("Memory in use: {} MB", used >> 20));
    const float s = size.y / 1080.0f;
    frameDebug.Draw(canvas, theme.fontSemiBold, s, 54.0f * s, size.y, lines);
  };
  // F12: what is on the screen as a picture.
  app::PictureSaver pictures;
  bool pictureAsked = false;
  const auto picturePressed = [](const platform::Event& e) { return e.type == platform::EventType::KeyDown && e.key == platform::Key::F12 && !e.repeat; };
  const auto consoleScripted = [&](int scriptFrame) {
    for (const auto& [when, line] : opt.consoleFrames) {
      if (when == scriptFrame) line.empty() ? g_console.Toggle() : g_console.Run(line);
    }
  };
  const auto pictureScripted = [&](int scriptFrame) { return std::find(opt.pictureFrames.begin(), opt.pictureFrames.end(), scriptFrame) != opt.pictureFrames.end(); };
  // After the frame that was captured for one: the part of it that is the picture, and what it is of.
  const auto keepPictureOf = [&](const std::string& what, const Rect& area) {
    rhi::ImageData image;
    if (device->TakeCapturedFrame(image)) pictures.Save(picturesFolder, what, std::move(image), area);
    else app.Note("The picture couldn't be saved", what, platform::NowSeconds());
    pictureAsked = false;
  };
  const auto notePictures = [&] {
    while (const std::optional<std::string> name = pictures.TakeDone()) {
      app.Note(name->empty() ? "The picture couldn't be saved" : "Picture saved", name->empty() ? picturesFolder : *name, platform::NowSeconds());
    }
  };
  const auto unlimited = [&] { return app.GetSettings().graphics.frameLimit == launcher::kUnlimitedFrameRate; };
  // VSync would hold an unlimited game to the display's rate.
  const auto vsyncFor = [](const launcher::Settings& s) {
    return s.graphics.vsync && s.graphics.frameLimit != launcher::kUnlimitedFrameRate;
  };
  // Display > Frame rate in frames a second; Match display asks the window's display, which it can be moved off.
  const auto wantedRate = [&]() -> int {
    const int chosen = app.GetSettings().graphics.frameLimit;
    if (chosen > 0) return chosen;
    static double asked = -1.0;
    static int display = 60;
    if (const double now = platform::NowSeconds(); asked < 0.0 || now - asked > 1.0) {
      asked = now;
      const int rate = window->GetRefreshRate();
      display = rate > 0 ? rate : 60;
    }
    return display;
  };
  double limitBeat = 0.0;  // when the frame limit next lets a running game's frame through
  int rateFrames = 0;
  double rateWait = 0.0, rateAcquire = 0.0, ratePlay = 0.0, rateFinish = 0.0;  // seconds, for the log
  double rateStart = platform::NowSeconds();
  double rateLast = 0.0, rateLongest = 0.0;  // when the last picture came, and the longest wait for one: a stutter shows here
  // A game's options as saved (or their defaults), with the command line's --game-option values over them.
  const auto gameOptionsFor = [&](const std::string& gameId) {
    std::vector<std::pair<std::string, std::string>> options;
    for (const launcher::GameOptionList& list : gameOptionLists) {
      if (list.gameId != gameId) continue;
      for (const launcher::GameOption& o : list.options) {
        const std::string fallback = o.choices.empty() && !o.isKey && o.most == 0 ? (o.defaultValue ? "true" : "false") : o.defaultChoice;
        options.emplace_back(o.key, o.layoutOf ? launcher::GameLayout(app.GetSettings().gameOptions, list, o.layoutOf).own
                                               : launcher::GameOptionText(app.GetSettings().gameOptions, gameId, o.key, fallback));
      }
    }
    for (const auto& [key, value] : opt.gameOptions) {
      bool replaced = false;
      for (auto& [k, v] : options) {
        if (k == key) {
          v = value;
          replaced = true;
        }
      }
      if (!replaced) options.emplace_back(key, value);
    }
    return options;
  };
  render::KeyLabels keyLabels, shownKeyLabels;  // on the keyboard as it is, and as the game was last told
  render::ButtonSet shownButtons = render::ButtonSet::Original;
  static_assert(launcher::kButtonPrompts.size() == static_cast<size_t>(render::ButtonSet::Count) &&
                render::kPromptButtonCount == SSX_BUTTON_COUNT);
  app::PadPictures padPictures = app::PicturesOf({}), shownPadPictures = padPictures;  // the same for a controller whose buttons were moved
  // The keyboard and the controllers as the game in `options` has them.
  const auto setGameKeys = [&](const std::string& gameId, const std::vector<std::pair<std::string, std::string>>& options) {
    std::vector<std::pair<platform::Key, std::string>> keys;
    for (const auto& [option, inputName] : keyInputs[gameId]) {
      for (const auto& [key, value] : options) {
        if (key == option) keys.emplace_back(platform::KeyFromId(value), inputName);
      }
    }
    keyLabels = app::LabelKeys(keys);
    pads.SetKeys(std::move(keys));
    for (const int player : {1, 2}) {
      std::vector<std::pair<platform::PadInput, platform::PadInput>> played;
      for (const launcher::GameOptionList& list : gameOptionLists) {
        if (list.gameId != gameId) continue;
        for (const launcher::GameOption& o : list.options) {
          if (o.isKey) played.emplace_back(launcher::GamePadInput(app.GetSettings().gameOptions, list, o, player), o.plays);
        }
      }
      if (player == 1) padPictures = app::PicturesOf(played);  // the games show one set of buttons for everybody
      pads.SetPadBindings(player - 1, std::move(played));
    }
  };
  // Settings > Controls > Button prompts, for the game in `game`: told only when something about them changed.
  const auto setGameButtons = [&](bool started) {
    const auto set = static_cast<render::ButtonSet>(launcher::ButtonPromptIndex(app.GetSettings().controls.buttonPrompts));
    if (!started && set == shownButtons && keyLabels == shownKeyLabels && padPictures == shownPadPictures) return;
    shownButtons = set;
    shownKeyLabels = keyLabels;
    shownPadPictures = padPictures;
    if (set == render::ButtonSet::Original) {
      game->SetButtonPainter({});
      return;
    }
    game->SetButtonPainter([set, labels = keyLabels, moved = padPictures](int button, u32 width, u32 height, u8* rgba) {
      const auto which = set == render::ButtonSet::Keyboard ? static_cast<render::PromptButton>(button) : moved[static_cast<size_t>(button)];
      const Image image = render::DrawButtonPicture(set, which, width, height, {kFontBold, kFontBoldSize}, labels[static_cast<size_t>(button)]);
      if (image.rgba.empty()) return false;
      std::copy(image.rgba.begin(), image.rgba.end(), rgba);
      return true;
    });
  };
  // Where in the window a game's picture goes.
  const auto shownPicture = [&] {
    u32 w = 0, h = 0;
    device->GetBackbufferSize(w, h);
    return FitAspect(static_cast<float>(w), static_cast<float>(h), launcher::AspectRatioValue(app.GetSettings().display.aspectRatio));
  };
  // Settings > Graphics > Game resolution, which --render-scale goes over.
  // With Match display it follows the picture as it is shown, so the window's size and shape too.
  const auto renderScale = [&] {
    if (opt.renderScale > 0) return opt.renderScale;
    if (const int chosen = app.GetSettings().graphics.renderScale; chosen > 0) return chosen;
    const Rect shown = shownPicture();
    return gamePlayer ? gamePlayer->ScaleToFill(shown.w, shown.h) : 1;
  };
  int shownScale = 0;
  const auto setRenderScale = [&] {
    const int scale = renderScale();
    if (gamePlayer) gamePlayer->SetRenderScale(scale);
    if (game) game->SetRenderScale(scale);
    if (std::exchange(shownScale, scale) != scale && game) log::Debug("Game resolution: {} times its own", scale);
  };
  // Settings > Audio: the master volume, silent in the background if the player wants that.
  const auto masterVolume = [&]() -> float {
    const launcher::AudioSettings& a = app.GetSettings().audio;
    return opt.mute || (a.muteInBackground && !window->HasFocus()) ? 0.0f : static_cast<float>(a.master) / 100.0f;
  };
  std::unique_ptr<app::OnlineView> onlineView;
  app::PartyLink partyLink(opt.background);  // the online party, which onlineView may be a race of
  if (opt.onlineNet) partyLink.SetTrouble(*opt.onlineNet);
  std::optional<online::Party::Who> startAsked;  // of this player's party, until what is played is settled
  int loadingFrames = 0;
  u32 watchRound = 0;                        // the one this player looks on at
  u32 partyRound = 0;                        // the last of its races that was taken up here
  bool lobbyTurned = false;                      // as --lobby-camera says
  app::FrameTimes onlineTimes;
  app::SlowPictures slowPictures;
  struct {
    double last = 0.0, card = 0.0, limit = 0.0;  // when the launcher's last picture was begun, and how long that waited; seconds
  } menuPicture;
  // The controller of who rides in SSX Online. Said again now and then, as one only shakes for as long as it was told to.
  struct Shaking {
    online::Riders::Motors now;
    double said = 0.0;
  };
  std::map<u32, Shaking> shaking;  // by controller
  // As the race wants them now; one that isn't named, or 0, is still.
  const auto shake = [&](const std::vector<std::pair<u32, online::Riders::Motors>>& wanted) {
    const double now = platform::NowSeconds();
    std::erase_if(shaking, [&](const auto& s) {
      const bool gone = std::none_of(wanted.begin(), wanted.end(), [&](const auto& w) { return w.first == s.first; });
      if (gone) window->SetRumble(s.first, 0.0f, 0.0f, 0.0);
      return gone;
    });
    for (const auto& [pad, motors] : wanted) {
      if (!pad) continue;
      Shaking& s = shaking[pad];
      const bool still = motors == online::Riders::Motors{};
      if (motors == s.now && (still || now - s.said < 0.5)) continue;
      if (motors != s.now) log::Detail("SSX Online: controller {} shakes at {:.2f}, {:.2f}", pad, motors.low, motors.high);
      s = {motors, now};
      window->SetRumble(pad, motors.low, motors.high, still ? 0.0 : 1.0);
    }
  };
  std::unique_ptr<app::LobbyRoom> lobbyRoom;    // while an online party's lobby is
  app::LauncherSound sound;
  const auto updateSound = [&](ui::Cue cue) {
    if (opt.mute) return;
    const launcher::AudioSettings& a = app.GetSettings().audio;
    const float master = masterVolume();
    const float music = master * static_cast<float>(a.music) / 100.0f, effects = master * static_cast<float>(a.effects) / 100.0f;
    sound.Update({app.StyleDir(), app.Styles(), !game && !onlineView && !a.muteLauncherMusic, music, effects, app.TakeVoteHeard()}, cue);
    if (lobbyRoom) lobbyRoom->SetVolume(a.muteLobby ? 0.0f : effects);
    if (onlineView) onlineView->SetVolumes(music, effects, master * static_cast<float>(a.voice) / 100.0f);
  };
  std::string runningGameId;  // the game in `game`
  const auto setGameVolumes = [&] {
    const launcher::AudioSettings& a = app.GetSettings().audio;
    game->SetVolume(masterVolume());
    game->SetSoundVolumes(static_cast<float>(a.music) / 100.0f, static_cast<float>(a.effects) / 100.0f, static_cast<float>(a.voice) / 100.0f);
  };
  // Mods that are on are unpacked, and laid over the game's files in a list, before it starts: at once when they have been before.
  const std::string dataFolder = opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath;
  const std::string cacheFolder = platform::JoinPath(opt.savesPath.empty() ? platform::GetCachePath() : opt.savesPath, "Mod Cache");
  std::unique_ptr<app::ModsAhead> modsAhead;  // the game that is waiting for them
  int modsEntry = -1;
  const auto prepareMods = [&](const std::string& gameId) {
    const install::Manifest* installed = installer.InstalledVersion(gameId);
    const auto& chosen = app.GetSettings().mods;
    const auto mods = chosen.find(gameId);
    if (!installed || mods == chosen.end()) return std::unique_ptr<app::ModsAhead>();
    return std::make_unique<app::ModsAhead>(gameId, installed->versionId, mods->second, platform::JoinPath(platform::JoinPath(dataFolder, "Mods"), gameId),
                                            install::InstallPaths::For(installer.LibraryRoot(), gameId, installed->versionId).root + "/files", platform::JoinPath(cacheFolder, gameId), device->SupportsFormat(rhi::Format::BC7_Unorm));
  };
  const auto startGame = [&](const std::string& gameId, int entryIndex, const std::string& modList) -> bool {
    const GameModuleInfo* info = FindGameModule(gameId);
    if (!info) {
      log::Warn("{} cannot be played yet", gameId);
      return false;
    }
    const install::Manifest* installed = installer.InstalledVersion(gameId);
    if (!installed || installer.Working(gameId)) {
      log::Warn("{} is not installed, or is being installed", gameId);
      return false;
    }
    host::GameLaunch launch;
    launch.modulePath = platform::JoinPath(platform::JoinPath(base, "modules"), platform::DynamicLibraryFileName(info->moduleName));
    launch.installDir = install::InstallPaths::For(installer.LibraryRoot(), gameId, installed->versionId).root + "/";
    const std::string saves = opt.savesPath.empty() ? platform::JoinPath(platform::GetUserDataPath(), "Saves") : opt.savesPath;
    launch.saveDir = platform::JoinPath(saves, gameId) + "/";
    // Every game the launcher plays so far is a PS2 game: they share its cards, as on the console.
    launch.memoryCardDir = platform::JoinPath(saves, app::kPs2MemoryCards) + "/";
    platform::CreateDirectories(launch.memoryCardDir);
    launch.options = gameOptionsFor(gameId);
    launch.modList = modList;
    setGameKeys(gameId, launch.options);
    if (!gamePlayer) {
      gamePlayer = std::make_unique<host::GfxPlayer>(*device);
      if (!gamePlayer->Init()) {
        gamePlayer.reset();
        return false;
      }
    }
    game = std::make_unique<host::GameSession>(*gamePlayer);
    // Before its first frame, which would otherwise be 4:3 and get another resolution.
    if (const Rect shown = shownPicture(); shown.h > 0.0f) game->SetDisplayAspect(shown.w / shown.h);
    setRenderScale();
    game->SetFrameRate(wantedRate());
    game->SetFrameRateUnlimited(unlimited());
    setGameVolumes();
    setGameButtons(true);
    if (!game->Start(launch)) {
      game.reset();
      return false;
    }
    runningGameId = gameId;
    app.NoteGameLaunched(gameId);
    app.NoteModsUsed(gameId);
    window->SetTextInput(false);
    gameEntry = entryIndex;
    return true;
  };
  // For a test run, which waits for the mods.
  const auto startNow = [&](const std::string& gameId, int entryIndex) {
    const auto mods = prepareMods(gameId);
    if (mods) mods->Wait(1e9);
    if (mods && !mods->Error().empty()) log::Error("The mods can't be used: {}", mods->Error());
    return startGame(gameId, entryIndex, mods ? mods->List() : std::string());
  };
  if (!opt.play.empty()) {
    int index = -1;
    const auto& entries = app.Main().Entries();
    for (size_t i = 0; i < entries.size(); ++i) {
      if (entries[i].id == opt.play) index = static_cast<int>(i);
    }
    if (!startNow(opt.play, index)) return 1;
  }

  // What somebody wears in SSX Online, as chosen on the outfit screen.
  // A character the player made is told of in the same way: by how they are made.
  const auto outfitOf = [&](const std::string& characterId) -> std::string {
    if (const app::MadeCharacters::Made* made = madeCharacters.Find(characterId); made && opt.onlineOutfit.empty() && !ghost) return made->recipe;
    if (!opt.onlineOutfit.empty() || ghost) return opt.onlineOutfit;
    const auto& outfits = app.GetSettings().online.outfits;
    const auto found = outfits.find(characterId);
    return found == outfits.end() ? std::string() : found->second;
  };
  std::unique_ptr<app::OutfitRoom> outfitRoom;  // while that screen is open
  app::OutfitsAhead outfitsAhead;
  int outfitSeat = 0;  // whose they are, in the lobby
  app::OnlineOutfits onlineOutfits(platform::JoinPath(dataFolder, "Mods"), platform::JoinPath(cacheFolder, launcher::kOnlineMods));
  app::OnlinePictures onlinePictures(platform::JoinPath(dataFolder, "Mods"), platform::JoinPath(cacheFolder, "online-pictures"), device->SupportsFormat(rhi::Format::BC7_Unorm));
  // What texture packs show in it: looked at again whenever a game's content is made, which is before anything of it is read.
  const auto lookForPictures = [&] {
    std::vector<app::OnlinePictures::Install> installs;
    for (const OnlineGame& g : kOnlineGames) {
      if (const install::Manifest* installed = !installer.Working(g.id) ? installer.InstalledVersion(g.id) : nullptr) installs.push_back({g.id, install::InstallPaths::For(installer.LibraryRoot(), g.id, installed->versionId).files});
    }
    const auto mods = app.GetSettings().mods.find(launcher::kOnlineMods);
    onlinePictures.Look(mods == app.GetSettings().mods.end() ? std::vector<launcher::ModChoice>{} : mods->second, installs);
  };
  // A game's content, with the outfits and boards that mods have for it.
  const auto ownOutfits = [&](const std::string& gameId) {
    const auto mods = app.GetSettings().mods.find(launcher::kOnlineMods);
    return mods == app.GetSettings().mods.end() ? std::vector<online::ModOutfit>{} : onlineOutfits.Of(gameId, mods->second);
  };
  const auto ownBoards = [&](const std::string& gameId) {
    const auto mods = app.GetSettings().mods.find(launcher::kOnlineMods);
    return mods == app.GetSettings().mods.end() ? std::vector<online::ModBoard>{} : onlineOutfits.Boards(gameId, mods->second);
  };
  // The boards of every game that is here, with those of mods. `sent`: and what others in the party sent.
  const auto boardGames = [&](const app::OutfitSharing* sent) {
    std::vector<online::BoardGame> boards;
    for (const OnlineGame& g : kOnlineGames) {
      const install::Manifest* installed = !installer.Working(g.id) ? installer.InstalledVersion(g.id) : nullptr;
      const auto& entries = app.Main().Entries();
      const auto entry = std::find_if(entries.begin(), entries.end(), [&](const launcher::GameEntry& e) { return e.id == g.id; });
      if (!installed) continue;
      std::unique_ptr<online::Content> its = g.content(install::InstallPaths::For(installer.LibraryRoot(), g.id, installed->versionId).files);
      if (!its) continue;
      std::vector<online::ModBoard> mods = ownBoards(g.id);
      if (sent) {
        for (online::ModBoard& b : sent->Boards(g.id)) mods.push_back(std::move(b));
      }
      its->SetModBoards(std::move(mods));
      boards.push_back({entry == entries.end() ? g.id : entry->name, std::move(its)});
    }
    return boards;
  };
  const auto makeContent = [&](const OnlineGame& of, const std::string& files) {
    lookForPictures();
    std::unique_ptr<online::Content> content = of.content(files);
    if (!content) return content;
    content->SetModOutfits(ownOutfits(of.id));
    content->SetModBoards(ownBoards(of.id));
    content->SetBoardGames(boardGames(nullptr));
    return content;
  };
  const auto contentOf = [&](const std::string& gameId) -> std::unique_ptr<online::Content> {
    const app::MenuStep step("opening a game for SSX Online");
    if (gameId == online::kMadeGame) {  // of every game that is here, with what mods have for it
      std::vector<online::BoardGame> games;
      for (const OnlineGame& g : kOnlineGames) {
        const install::Manifest* installed = !installer.Working(g.id) ? installer.InstalledVersion(g.id) : nullptr;
        if (installed) games.push_back({g.id, makeContent(g, install::InstallPaths::For(installer.LibraryRoot(), g.id, installed->versionId).files)});
      }
      return online::MakeMadeContent(std::move(games));
    }
    const OnlineGame* game = FindOnlineGame(gameId);
    const install::Manifest* installed = game && !installer.Working(game->id) ? installer.InstalledVersion(game->id) : nullptr;
    return installed ? makeContent(*game, install::InstallPaths::For(installer.LibraryRoot(), game->id, installed->versionId).files) : nullptr;
  };
  // Also what others in the party wear and sent, for where they are seen: never on the outfit screen, as those aren't this player's.
  app::OutfitSharing outfitSharing(contentOf, ownOutfits, ownBoards);
  std::optional<bool> sharesHere;  // what the player said for this party
  const auto addOthers = [&](std::unique_ptr<online::Content> content) {
    if (!content) return content;
    std::vector<online::ModOutfit> all = ownOutfits(content->GameId());
    for (online::ModOutfit& o : outfitSharing.Of(content->GameId())) all.push_back(std::move(o));
    content->SetModOutfits(std::move(all));
    std::vector<online::ModBoard> boards = ownBoards(content->GameId());
    for (online::ModBoard& b : outfitSharing.Boards(content->GameId())) boards.push_back(std::move(b));
    content->SetModBoards(std::move(boards));
    content->SetBoardGames(boardGames(&outfitSharing));
    return content;
  };
  const auto withOthers = [&](std::unique_ptr<online::Content> content) {
    if (!content || std::string_view(content->GameId()) != online::kMadeGame) return addOthers(std::move(content));
    std::vector<online::BoardGame> games;  // pieces of those that were made are of any game
    for (const OnlineGame& g : kOnlineGames) {
      if (std::unique_ptr<online::Content> its = addOthers(contentOf(g.id))) games.push_back({g.id, std::move(its)});
    }
    return online::MakeMadeContent(std::move(games));
  };
  // Whether a character is dressed on their own game's screen (Settings > Games > SSX Online).
  const auto ownOutfitScreen = [&](std::string_view characterId) {
    return launcher::GameOptionText(app.GetSettings().gameOptions, std::string(online::ContentGame(characterId)), launcher::SettingsScreen::OnlineLookKey(kOutfitScreen), "original") != "generic";
  };
  const auto openOutfits = [&](const std::string& characterId, int seat) {
    if (online::ContentGame(characterId) == online::kMadeGame) return app.OnNoOutfits("You made this one: change them in the Workshop, under Characters.");
    const std::string outfit = app.LobbyUi().GuestOutfit(seat, characterId).value_or(outfitOf(characterId));
    const OnlineGame* game = FindOnlineGame(std::string(online::ContentGame(characterId)));
    const install::Manifest* installed = game && !installer.Working(game->id) ? installer.InstalledVersion(game->id) : nullptr;
    if (!installed) return app.OnNoOutfits("Its game isn't installed, or is being installed right now.");
    std::unique_ptr<online::Content> content = makeContent(*game, install::InstallPaths::For(installer.LibraryRoot(), game->id, installed->versionId).files);
    std::string error;
    std::optional<app::OutfitParts> parts = outfitsAhead.Take(characterId, outfit);
    if (!parts) {
      parts.emplace();
      parts->wardrobe = content->OpenWardrobe(characterId, outfit, &error);
      if (!parts->wardrobe) return app.OnNoOutfits(error);
      parts->content = std::move(content), parts->characterId = characterId;
    }
    parts->name = app.LobbyUi().CharacterName(seat);
    outfitSeat = seat;
    outfitRoom = std::make_unique<app::OutfitRoom>(*device, std::move(*parts));
    outfitRoom->SetOwnScreen(ownOutfitScreen(characterId));
    outfitRoom->SetButtons(&outfitButtons);
    app.OpenOutfits(*outfitRoom, seat);
  };

  std::unique_ptr<app::OutfitStudio> studio;  // while that screen is open
  std::unique_ptr<app::BoardPictures> boardPictures;  // once the Board Studio is
  std::optional<online::Wardrobe::Shown> paintedShown;  // which there are to choose from, if it is for a character in the creator
  // What is painted, for who has pieces of clothing to choose from.
  const auto openClothes = [&] {
    app::OutfitParts parts{.content = contentOf(studio->GameId()), .wardrobe = {}, .characterId = studio->CharacterId(), .name = studio->Name(), .character = {}, .standing = {}, .room = {}, .withoutBoard = true};
    std::string error = "The game isn't installed, or is being installed right now.";
    if (parts.content) parts.wardrobe = parts.content->OpenClothes(parts.characterId, studio->Clothes(), &error);
    if (!parts.wardrobe) return app.OpenMessage("Choose a piece", {error});
    if (paintedShown) parts.wardrobe->ShowOnly(*paintedShown);
    outfitRoom = std::make_unique<app::OutfitRoom>(*device, std::move(parts));
    outfitRoom->SetOwnScreen(false);
    app.OpenClothes(*outfitRoom);
  };
  const std::string madeOutfits = platform::JoinPath(opt.savesPath.empty() ? platform::GetLocalDataPath() : opt.savesPath, "Made Outfits");
  int paintedPiece = -1;  // of the character in the creator that the studio is open for
  std::string paintedName;
  const auto openStudio = [&](const std::string& characterId, const std::string& name, const std::string& wears) {
    const std::string gameId(online::ContentGame(characterId));
    app::OutfitStudio::Setup setup{.content = contentOf(gameId), .characterId = characterId, .wears = wears, .name = name, .gameId = gameId, .gameName = {}, .author = app.GetSettings().online.username, .folder = {}, .madeIn = madeOutfits};
    for (const launcher::GameEntry& e : app.Main().Entries()) {
      if (e.id == gameId) setup.gameName = e.name;
    }
    if (!setup.content) return app.OnNoStudio("The game isn't installed, or is being installed right now.");
    const std::vector<online::BoardType> boards = setup.content->BoardTypes();
    setup.board = std::any_of(boards.begin(), boards.end(), [&](const online::BoardType& b) { return b.id == characterId; });
    if (!setup.board && !setup.content->CanPaint()) return app.OnNoStudio(std::format("Outfits can't be made for {} yet.", setup.gameName));
    setup.clothes = !setup.board && setup.content->OpenClothes(characterId, {}, nullptr) != nullptr;
    platform::RemovePath(madeOutfits);  // what was made last is with the mods
    const std::string folder = platform::JoinPath(platform::JoinPath(opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath, setup.board ? "Boards" : "Outfits"), gameId);
    setup.folder = platform::JoinPath(folder, characterId.substr(characterId.rfind('/') + 1));
    for (const launcher::WorkshopMod& m : app.FoundMods()) {
      if (setup.clothes && m.gameId == gameId && m.fault.empty() && m.onlyLooks && !m.folder && m.kind == launcher::ModKind::Outfit) setup.mods.push_back({m.id, m.name, platform::JoinPath(platform::JoinPath(platform::JoinPath(opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath, "Mods"), gameId), m.file), m.trueColours});
    }
    studio = std::make_unique<app::OutfitStudio>(*device, std::move(setup));
    app.OpenStudio(*studio);
    if (studio->HasClothes() && !studio->HasPiece()) openClothes();
  };

  std::unique_ptr<app::CharacterMaker> maker;  // while the Character Creator is open
  int dressedPiece = 0;                        // whose clothes are chosen there
  const auto openCreator = [&](const std::string& id) {
    app::CharacterMaker::Setup setup{.content = contentOf(online::kMadeGame), .id = id, .name = {}, .recipe = {}, .outfitOf = outfitOf,
                                     .whiteOf = [](const std::string& who) { const OnlineGame* g = FindOnlineGame(std::string(online::ContentGame(who))); return g ? g->content({})->PaintWhite() : online::kMadeWhite; }};
    if (const app::MadeCharacters::Made* made = madeCharacters.Find(id)) {
      setup.name = made->name;
      if (!online::ReadRecipe(made->recipe, setup.recipe)) return app.OnNoStudio("This character can't be read.");
    } else {
      // Begins as whom the player rode as last, or as the first there is.
      std::string first;
      const std::string& last = app.GetSettings().online.character;
      for (const launcher::LobbyGame& g : app.WorkshopUi().Content().games) {
        for (const launcher::LobbyCharacter& c : g.characters) {
          if (!c.contentId.empty() && (first.empty() || c.contentId == last)) first = c.contentId;
        }
      }
      if (first.empty()) return app.OnNoStudio("Install one of the games first: they are made of their riders.");
      setup.recipe.base = {first, outfitOf(first)}, setup.id.clear();
    }
    maker = std::make_unique<app::CharacterMaker>(*device, std::move(setup));
    app.OpenCreator(*maker);
  };
  const auto dressPiece = [&](int piece) {
    const online::Recipe::From who = maker->Dressed(piece);
    const auto name = characterNames.find(who.id);
    // Only the body brings a board.
    app::OutfitParts parts{.content = contentOf(std::string(online::ContentGame(who.id))), .wardrobe = {}, .characterId = who.id, .name = name == characterNames.end() ? who.id : name->second, .character = {}, .standing = {}, .room = {}, .withoutBoard = piece > 0};
    parts.shown = maker->ShownOf(piece);
    std::string error = "The game isn't installed, or is being installed right now.";
    if (parts.content) parts.wardrobe = parts.content->OpenWardrobe(who.id, who.outfit, &error);
    if (!parts.wardrobe) return app.OpenMessage("Outfits unavailable", {error}, launcher::CharacterCreatorScreen::DressId(piece));
    dressedPiece = piece;
    outfitRoom = std::make_unique<app::OutfitRoom>(*device, std::move(parts));
    outfitRoom->SetOwnScreen(false);
    app.OpenClothes(*outfitRoom);
  };
  const auto paintPiece = [&](int piece) {
    const online::Recipe::From who = maker->Dressed(piece);
    const auto name = characterNames.find(who.id);
    const std::unique_ptr<online::Content> content = contentOf(std::string(online::ContentGame(who.id)));
    std::string error = "The game isn't installed, or is being installed right now.";
    const std::unique_ptr<online::Wardrobe> wardrobe = content ? content->OpenWardrobe(who.id, who.outfit, &error) : nullptr;
    if (!wardrobe) return app.OnNoStudio(error);
    paintedPiece = piece, paintedShown = maker->ShownOf(piece);
    paintedShown->board = false;
    wardrobe->ShowOnly(*paintedShown);
    openStudio(who.id, name == characterNames.end() ? who.id : name->second, wardrobe->Painting());
  };
  // What was painted for them is a mod by now, and they get it on.
  const auto wearPainted = [&](const std::string& mod) {
    const online::Recipe::From who = maker->Dressed(paintedPiece);
    const std::string gameId(online::ContentGame(who.id));
    const std::unique_ptr<online::Content> content = contentOf(gameId);
    const std::unique_ptr<online::Wardrobe> wardrobe = content ? content->OpenWardrobe(who.id, who.outfit, nullptr) : nullptr;
    const std::vector<online::ModOutfit> all = ownOutfits(gameId);
    // One mod can have several.
    const auto made = std::find_if(all.begin(), all.end(), [&](const online::ModOutfit& o) { return o.id.starts_with(mod + "/") && who.id.ends_with("/" + o.character) && o.name == paintedName; });
    if (!wardrobe || made == all.end() || !wardrobe->WearMod(made->id)) return log::Warn("What was painted ({}) can't be put on {}", mod, who.id);
    maker->Refresh(contentOf(online::kMadeGame));
    maker->Wear(paintedPiece, wardrobe->Outfit());
  };
  const auto listMade = [&] {
    for (const app::MadeCharacters::Made& m : madeCharacters.All()) characterNames[m.id] = m.name;
    app.SetMadeCharacters(madeCharacters.ForLists());
    recordsShown = ~u32{0}, showRecords();  // they have their names there
  };
  listMade();

  std::string startProblem;  // why the last event couldn't, if it isn't that a game is missing
  // An SSX Online event (ROADMAP Phase 9): drawn here by its own engine, with no game module involved.
  // `playId` is the game whose riding, controls, scoring and HUD the event has. The course may be another's.
  std::function<bool()> raceAgain;  // the event of this machine alone that was started last
  const auto startOnline = [&](const std::string& courseId, const std::string& characterId, const std::string& playId, int opponents, online::EventRules rules, online::Party* party = nullptr, const std::string& ghostFile = {}, bool raceBest = false, const online::Ghost* run = nullptr, bool watch = false, std::vector<app::OnlineView::GuestSetup> guests = {}, std::shared_ptr<const online::Replay> replay = nullptr) -> bool {
    startProblem.clear();
    // With a `run` there is no race: that is shown again (`watch`), or ridden unseen to find out whether it is what it says.
    std::optional<online::Ghost> against = !run ? rival : watch ? std::nullopt : std::optional(*run);
    if (!ghostFile.empty()) against = readGhost(ghostFile);  // without it if that can't be read
    const std::string gameId(online::ContentGame(courseId));
    const OnlineGame* game = FindOnlineGame(gameId);
    const OnlineGame* play = FindOnlineGame(playId);
    if (!game || !play || !play->style) {
      log::Warn("{} can't be {} in SSX Online yet", game ? playId : gameId, game ? "played" : "ridden on");
      return false;
    }
    std::string files[2];
    for (size_t i = 0; i < 2; ++i) {
      const char* id = i == 0 ? game->id : play->id;
      const install::Manifest* installed = installer.InstalledVersion(id);
      if (!installed || installer.Working(id)) {
        log::Warn("{} is not installed, or is being installed", id);
        return false;
      }
      files[i] = install::InstallPaths::For(installer.LibraryRoot(), id, installed->versionId).files;
    }
    std::vector<std::unique_ptr<online::Content>> contents;
    contents.push_back(withOthers(makeContent(*game, files[0])));  // the Settings > Games options are the games' own: none of them reaches SSX Online
    std::unique_ptr<online::Style> style = play->style(files[1]);
    if (const size_t players = guests.size() + 1, there = std::min(contents[0]->Players(), style->Players()); players > there) {
      startProblem = there < 2 ? std::format("Split screen isn't ready yet for {}. Pick another, or have the guests leave with their back button.",
                                             style->Players() < 2 ? "the game you play as" : "this map's game")
                               : std::format("Split screen is for {} players so far. Have the others leave with their back button.", there);
      return false;
    }
    log::Info("SSX Online: {} on {}, with {}", playId, courseId, rules.choices.empty() ? "everything as that game has it" : online::WriteChoices(rules.choices));
    if (against && !run && online::Modified(style->Options(), against->rules.choices)) {
      log::Warn("SSX Online: the ghost rode with modifiers, which isn't the same game");
      against.reset();
    }
    if (against && party && online::Modified(style->Options(), rules.choices)) against.reset();  // nor is this one the run's game
    if (!opt.onlineCheck.empty()) {
      online::Course course;
      std::string error;
      if (!contents[0]->LoadCourse(courseId, course, &error)) log::Error("{}", error);
      else {
        online::Ground ground(course.ground, course.solidShapes, course.solids, course.motions, course.paths, course.rails);
        ground.SetDetails(course.details);  // what the course's own game keeps for itself, as a race has it
        if (!play->checkRide(files[1], characterId, outfitOf(characterId), ground, course.route, opt.onlineCheck)) log::Error("{} can't be read", opt.onlineCheck);
      }
      return false;
    }
    if (play != game) contents.push_back(withOthers(makeContent(*play, files[1])));  // for its riders
    // The players' characters may be from other games again: whose isn't here is one that can't be shown.
    std::vector<std::string> characters;
    const auto rides = [&](const std::string& id, const std::string& outfit) {
      characters.push_back(id);
      if (std::string voice = online::VoiceOf(id, outfit); voice != id) characters.push_back(std::move(voice));
    };
    rides(characterId, run ? run->outfit : outfitOf(characterId));
    for (const online::PartyMember& m : party ? party->Members() : std::vector<online::PartyMember>{}) rides(m.characterId, m.shown);
    for (const online::Tape::Rider& r : replay ? replay->tape.riders : std::vector<online::Tape::Rider>{}) rides(r.characterId, r.outfit);
    if (against) characters.push_back(against->characterId), characters.insert(characters.end(), against->opponents.begin(), against->opponents.end());
    for (const app::OnlineView::GuestSetup& g : guests) rides(g.characterId, g.outfit);
    if (run) characters.insert(characters.end(), run->opponents.begin(), run->opponents.end());
    for (const std::string& id : characters) {
      const std::string_view of = online::ContentGame(id);
      if (of.empty() || std::any_of(contents.begin(), contents.end(), [&](const auto& c) { return of == c->GameId(); })) continue;
      if (std::unique_ptr<online::Content> content = withOthers(contentOf(std::string(of)))) contents.push_back(std::move(content));
    }
    app.CloseOutfits();  // a party's race can begin meanwhile
    outfitRoom.reset();
    lobbyRoom.reset();
    std::vector<std::string> computers;  // others than the player, by chance
    std::vector<std::string> choice = onlineRiders[playId];
    std::erase(choice, characterId);
    for (const app::OnlineView::GuestSetup& g : guests) std::erase(choice, g.characterId);
    std::mt19937 chance(opt.onlineRide.empty() ? std::random_device{}() : 1u);
    std::shuffle(choice.begin(), choice.end(), chance);
    for (int i = 0; i < opponents && !choice.empty(); ++i) computers.push_back(choice[static_cast<size_t>(i) % choice.size()]);
    if (!party && !run) rules.seed = opt.onlineSeed;
    if (run) computers = watch && !run->party ? run->opponents : std::vector<std::string>{};
    if (ghost) computers = ghost->party ? std::vector<std::string>{} : ghost->opponents, rules.seed = ghost->rules.seed;
    // The loading screen of the game that is played, which is read while the race is.
    online::LoadingEvent loads{.courseId = courseId, .course = courseId.substr(courseId.rfind('/') + 1), .riderId = characterId, .rider = {}, .kind = rules.kind, .mirrored = rules.mirrored, .facts = {}, .riderPicture = {}};
    const auto artOf = [&](const std::string& contentId, const std::string& image) -> std::string {
      const std::string of(online::ContentGame(contentId));
      const install::Manifest* installed = image.empty() ? nullptr : installer.InstalledVersion(of);
      return installed ? platform::JoinPath(install::InstallPaths::For(installer.LibraryRoot(), of, installed->versionId).art, image) : std::string();
    };
    std::string riderPicture;
    if (const auto name = characterNames.find(characterId); name != characterNames.end()) loads.rider = name->second, riderPicture = artOf(characterId, characterPictures[characterId]);
    const app::MadeCharacters::Made* const made = madeCharacters.Find(characterId);
    if (made) riderPicture = madeCharacters.PictureOf(*made);
    const launcher::EventType type = rules.kind == online::EventKind::Slopestyle ? launcher::EventType::Slopestyle : launcher::EventType::Race;
    const launcher::LobbyMap* map = nullptr;  // a peak has one for its race and one for its showoff
    for (const launcher::LobbyMap& m : onlineMaps) {
      if (m.contentId == courseId && (!map || m.event == type)) map = &m;
    }
    if (map) loads.course = map->name;
    auto loading = std::make_unique<app::LoadingView>(*device, [loads, riderPicture, content = std::shared_ptr<const online::Content>(game->content(files[0])), of = std::shared_ptr<const online::Style>(play->style(files[1]))](std::string* why) mutable {
      loads.facts = content->Facts(loads.courseId);
      std::vector<u8> bytes;
      if (!riderPicture.empty() && (!platform::ReadFile(riderPicture, bytes) || !DecodeTga(bytes, loads.riderPicture))) loads.riderPicture = {};
      return of->LoadLoadingScreen(loads, why);
    });
    const online::RideVersions riding = RidingOf(playId, courseId, run ? run->rules.mirrored : rules.mirrored);
    onlineView = std::make_unique<app::OnlineView>(*device, std::move(contents), std::move(style), courseId, characterId, run ? run->outfit : outfitOf(characterId), std::move(computers), party, std::move(rules), std::move(against), std::move(guests), replay);
    onlineView->SetLoading(std::move(loading));
    if (made) onlineView->SetCharacterName(made->name);
    if (!run) {
      onlineView->KeepReplays([&](online::Replay kept) { replays.Add(kept); });
      onlineView->SetRecords(&records);
      onlineView->KeepGhosts(ghostFolder, raceBest, !OfficialServer(opt).address.empty() && app.GetSettings().online.sendRuns != launcher::OnlineSettings::kShareOff);
    } else if (watch) {
      onlineView->Watch(*run);
    } else {
      onlineView->Validate();
    }
    onlineView->SetRiding(riding);
    onlineView->SetButtons(&raceButtons);
    app.NoteModsUsed(run || party ? std::string() : launcher::kOnlineMods);  // those can't be started again
    if (!opt.onlineRide.empty() && !onlineView->SetScript(opt.onlineRide)) log::Warn("--online-ride can't be read: {}", opt.onlineRide);
    for (size_t i = 0; i < opt.onlineGuestRides.size(); ++i) {
      if (!opt.onlineGuestRides[i].empty() && !onlineView->SetScript(opt.onlineGuestRides[i], i + 1)) log::Warn("--online-ride{} can't be read, or nobody is there", i + 2);
    }
    if (opt.onlineStart) onlineView->SetStart(opt.onlineStart->position, opt.onlineStart->yaw);
    if (!opt.onlineSound.empty()) onlineView->RecordSound(opt.onlineSound);
    if (!opt.onlineGhostTo.empty()) onlineView->RecordGhost(opt.onlineGhostTo);
    if (ghost) onlineView->CheckGhost(*ghost);
    if (opt.onlineNet && !partyLink.Get()) onlineView->CheckWire(*opt.onlineNet);
    if (opt.onlineCamera) onlineView->SetCamera(*opt.onlineCamera);
    window->SetTextInput(false);
    return true;
  };
  // The best run of this player that has its ghost; empty without one.
  const auto bestGhost = [&](const std::string& courseId, online::EventKind kind, const std::string& playId, bool mirrored) -> std::string {
    if (!online::KeepsRuns(kind)) return {};
    for (const online::BestRun& run : records.Best(courseId, kind, playId, mirrored)) {
      if (std::string file = platform::JoinPath(ghostFolder, online::GhostFileName(run)); platform::PathExists(file)) return file;
    }
    return {};
  };
  // Watch replay and Validate run, on the leaderboards.
  const auto rideRun = [&](const std::string& file, bool watch) -> bool {
    const std::optional<online::Ghost> run = readGhost(file);
    if (!run) app.OnRunUnavailable("Its file is damaged, or isn't there any more.");
    else if (startOnline(run->courseId, run->characterId, run->gameId, 0, run->rules, nullptr, {}, false, &*run, watch)) return true;
    else app.OnRunUnavailable("Its game isn't installed, or is being installed right now.");
    return false;
  };
  // Or, for a run in a party, ridden again among what was heard of the others (online::RaceFileName).
  const auto watchReplay = [&](const std::string& file, bool watch = true) -> bool {
    std::vector<u8> data;
    std::string error = "it isn't there";
    auto replay = std::make_shared<online::Replay>();
    if (!platform::ReadFile(file, data) || !online::ReadReplay(data, *replay, &error)) {
      log::Error("{} can't be watched: {}", file, error);
      app.OnRunUnavailable("Its file is damaged, or isn't there any more.");
      return false;
    }
    const online::Ghost run = replay->run;
    if (startOnline(run.courseId, run.characterId, run.gameId, 0, run.rules, nullptr, {}, false, &run, watch, {}, replay)) return true;
    app.OnRunUnavailable("Its game isn't installed, or is being installed right now.");
    return false;
  };
  const auto listReplays = [&] {
    replays.Refresh();
    std::vector<launcher::ReplayEntry> list;
    for (const app::Replays::Entry& e : replays.All()) {
      launcher::ReplayEntry& entry = list.emplace_back();
      entry = {.file = e.path, .courseId = e.info.courseId, .gameId = e.info.gameId, .type = app::TypeOf(e.info.kind, e.info.mirrored), .when = e.info.when, .kept = e.kept, .oldVersion = OtherVersion(e.info.riding, e.info.gameId, e.info.courseId, e.info.mirrored, e.info.madeBy), .riders = {}};
      for (const online::ReplayResult& r : e.info.results) {
        entry.riders.push_back({launcher::SanitizeRoomName(r.name) /* a computer rider's can be longer than a player's */, r.characterId, r.left ? "Left" : r.out ? "DNF" : e.info.kind == online::EventKind::Slopestyle ? launcher::PointsText(r.points) + " points" : r.time ? launcher::RunTimeText(*r.time) : "Still riding", r.me});
      }
    }
    app.ReplaysUi().SetReplays(std::move(list));
  };
  if (opt.onlineWatch.ends_with(".replay")) {
    if (!watchReplay(opt.onlineWatch)) return 1;
  } else if (opt.onlineValidate.ends_with(".race")) {
    if (!watchReplay(opt.onlineValidate, false)) return 1;
  } else if (!opt.onlineWatch.empty() || !opt.onlineValidate.empty()) {
    if (!rideRun(opt.onlineWatch.empty() ? opt.onlineValidate : opt.onlineWatch, !opt.onlineWatch.empty())) return 1;
  }
  bool partyScripted = opt.onlineHost > 0 || !opt.onlineJoin.empty();  // until its race starts
  if (partyScripted) {
    app.OpenDirectConnect();
    const std::string name = settings.online.username.empty() ? "Player" : settings.online.username;
    if (opt.onlineHost > 0) partyLink.Host(name);
    else partyLink.Join(opt.onlineJoin, name);
  } else if (!opt.onlineCourse.empty()) {
    const online::EventRules rules = app::RulesOf(opt.onlineEvent, opt.onlineChoices);
    const std::string best = raceBest ? bestGhost(opt.onlineCourse, rules.kind, GameToPlay(opt), rules.mirrored) : std::string();
    std::vector<app::OnlineView::GuestSetup> guests;
    for (const std::string& rider : opt.onlineGuestRiders) {
      if (!rider.empty()) guests.push_back({0, rider, outfitOf(rider)});
    }
    raceAgain = [&, rules, best, raceBest, guests] { return startOnline(opt.onlineCourse, opt.onlineRider, GameToPlay(opt), opt.onlineOpponents, rules, nullptr, best, raceBest, nullptr, false, guests); };
    if (!raceAgain()) {
      if (!startProblem.empty()) log::Warn("SSX Online: {}", startProblem);
      return 1;
    }
  }

  // A file from somebody, dropped on the window.
  const auto addGhost = [&](const std::string& path) {
    if (app.DialogOpen()) return;
    std::string error;
    const std::optional<app::SharedGhosts::Entry> added = sharedGhosts.Add(path, &error);
    recordsShown = ~u32{0};
    showRecords();
    const launcher::LeaderboardRun run = added ? sharedRun(*added) : launcher::LeaderboardRun{};
    app.OnGhostAdded(added ? &run : nullptr, error);
  };
  bool replaysWanted = false;  // likewise
  bool ghostsWanted = false;  // a screen that lists them is open

  ui::Context uiContext, waitingUi;  // the second for screens nobody can press anything on
  app::InputMapper input;
  input.SetControls(settings.controls);
  launcher::Settings applied = settings;  // what the window, device and input currently use
  std::vector<platform::Event> events;

  // A controller connected or disconnected: a short notice with its name, wherever the player is.
  // The system reports the controllers already there as connected when the launcher starts: those get no notice.
  bool firstControllers = true;
  enum class LastUsed { Keys, Pad, Touch } lastUsed = LastUsed::Keys;  // what the player holds, for what buttons to show
  const auto noteControllers = [&](const std::vector<platform::Event>& list) {
    const bool starting = std::exchange(firstControllers, false);
    for (const platform::Event& e : list) {
      if (e.type == platform::EventType::KeyDown || (e.type == platform::EventType::MouseButtonDown && !e.fromTouch)) lastUsed = LastUsed::Keys;
      if (e.type == platform::EventType::GamepadButtonDown || e.type == platform::EventType::GamepadConnected) lastUsed = LastUsed::Pad;
      if (e.type == platform::EventType::GamepadAxisMotion && std::fabs(e.axisValue) > 0.5f) lastUsed = LastUsed::Pad;
      if (e.type == platform::EventType::TouchDown) lastUsed = LastUsed::Touch;
      if (e.type == platform::EventType::GamepadDisconnected) app.DropGuest(app::InputMapper::PadSource(e.gamepadId));  // whatever is on the screen
      if (starting && e.type == platform::EventType::GamepadConnected) continue;
      if (e.type == platform::EventType::GamepadConnected || e.type == platform::EventType::GamepadDisconnected)
        app.NoteController(e.text, e.type == platform::EventType::GamepadConnected, platform::NowSeconds());
    }
  };

  // Settings the player changed (in the launcher, or in the in-game menu's settings) put into effect.
  const auto applySettings = [&] {
    const auto openFolder = [&](const std::string& folder) {
      platform::CreateDirectories(folder);
      if (opt.background) log::Info("Would open {}", folder);  // a test run
      else if (!platform::OpenFolder(folder)) app.Note("The folder couldn't be opened", folder, platform::NowSeconds());
    };
    if (app.SettingsUi().TakePicturesRequest()) openFolder(picturesFolder);
    if (app.SettingsUi().TakeLogsRequest()) openFolder(LogsFolder());
    const launcher::Settings& current = app.GetSettings();
    if (current == applied) return;
    fps.shown = forceFps || current.graphics.showFps;
    debugShown = debugShown && fps.shown;
    if (current.debugLog != applied.debugLog && !opt.log) current.debugLog ? StartLogFile(opt) : StopLogFile(opt);
    if (!(current.display == applied.display)) {
      window->SetWindowMode(current.display.mode, current.display.width, current.display.height);
    }
    setRenderScale();
    if (vsyncFor(current) != vsyncFor(applied)) device->SetVSync(vsyncFor(current));
    device->SetAnisotropy(static_cast<u32>(current.graphics.anisotropy));
    if (!(current.controls == applied.controls)) input.SetControls(current.controls);
    if (game && current.gameOptions != applied.gameOptions) {
      const auto options = gameOptionsFor(runningGameId);
      game->SetOptions(options);
      setGameKeys(runningGameId, options);
    }
    applied = current;
  };

  // The in-game menu (F1, or the controller's Guide button): the game paused under the launcher's own menu. A game opens
  // it too, where its menus say Options (`forOptions`).
  bool menuOpen = false;
  int menuFrames = 0;     // frames shown with the menu open (scripted runs count them with the game's)
  host::GameSession::Motors motors[4]{};  // what the controllers were last told, and when
  double motorsSaid[4]{};
  u32 heldAtResume[4]{};  // buttons held as the menu closed, kept from the game until released
  size_t menuPlayer = 0;  // in an SSX Online race with several players: whose the menu is
  // What comes from Discord while a game or a race runs is answered in that menu.
  std::string joinCode;     // of the party that the player pressed Join on in Discord; empty: none
  bool joinAsked = false;   // they were asked about what they would leave for it
  bool joinSaid = false;    // that it waits for them to finish
  std::deque<app::DiscordStatus::Asker> askers;  // who want to join this player's party
  constexpr const char* kJoinRow = "discord-join";
  constexpr const char* kEndRow = "end-event";
  bool endsEvents = false;     // this player can end the party's event for everybody
  std::string quitEndsIt;      // what else their leaving ends
  constexpr const char* kLetInRow = "discord-let-in";
  constexpr const char* kTurnAwayRow = "discord-turn-away";
  const auto discordRows = [&](launcher::GameMenuExtras& extras) {
    if (!joinCode.empty()) extras.rows.emplace_back(kJoinRow, "Join the party"), extras.onRow = kJoinRow;
    else if (!askers.empty()) extras.rows.emplace_back(kLetInRow, "Let " + askers.front().name + " in"), extras.rows.emplace_back(kTurnAwayRow, "Turn them away");
  };
  const auto setMenu = [&](bool open, bool forOptions = false) {
    if ((!game && !onlineView) || open == menuOpen) return;
    menuOpen = open;
    if (!open) joinCode.clear();  // they went on instead
    window->SetTextInput(false);
    if (onlineView) {
      if (open) menuPlayer = onlineView->TakeMenuPlayer();
      onlineView->SetPaused(open);
      log::Info("SSX Online: menu {}", open ? "opened" : "closed");
      const bool shared = partyLink.Get() != nullptr;  // a party's race waits for nobody
      launcher::GameMenuExtras extras;
      extras.gameId = "online", extras.playedAs = onlineView->GameId();
      for (const online::CourseMap::Page& page : onlineView->MapPages(menuPlayer)) extras.rows.emplace_back(page.key, onlineView->HasGuests() ? std::format("{} (player {})", page.label, menuPlayer + 1) : page.label);
      discordRows(extras);
      if (shared && !onlineView->Watching()) {
        if (endsEvents) extras.last = {kEndRow, "End Event"}, extras.lastTitle = "End the event?", extras.lastAsks = "It ends for everybody, and you all go back to the lobby.", extras.quitAsks = quitEndsIt;
        else extras.quit = "Leave Event";  // for the party's lobby
        if (onlineView->Spectates()) extras.quit = "Stop Watching", extras.quitAsks.clear();
      }
      if (open) app.OpenGameMenu("SSX Online", {}, !shared, shared ? "The race goes on" : "Paused", std::move(extras));
      return;
    }
    game->SetPaused(open);
    if (open) log::Info("Game paused (in-game menu)");
    else log::Info("Game resumed");
    if (open) {
      const auto& entries = app.Main().Entries();
      std::vector<launcher::GameCheat> cheats;
      launcher::GameMenuExtras extras;
      extras.onSettings = forOptions;
      extras.gameId = runningGameId;
      extras.resume = "Resume Game", extras.quit = "Quit Game";
      for (const host::GameSession::Cheat& c : game->Cheats()) {
        if (c.menuRow) {
          if (game->GetCheat(c.key) != 0) extras.rows.emplace_back(c.key, c.label);
          continue;
        }
        const int value = c.toggle || !c.choices.empty() ? game->GetCheat(c.key) : 0;
        cheats.push_back({c.key, c.label, c.note, c.toggle, c.toggle && value != 0, c.choices, value, c.category});
      }
      discordRows(extras);
      app.OpenGameMenu(gameEntry >= 0 && gameEntry < static_cast<int>(entries.size())
                           ? entries[static_cast<size_t>(gameEntry)].name
                           : std::string("Game"),
                       std::move(cheats), false, "Paused", std::move(extras));
    } else {
      for (int p = 0; p < 4; ++p) {
        SsxPadState state;
        heldAtResume[p] = pads.State(p, state) ? state.buttons : 0;
      }
    }
  };
  // One frame of it, into the canvas. `scriptFrame` is the one that scripted presses go by.
  const auto showMenu = [&](const Rect& picture, float dt, int scriptFrame, ui::Cue& cue) {
    input.Update(dt);
    for (const auto& [at, key] : opt.gameMenuKeys) {
      if (at == scriptFrame && !InjectKey(input, key)) log::Warn("Unknown scripted key '{}'", key);
    }
    ui::InputFrame frameInput = input.Frame();
    frameInput.mousePos = frameInput.mousePos - Vec2(picture.x, picture.y);
    const float uiScale = static_cast<float>(app.GetSettings().graphics.uiScale) / 100.0f;
    uiContext.BeginFrame(frameInput, {picture.w, picture.h}, ui::ScreenScale({picture.w, picture.h}) * uiScale, dt);
    const launcher::GameMenuAction action = app.UpdateGameMenu(uiContext, canvas);
    cue = uiContext.FrameCue();
    uiContext.EndFrame();
    window->SetTextInput(uiContext.TextInputActive() || g_console.Shown());
    return action;
  };
  // Scripted runs ignore the real mouse, so a cursor over the window can't move the focus.
  const auto ignoresMouse = [&](const platform::Event& e) {
    return (!opt.keys.empty() || !opt.gameMenuKeys.empty()) && (e.type == platform::EventType::MouseMove || e.type == platform::EventType::MouseButtonDown ||
                                                                e.type == platform::EventType::MouseButtonUp || e.type == platform::EventType::MouseWheel);
  };
  const auto menuAsked = [&](int scriptFrame) { return std::find(opt.gameMenuFrames.begin(), opt.gameMenuFrames.end(), scriptFrame) != opt.gameMenuFrames.end(); };

  // Leaving a game: it ends and is unloaded, and the launcher goes on in the same window (with the game's entry
  // selected).
  int frame = 0;
  const auto leaveGame = [&] {
    const double start = platform::NowSeconds();
    app.SaveIfChanged();
    for (int p = 0; p < 4; ++p) {
      if (const u32 gamepad = pads.GamepadOf(p); gamepad && !(motors[p] == host::GameSession::Motors{})) window->SetRumble(gamepad, 0.0f, 0.0f, 0.0);
      motors[p] = {};
    }
    if (!game->Stop(5.0)) RestartLauncher(opt, app, gameEntry);
    game.reset();
    gamePlayer.reset();  // the game's textures
    log::Info("Back to the launcher ({:.0f} ms)", (platform::NowSeconds() - start) * 1000.0);
    menuOpen = false;
    gameFrames = menuFrames = 0;
    std::fill(std::begin(heldAtResume), std::end(heldAtResume), 0u);
    pads = {};
    touch.Reset();
    runningGameId.clear();
    window->SetTextInput(false);
    if (gameEntry >= 0) app.Main().Select(gameEntry);
    frame = 0;
    if (opt.playAgain > 0) {  // scripted: the same again
      --opt.playAgain;
      if (startNow(opt.play, gameEntry)) return;
    }
    // Scripted input was for the game.
    opt.keys.clear();
    opt.gameKeys.clear();
    opt.gameLeaveFrame = -1;
  };

  bool running = true;
  double last = platform::NowSeconds();
  int exitCode = 0;

  std::unique_ptr<app::Updater> updater;
  if (auto source = UpdateSource(opt)) {
    updater = std::make_unique<app::Updater>(std::move(*source));
    updater->Check();
  }
  // SSX Online's official server: the one this build was made for (SSX_SERVER), if any (docs/adr/0012-sign-in-and-profiles.md).
  const ServerPlace officialServer = OfficialServer(opt);
  const std::string& serverAddress = officialServer.address;
  // For those whom the server lets: what it answers has players' names in it, so it isn't logged.
  app::AdminConsole adminConsole({.server = serverAddress, .thisMachine = officialServer.here, .session = platform::JoinPath(opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath, "account.dat"), .build = kBuildKey},
                                 [](const std::string& line, bool wrong) { g_console.Say(line, wrong ? log::Level::Warn : log::Level::Info); });
  if (!serverAddress.empty()) g_console.AddCommand({.name = "admin", .about = "commands for the server's admins; admin help lists them", .run = {}, .alone = [&adminConsole](const std::string& line) { adminConsole.Run(line); }});
  std::unique_ptr<app::AccountLink> account;
  if (!serverAddress.empty()) {
    const std::string folder = opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath;
    account = std::make_unique<app::AccountLink>(app::AccountLink::Setup{.server = serverAddress, .thisMachine = officialServer.here, .keepIn = platform::JoinPath(folder, "account.dat"), .dataFolder = platform::JoinPath(folder, "Account"), .guests = !kDevBuild /* the testers' server has none */, .build = kBuildKey, .version = app::PartyLink::kVersion});
  }
  app::IdleWatch idle(opt.idle);
  const auto takeIdle = [&](std::vector<platform::Event>& all) {
    std::erase_if(all, [&](const platform::Event& e) { return idle.OnEvent(e, platform::NowSeconds()); });
  };
  int idleSaid = 0;  // how often the warning was heard
  const auto showIdle = [&](Vec2 size) {
    if (idle.Warned()) app.DrawStillThere(canvas, size, static_cast<int>(std::ceil(idle.Left())), platform::NowSeconds());
  };
  // As it comes up, and again as the time runs out.
  const auto idleCue = [&](ui::Cue cue) {
    constexpr double kAgain[] = {30.0, 10.0};
    const int due = !idle.Warned() ? 0 : 1 + static_cast<int>(std::count_if(std::begin(kAgain), std::end(kAgain), [&](double left) { return idle.Left() <= left; }));
    return due > std::exchange(idleSaid, due) ? ui::Cue::Accept : cue;
  };
  bool onServer = false;  // the player is looking at Online Play
  app::ChatReports chatReports;
  std::map<net::PlayerId, double> hereSince;  // in a party on the server, by this clock
  std::string controlOf;  // the room that this player was given control of
  int toldPing = -1;  // ms, of this player's party there
  app::AccountLink::Ticket serverParty;  // the one this player is in there, while partyLink.OnServer()
  // This player's best run with each rider on each leaderboard, by the name of its ghost: what the server's leaderboards take.
  // Those that it has had are noted beside the records.
  const std::string sentPath = platform::JoinPath(onlineSaves, "sent.txt");
  std::set<std::string> sentRuns;
  if (std::vector<u8> text; platform::ReadFile(sentPath, text)) {
    std::istringstream lines(std::string(text.begin(), text.end()));
    for (std::string line; std::getline(lines, line);) sentRuns.insert(line);
  }
  const std::string kRaceEnd = online::RaceFileName({});
  const auto sentLine = [&](const std::string& name) { return serverAddress + " " + name; };
  const auto keepSent = [&] {
    std::string text;
    for (const std::string& line : sentRuns) text += line + "\n";
    platform::CreateDirectories(onlineSaves);
    platform::WriteFile(sentPath, text);
  };
  std::set<std::string> besideMade;  // runs with a custom character among the others, by the name of the ghost: the lobby says that they don't count
  const auto bestRuns = [&] {
    std::set<std::string> boards, names;
    for (const online::BestRun& r : records.All()) {  // each board's best first
      if (!launcher::OnLeaderboards(app::TypeOf(r.kind, r.mirrored)) || besideMade.contains(online::GhostFileName(r))) continue;
      if (!boards.insert(std::format("{} {} {} {} {}", r.courseId, static_cast<int>(online::BoardOf(r.kind)), r.mirrored, r.gameId, r.characterId)).second) continue;
      if (!OtherVersion(r.riding, r.gameId, r.courseId, r.mirrored).empty()) continue;
      if (online::ContentGame(r.characterId) == online::kMadeGame) continue;  // the server doesn't know them, and how they are built may change the ride
      if (std::string name = online::GhostFileName(r); platform::PathExists(platform::JoinPath(ghostFolder, name))) names.insert(std::move(name));
    }
    return names;
  };
  std::set<std::string> bests = bestRuns();
  u32 bestsOf = records.Changes();
  std::string sendingRun;  // which the server is being sent
  std::map<std::string, std::string> newBests;  // those ridden since the program started that aren't on the server yet, with their results
  // Those of `newBests` alone during a race, where the others would only keep the disk busy.
  const auto sendRuns = [&](bool racing) {
    if (records.Changes() != bestsOf) {
      bestsOf = records.Changes();
      std::set<std::string> now = bestRuns();
      const bool better = !std::includes(bests.begin(), bests.end(), now.begin(), now.end());
      bests = std::move(now);
      for (const platform::DirectoryEntry& f : platform::ListDirectory(ghostFolder)) {  // of runs that are no longer to be sent
        const std::string run = f.name.ends_with(kRaceEnd) ? f.name.substr(0, f.name.size() - kRaceEnd.size()) : std::string();
        if (!run.empty() && (!bests.contains(run) || sentRuns.contains(sentLine(run)))) platform::RemovePath(platform::JoinPath(ghostFolder, f.name));
      }
      if (better && account->SignedIn() && app.GetSettings().online.sendRuns == launcher::OnlineSettings::kShareAsk) app.AskSendRuns();
    }
    const std::optional<app::AccountLink::Sent> sent = account->TakeSent();
    if (sent) {
      sendingRun.clear();
      const auto ridden = newBests.find(sent->name);
      if (ridden != newBests.end() && sent->taken) app.Note("Uploaded to the leaderboards", ridden->second, platform::NowSeconds());
      if (ridden != newBests.end()) newBests.erase(ridden);
    }
    if (const std::string done = sent ? sent->name : std::string(); !done.empty() && sentRuns.insert(sentLine(done)).second) {
      keepSent();
      if (const std::string race = online::RaceFileName(platform::JoinPath(ghostFolder, done)); platform::PathExists(race)) platform::RemovePath(race);
    }
    if (app.GetSettings().online.sendRuns != launcher::OnlineSettings::kShareOn || !account->CanSend()) return;
    for (const std::string& name : bests) {
      if (sentRuns.contains(sentLine(name)) || (racing && !newBests.contains(name))) continue;
      std::vector<u8> file;
      online::Ghost run;
      if (!platform::ReadFile(platform::JoinPath(ghostFolder, name), file) || !online::ReadGhost(file, run, nullptr)) {
        sentRuns.insert(sentLine(name));  // of no use to the server either
        continue;
      }
      // Nor a party's with more riders than the server takes: what was heard of them makes the file too long.
      const bool crowded = run.party && run.opponents.size() + 1 > static_cast<size_t>(launcher::kMostServerPlayers);
      if (crowded || std::any_of(run.opponents.begin(), run.opponents.end(), [](const std::string& id) { return online::ContentGame(id) == online::kMadeGame; })) {
        besideMade.insert(name);
        bests = bestRuns();  // the next best there goes in its place
        return;
      }
      if (!run.player.empty()) run.player.clear(), file = online::WriteGhost(run);  // the server knows whose it is
      if (std::vector<u8> race; platform::ReadFile(online::RaceFileName(platform::JoinPath(ghostFolder, name)), race) && !race.empty()) file = std::move(race);  // has the ghost in it
      sendingRun = name;
      return account->Send(name, std::move(file));
    }
  };
  // The server's leaderboards, with the names of the riders, and the ghosts of this player's own runs.
  const auto boardsOf = [&](const launcher::BoardAsk& ask) {
    launcher::OnlineBoards boards = account->LookAt(ask);
    const auto finish = [&](launcher::LeaderboardRun& run) {
      run.character = nameOf(run.characterId);
      if (std::string file = platform::JoinPath(serverGhosts.Folder(), run.onServer + ".ghost"); !run.onServer.empty() && serverGhosts.Has(file)) run.ghost = std::move(file);
      if (run.shared) return;
      for (const online::BestRun& r : records.All()) {
        if (r.courseId != run.courseId || r.gameId != run.gameId || app::TypeOf(r.kind, r.mirrored) != run.type || r.characterId != run.characterId || r.points != run.points || std::abs(r.time - run.time) > 0.001) continue;
        run.record = online::GhostFileName(r);
        if (std::string file = platform::JoinPath(ghostFolder, run.record); platform::PathExists(file)) run.ghost = std::move(file);
      }
    };
    for (launcher::LeaderboardRun& run : boards.bests) finish(run);
    for (launcher::LeaderboardRun& run : boards.runs) finish(run);
    return boards;
  };
  // One of this player's runs, with its ghost, from this machine. The server has had it deleted by then, if it was there.
  const auto forgetRun = [&](const launcher::LeaderboardRun& run) {
    const auto& all = records.All();
    const auto at = std::find_if(all.begin(), all.end(), [&](const online::BestRun& r) { return online::GhostFileName(r) == run.record; });
    if (!run.onServer.empty()) serverGhosts.Remove(platform::JoinPath(serverGhosts.Folder(), run.onServer + ".ghost"));
    if (at != all.end()) {
      const online::BestRun gone = *at;
      const std::string file = platform::JoinPath(ghostFolder, run.record);
      if (platform::PathExists(file) && !platform::RemovePath(file)) return app.OpenMessage("The run couldn't be deleted", {"Another program may be using its ghost's file."});
      if (const std::string race = online::RaceFileName(file); platform::PathExists(race)) platform::RemovePath(race);  // has the ghost in it
      // The next best of that rider there goes to the server in its place, also if that had it once.
      for (const online::BestRun& r : all) {
        if (r.courseId == gone.courseId && online::BoardOf(r.kind) == online::BoardOf(gone.kind) && r.mirrored == gone.mirrored && r.gameId == gone.gameId && r.characterId == gone.characterId) sentRuns.erase(sentLine(online::GhostFileName(r)));
      }
      keepSent();
      newBests.erase(run.record);
      records.Remove(run.record);
      if (!records.Save()) log::Warn("SSX Online: the best runs can't be saved");
    }
    log::Info("SSX Online: the run {} was deleted", run.record.empty() ? run.onServer : run.record);
    recordsShown = ~u32{0}, showRecords();
    app.Note("Run deleted", run.character, platform::NowSeconds());
  };
  const auto deleteRun = [&](const launcher::LeaderboardRun& run) {
    // Runs that the server never heard of need no word from it, so that they can be deleted without it.
    const bool there = !run.onServer.empty() || sentRuns.contains(sentLine(run.record)) || (!run.record.empty() && sendingRun == run.record);
    if (there && account && account->SignedIn()) account->Delete(run);
    else forgetRun(run);
  };
  const auto openLink = [&](const std::string& link) {
    if (opt.background) log::Info("Would open {}", link);  // test runs only say so
    else platform::OpenLink(link);
  };
  bool updateOffered = false, updateAsked = false;  // the notice was shown; the player pressed the button that looks for one
  int picturesShown = 0;
  if (g_updated.what == install::UpdateStart::New) app.Note("SSX Universe is up to date", std::format("Version {}", g_updated.to), platform::NowSeconds());
  if (g_updated.what == install::UpdateStart::Undone) app.OpenMessage("The update didn't work", {std::format("Version {} couldn't be put in place.", g_updated.to), std::format("This is still version {}. Nothing of yours has changed.", g_updated.from)});

  log::Debug("Startup: the first picture");
  bool shown = false;
  app.SetButtons(&menuButtons);
  app.SetGuestButtons(&guestButtons);
  // What the player's profile on Discord says. Test runs tell it nothing.
  std::optional<app::DiscordStatus> discord;
  if (!opt.discordPipe.empty()) {  // a pretend one (testing)
    discord.emplace(app::DiscordStatus::Setup{.client = kDiscordClient, .open = [name = opt.discordPipe](const std::string& asked) { return asked == "discord-ipc-0" ? platform::OpenLocalPipe(name) : nullptr; }});
  } else if (kDiscordClient[0] != 0 && platform::HasLocalPipes() && !opt.background) {
    discord.emplace(app::DiscordStatus::Setup{.client = kDiscordClient});
  }
  double discordNext = 0.0;
  std::pair<std::string, std::string> discordParty;  // the code of the party shown there, and what it is called there
  // Into a party through Discord: whoever hosts one on the official server, or made it there, hands Discord its code, which only those get
  // whom Discord lets join. As several servers have parties, it says which one's it is.
  const auto discordSecret = [&](const std::string& code) { return std::format("ssx1 {} {}", Sha256::ToHex(Sha256::Of(serverAddress.data(), serverAddress.size())).substr(0, 8), code); };
  const auto discordOpen = [&] {
    if (!partyLink.Get() || !partyLink.OnServer() || !(serverParty.host ? !serverParty.token.empty() : serverParty.mine) || serverParty.code.empty()) return false;
    return app.GetSettings().discordJoin != launcher::Settings::kDiscordJoinOff && app.LobbyUi().Room().open;
  };
  const auto answerAsker = [&](bool letIn) {
    if (askers.empty()) return;
    discord->Answer(askers.front().id, letIn);
    askers.pop_front();
  };
  // Every frame, with whether the launcher's own screens are there.
  const auto followDiscord = [&](bool inLauncher) {
    if (!discord) return;
    const double now = platform::NowSeconds();
    if (const std::optional<std::string> secret = discord->TakeJoin()) {
      const std::string code = launcher::SanitizeCode(std::string_view(*secret).substr(std::min(secret->size(), discordSecret({}).size())));
      if (!account || code.size() != launcher::kCodeLength || *secret != discordSecret(code)) {
        app.Note("Can't join that party", account ? "It isn't on this version's server" : "This version has no server to join it on", now);
      } else if (partyLink.OnServer() && !serverParty.code.empty() && serverParty.code == code) {
        app.Note("Can't join that party", "It is your own", now);
      } else {
        setMenu(false);
        joinCode = code, joinAsked = joinSaid = false;
        setMenu(true);  // it has a row for it
      }
    }
    while (const std::optional<app::DiscordStatus::Asker> asker = discord->TakeAsker()) {
      if (!discordOpen()) {
        discord->Answer(asker->id, false);
        continue;
      }
      std::erase_if(askers, [&](const app::DiscordStatus::Asker& a) { return a.id == asker->id; });
      askers.push_back(*asker);
      if (!inLauncher) app.Note(asker->name + " wants to join", menuOpen && !app.InGameMenuSettings() ? "Let them in here" : "Open the menu to let them in", now);
      if (menuOpen && !app.InGameMenuSettings()) setMenu(false), setMenu(true);  // with rows for it
    }
    if (!askers.empty() && !discordOpen()) {
      while (!askers.empty()) answerAsker(false);
    }
    if (!inLauncher) return;
    if (const std::optional<std::pair<std::string, bool>> answer = app.TakeAnswer()) {
      if (answer->first == kJoinRow) joinAsked = answer->second, joinCode = answer->second ? joinCode : std::string();
      else if (!askers.empty() && answer->first == askers.front().id) answerAsker(answer->second);
    }
    if (app.DialogOpen()) return;
    if (!joinCode.empty()) {
      if (app.InStudio() || app.InCreator() || app.InOutfits()) {
        if (!std::exchange(joinSaid, true)) app.Note("The party waits for you", "Close this screen to join it", now);
        return;
      }
      if (partyLink.Get() && !joinAsked) {
        app.Ask(kJoinRow, "Leave this party to join the other?", {serverParty.host || !partyLink.OnServer() ? "If you host this one, it ends for everybody." : "The others go on without you."}, "Join", "Stay", uiContext.FocusedId());
        return;
      }
      const launcher::ServerView server = account->View();
      const bool nameless = !account->SignedIn() && server.guests && app.GetSettings().online.username.empty();
      if (nameless && std::exchange(joinSaid, true)) {
        if (!app.InServer()) joinCode.clear();  // they went elsewhere
        return;
      }
      if (partyLink.Get()) partyLink.Leave();
      app.OpenOnlinePlay();
      if (nameless) {
        app.ServerUi().AskGuestName();
        app.Note("Choose a name first", "Then you join the party", now);
        return;
      }
      account->Look();
      account->Do({.action = launcher::ServerAction::JoinCode, .code = std::exchange(joinCode, {})});
      return;
    }
    if (!askers.empty()) {
      app.Ask(askers.front().id, askers.front().name + " wants to join", {"They asked on Discord to join your party."}, "Let them in", "Turn away", uiContext.FocusedId());
    }
  };
  const auto showOnDiscord = [&] {
    if (!discord || platform::NowSeconds() < discordNext) return;
    discordNext = platform::NowSeconds() + 1.0;
    if (!app.GetSettings().discordActivity) return discord->Show(std::nullopt);
    std::string party;
    if (const online::Party* p = partyLink.Get()) {
      const auto players = std::count_if(p->Members().begin(), p->Members().end(), [](const online::PartyMember& m) { return !m.computer; });
      if (players > 1) party = std::format("Party of {}", players);
    }
    app::DiscordStatus::Activity now{.details = "In the launcher", .state = {}};
    if (discordOpen()) {
      const int players = static_cast<int>(std::count_if(partyLink.Get()->Members().begin(), partyLink.Get()->Members().end(), [](const online::PartyMember& m) { return !m.computer; }));
      // The id can be read by everybody who sees the profile, so it says nothing about the party: it is drawn anew for each.
      if (discordParty.first != serverParty.code) {
        std::random_device chance;
        discordParty = {serverParty.code, std::format("{:08x}{:08x}{:08x}{:08x}", chance(), chance(), chance(), chance())};
      }
      now.party = {.id = discordParty.second, .secret = discordSecret(serverParty.code), .players = players, .most = std::max(app.LobbyUi().Room().most, players),
                   .friends = app.GetSettings().discordJoin == launcher::Settings::kDiscordJoinFriends};
      party.clear();  // Discord says it
    }
    if (game) {
      now.details = app.Named({.gameId = runningGameId}).game, now.state = game->Activity();
    } else if (onlineView) {
      const launcher::RaceInfo race = app.Named(onlineView->Info());
      now.details = "SSX Online: " + race.game;
      now.state = onlineView->Watching() ? "Watching a replay" : std::format("{}{}{}", race.event, race.map.empty() ? "" : " on " + race.map, party.empty() ? "" : ", " + party);
    } else if (!party.empty() || app.LobbyOpen()) {
      now.details = "SSX Online", now.state = party.empty() ? "In the lobby" : party + ", in the lobby";
    }
    discord->Show(std::move(now));
  };
  while (running) {
    {
      const launcher::ControlSettings& controls = app.GetSettings().controls;
      const auto set = static_cast<render::ButtonSet>(launcher::ButtonPromptIndex(controls.buttonPrompts));
      render::KeyLabels keys;
      keys[static_cast<size_t>(render::PromptButton::South)] = platform::KeyLabel(controls.KeyFor(launcher::MenuAction::Confirm));
      keys[static_cast<size_t>(render::PromptButton::East)] = platform::KeyLabel(controls.KeyFor(launcher::MenuAction::Back));
      keys[static_cast<size_t>(render::PromptButton::LeftShoulder)] = platform::KeyLabel(platform::Key::PageUp);
      keys[static_cast<size_t>(render::PromptButton::Up)] = platform::KeyLabel(platform::Key::Up);
      keys[static_cast<size_t>(render::PromptButton::Down)] = platform::KeyLabel(platform::Key::Down);
      keys[static_cast<size_t>(render::PromptButton::RightShoulder)] = platform::KeyLabel(platform::Key::PageDown);
      keys[static_cast<size_t>(render::PromptButton::West)] = platform::KeyLabel(platform::Key::M);
      // The launcher has no buttons of its own: with Original it shows the PS2's, or the keys to whoever uses those.
      menuButtons.Set(set != render::ButtonSet::Original ? set : lastUsed == LastUsed::Pad ? render::ButtonSet::PlayStation : render::ButtonSet::Keyboard, keys, controls.swapConfirmBack);
      app.SetHintButtons(lastUsed == LastUsed::Touch ? nullptr : &menuButtons);
      const auto padSet = set == render::ButtonSet::Original || set == render::ButtonSet::Keyboard ? render::ButtonSet::PlayStation : set;
      padButtons.Set(padSet, {});
      guestButtons.Set(padSet, {}, controls.swapConfirmBack);
      app.SettingsUi().SetPadPictures(&padButtons, padSet);
      if (lastUsed == LastUsed::Touch) app.SettingsUi().SetTouchScreen();
      outfitButtons.Set(set, keys, controls.swapConfirmBack);  // a game's own screen, so its own with Original
      if (onlineView) {
        // The keys and buttons of the game that is played there, as the player has them now.
        std::vector<std::pair<platform::Key, std::string>> does;
        std::vector<std::pair<platform::PadInput, platform::PadInput>> played;
        std::string layout;
        for (const launcher::GameOptionList& list : onlineControls) {
          if (list.gameId != onlineView->GameId()) continue;
          layout = launcher::GameLayout(app.GetSettings().gameOptions, list, 1).own;
          for (const launcher::GameOption& o : list.options) {
            if (!o.isKey) continue;
            does.emplace_back(launcher::GameOptionKey(app.GetSettings().gameOptions, list, o), platform::PadInputId(o.plays));
            played.emplace_back(launcher::GamePadInput(app.GetSettings().gameOptions, list, o, 1), o.plays);
          }
        }
        render::KeyLabels labels = app::LabelKeys(does);
        labels[static_cast<size_t>(render::PromptButton::Start)] = platform::KeyLabel(platform::Key::Escape);
        raceButtons.Set(set, labels);
        raceButtons.SetMoved(app::PicturesOf(played));
        onlineView->SetControls(std::move(does), std::move(played), std::move(layout));
      }
    }
    const double frameStart = platform::NowSeconds();
    const float dt = static_cast<float>(std::min(frameStart - last, 0.1));
    if (frameStart - last > 0.05 && app.LobbyOpen()) log::Debug("Menu: a picture took {:.1f} ms", (frameStart - last) * 1000.0);
    last = frameStart;
    notePictures();
    showOnDiscord();
    followDiscord(!game && !onlineView);

    // Not in the launcher's menus: buttons pressed for another program would start things here.
    const float sensitivity = static_cast<float>(app.GetSettings().controls.stickSensitivity) / 100.0f;
    pads.SetStickSensitivity(sensitivity);
    if (onlineView) onlineView->SetStickSensitivity(sensitivity);
    platform::SetBackgroundControllers((game || onlineView) && app.GetSettings().controls.inBackground);
    if ((game || onlineView) && !menuOpen) input.Release();
    // Nothing in a game or a race is pointed at, only on the in-game menu. Another window keeps the cursor in sight over this one.
    window->ShowCursor(!(game || onlineView) || menuOpen || !window->HasFocus());
    {
      const launcher::GraphicsSettings& g = app.GetSettings().graphics;
      const float brightness = static_cast<float>(g.brightness) / 100.0f, sharpness = static_cast<float>(g.sharpness) / 100.0f;
      if (gamePlayer) gamePlayer->SetLook(brightness, sharpness);
      if (onlineView) onlineView->SetDisplay(brightness, sharpness);
    }
    if (game) {
      // A game has the window: its picture, its controls. Closing the window ends the process with it.
      slowPictures.EndFrame();
      game->SetTimingsWanted(debugShown);
      if (debugShown) frameDebug.Picture(app::SlowPictures::kNames, slowPictures.Last());
      const int scriptFrame = gameFrames + menuFrames;  // scripted runs: game frames, and frames with the menu open
      bool toggleMenu = menuAsked(scriptFrame);
      consoleScripted(scriptFrame);
      // Every frame, so presses from an earlier visit to the menu never reach the next one.
      input.SetClaimedSources({});
      input.BeginFrame();
      events.clear();
      window->SetTextInput(g_console.Shown());
      window->PollEvents(events);
      noteControllers(events);
      for (const platform::Event& e : events) touch.OnEvent(e);
      touch.SetEnabled(app.GetSettings().controls.touchControls);
      touch.TakeEvents(events, !menuOpen);
      for (const platform::Event& e : events) {
        if (e.type == platform::EventType::Quit) {
          app.SaveIfChanged();
          pictures.Finish();
          platform::TerminateProcessNow(0);
        }
        if (e.type == platform::EventType::Returned && !menuOpen) toggleMenu = true;  // not straight back into a race
        if (g_console.TakeEvent(e, false)) continue;
        const bool keyDown = e.type == platform::EventType::KeyDown && !e.repeat;
        if (keyDown && e.key == platform::Key::F3) toggleFps();
        if (keyDown && e.key == platform::Key::F11) app.ToggleFullScreen();
        if (picturePressed(e)) {
          pictureAsked = true;
          continue;
        }
        // Escape opens the menu as well; in it, it is the menu's own Back.
        if ((keyDown && (e.key == platform::Key::F1 || (e.key == platform::Key::Escape && !menuOpen))) ||
            (e.type == platform::EventType::GamepadButtonDown && e.gamepadButton == platform::GamepadButton::Guide)) {
          toggleMenu = true;
          continue;
        }
        if (menuOpen) {
          // The menu takes the input; the game only hears buttons being let go (so none stays held).
          if (ignoresMouse(e)) continue;
          input.OnEvent(e);
          if (e.type == platform::EventType::KeyDown || e.type == platform::EventType::GamepadButtonDown || e.type == platform::EventType::MouseButtonDown ||
              e.type == platform::EventType::MouseWheel) continue;
        }
        if (opt.gameKeyboard.empty()) pads.OnEvent(e);
      }
      for (const ScriptedKey& k : opt.gameKeyboard) {
        if (scriptFrame < k.from) continue;
        platform::Event e;
        e.type = scriptFrame <= k.to ? platform::EventType::KeyDown : platform::EventType::KeyUp;
        e.key = k.key;
        pads.OnEvent(e);
      }
      const bool optionsAsked = game->TakeMenuRequest();
      if (toggleMenu) setMenu(!menuOpen);
      else if (optionsAsked) setMenu(true, true);
      pads.Update(dt);
      slowPictures.Spent(app::SlowPictures::Events);
      for (int p = 0; p < 4; ++p) {
        SsxPadState state;
        bool connected = pads.State(p, state);
        heldAtResume[p] &= state.buttons;
        state.buttons &= ~heldAtResume[p];
        if (p == 0 && !opt.gameKeys.empty()) {
          // Scripted presses are held for 6 game frames; the real controls are ignored so runs repeat.
          if (opt.gameKeyboard.empty()) state = {};
          connected = true;
          for (const auto& [at, bit] : opt.gameKeys) {
            if (scriptFrame >= at && scriptFrame < at + 6) state.buttons |= bit;
          }
        }
        game->SetPad(p, state, connected);
        // Said again now and then, as a controller only shakes for as long as it was told to.
        const host::GameSession::Motors wanted = game->Rumble(p);
        const bool shakes = wanted.low > 0.0f || wanted.high > 0.0f;
        if (wanted == motors[p] && !(shakes && frameStart - motorsSaid[p] > 0.5)) continue;
        if (wanted != motors[p]) log::Detail("Controller {} shakes at {:.2f}, {:.2f}", p + 1, wanted.low, wanted.high);
        motors[p] = wanted;
        motorsSaid[p] = frameStart;
        if (const u32 gamepad = pads.GamepadOf(p)) window->SetRumble(gamepad, wanted.low, wanted.high, 1.0);
      }
      const bool scriptedLeave = opt.gameLeaveFrame >= 0 && scriptFrame >= opt.gameLeaveFrame;
      if (pads.LeaveRequested() || scriptedLeave || game->Finished()) {
        leaveGame();
        continue;
      }

      // The game sets the pace. Without a new picture the old one is drawn again, but only a few times a second
      // (the window may have been resized), so that it doesn't take GPU time from the game's.
      slowPictures.Spent(app::SlowPictures::Shaking);
      const double waitStart = platform::NowSeconds();
      if (!menuOpen) game->WaitForFrame(0.05);
      const double drawStart = platform::NowSeconds();
      slowPictures.Spent(app::SlowPictures::Game);
      window->GetPixelSize(pixelW, pixelH);
      device->Resize(static_cast<u32>(pixelW), static_cast<u32>(pixelH));
      const bool capture = !opt.screenshotPath.empty() && scriptFrame >= opt.screenshotFrame;
      const bool keepPicture = !menuOpen && game->PicturePending();  // from the game's photo mode
      pictureAsked = pictureAsked || pictureScripted(scriptFrame);
      if (capture || keepPicture || pictureAsked) device->CaptureNextFrame();
      rhi::CommandList* cl = device->BeginFrame();
      if (!cl) {
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        continue;
      }
      setRenderScale();
      const double playStart = platform::NowSeconds();
      slowPictures.Spent(app::SlowPictures::Display);
      if (game->Update(*cl)) {
        if (debugShown) frameDebug.Game(game->TakeTimings());
        ++gameFrames;
        ++rateFrames;
        if (rateLast >= rateStart) rateLongest = std::max(rateLongest, frameStart - rateLast);
        rateLast = frameStart;
        fps.CountFrame(frameStart);
      }
      const double playEnd = platform::NowSeconds();
      slowPictures.Spent(app::SlowPictures::Playing);
      rateWait += drawStart - waitStart;
      rateAcquire += playStart - drawStart;
      ratePlay += playEnd - playStart;
      if (frameStart - rateStart >= 5.0) {
        const double perFrame = 1000.0 / std::max(rateFrames, 1);
        log::Debug("Game: {:.1f} frames a second, the longest {:.1f} ms; launcher per frame: wait for game {:.2f} ms, for display {:.2f}, "
                   "play {:.2f}, finish {:.2f}",
                   rateFrames / (frameStart - rateStart), rateLongest * 1000.0, rateWait * perFrame, rateAcquire * perFrame,
                   ratePlay * perFrame, rateFinish * perFrame);
        rateWait = rateAcquire = ratePlay = rateFinish = 0.0;
        rateStart = frameStart;
        rateLongest = 0.0;
        rateFrames = 0;
      }
      u32 bw = 0, bh = 0;
      device->GetBackbufferSize(bw, bh);
      // The game's picture takes the launcher's shape (Display > Aspect ratio, or the whole window), and the game
      // is told that shape so that it can draw for it.
      const Rect picture = FitAspect(static_cast<float>(bw), static_cast<float>(bh),
                                     launcher::AspectRatioValue(app.GetSettings().display.aspectRatio));
      if (picture.h > 0.0f) game->SetDisplayAspect(picture.w / picture.h);
      touch.SetPicture(picture);
      game->SetFrameRate(wantedRate());
      game->SetFrameRateUnlimited(unlimited());
      setGameVolumes();
      setGameButtons(false);
      ui::Cue cue = ui::Cue::None;
      bool overlay = fps.shown || g_console.Shown() || opt.label || (touch.Shown() && !menuOpen) || app.HasNotices(platform::NowSeconds());
      launcher::GameMenuAction menuAction = launcher::GameMenuAction::None;
      if (menuOpen) {
        canvas.Begin(picture.w, picture.h);
        menuAction = showMenu(picture, dt, scriptFrame, cue);
        // The game's own button opened it: its sound comes from here, as the game's would only be heard on resuming.
        if (optionsAsked && cue == ui::Cue::None) cue = ui::Cue::Accept;
        for (const auto& [key, value] : app.TakeCheatChanges()) {
          if (key == kJoinRow) {
            joinAsked = true;
            menuAction = launcher::GameMenuAction::Quit;
            continue;
          }
          log::Info("Cheat {} = {}", key, value);
          game->SetCheat(key, value);
        }
        overlay = true;
        ++menuFrames;
      } else if (overlay) {
        canvas.Begin(picture.w, picture.h);
      }
      updateSound(cue);
      if (keepPicture && !capture) overlay = false;
      if (overlay) {
        // Built and uploaded before the pass, drawn over the picture in it.
        if (!menuOpen) touch.Draw(canvas, theme.fontSemiBold, Vec2(picture.w, picture.h));
        g_console.Draw(canvas, theme.fontSemiBold, Vec2(picture.w, picture.h));
        if (fps.shown) fps.Draw(canvas, theme.fontSemiBold, picture.h / 1080.0f);
        if (debugShown) {
          int w = 0, h = 0;
          gamePlayer->FrameSize(w, h);
          drawFrameDebug(Vec2(picture.w, picture.h), {std::format("The game: {} x {}, drawn {} times that, {} updates a second asked for{}", w, h, renderScale(), wantedRate(), unlimited() ? ", unlimited" : "")});
        }
        if (!pictureAsked) app.DrawNotices(canvas, Vec2(picture.w, picture.h), platform::NowSeconds());
        if (opt.label) {
          const auto& entries = app.Main().Entries();
          const auto entry = std::find_if(entries.begin(), entries.end(), [&](const launcher::GameEntry& e) { return e.id == runningGameId; });
          std::string label = (entry == entries.end() ? runningGameId : entry->name) + " (the game itself)";
          if (runningGameId == "ssx3" && kSsx3DecompCommit[0]) label += std::string(", decomp ") + kSsx3DecompCommit;
          DrawLabel(canvas, theme.fontSemiBold, Vec2(picture.w, picture.h), label);
        }
        if (fps.shown || opt.label) DrawVersion(canvas, theme.fontSemiBold, Vec2(picture.w, picture.h));
        canvas.Upload(*cl);
      }
      cl->BeginRenderingBackbuffer({0.0f, 0.0f, 0.0f, 1.0f});
      gamePlayer->DrawPicture(*cl, picture.x, picture.y, picture.w, picture.h);
      if (overlay) canvas.Draw(*cl, Vec2(picture.x, picture.y));
      cl->EndRendering();
      slowPictures.Spent(app::SlowPictures::Overlay);
      device->EndFrame();
      slowPictures.Spent(app::SlowPictures::Sending);
    if (!std::exchange(shown, true)) log::Info("Startup: done");
      rateFinish += platform::NowSeconds() - playEnd;
      if (capture) {
        rhi::ImageData image;
        const bool saved = device->TakeCapturedFrame(image) && app::WritePng(opt.screenshotPath, image);
        if (saved) log::Info("Saved screenshot {} ({}x{})", opt.screenshotPath, image.width, image.height);
        else log::Error("Screenshot failed");
        app.SaveIfChanged();
        pictures.Finish();
        platform::TerminateProcessNow(saved ? 0 : 1);
      }
      if (keepPicture || pictureAsked) {
        const auto entry = std::find_if(app.Main().Entries().begin(), app.Main().Entries().end(),
                                        [&](const launcher::GameEntry& e) { return e.id == runningGameId; });
        keepPictureOf(entry == app.Main().Entries().end() ? runningGameId : entry->name, picture);
      }
      applySettings();
      if (menuAction == launcher::GameMenuAction::Resume) setMenu(false);
      else if (menuAction == launcher::GameMenuAction::Restart) {  // with the mods that are on now
        const std::string again = runningGameId;
        const int entry = gameEntry;
        log::Info("Starting {} again for its mods", again);
        leaveGame();
        if (game) continue;
        modsAhead = prepareMods(again);
        modsEntry = entry;
        if (!modsAhead && !startGame(again, entry, {})) log::Warn("{} could not be started", again);
        continue;
      } else if (menuAction == launcher::GameMenuAction::Quit) {
        leaveGame();
        if (platform::StartedByRecompLauncher() && !opt.play.empty()) running = false;  // back to where it was picked
        continue;
      }
      ++frame;
      // With the game paused nothing paces the loop but the display. A running game paces itself: under a lower limit
      // it waits here to hand its next frame over, and leaves frames out without slowing down.
      // Match display sets no limit: the game updates at that rate itself.
      const int limit = app.GetSettings().graphics.frameLimit;
      slowPictures.Spent(app::SlowPictures::Rest);
      if (menuOpen) LimitFrameRate(frameStart, opt.backend == rhi::Backend::Null ? 60 : wantedRate());
      else if (limit > 0) {
        // On a fixed beat, so that a limit equal to the game's own rate leaves nothing out.
        limitBeat = std::max(limitBeat + 1.0 / limit, platform::NowSeconds() - 1.0 / limit);
        LimitFrameRate(limitBeat - 1.0 / limit, limit);
      }
      slowPictures.Spent(app::SlowPictures::Limit);
      continue;
    }

    // The online party goes on whatever is shown, and says when its races begin and end.
    partyLink.SetGoesOn(app.GetSettings().online.goOnWithoutHost);
    partyLink.SetListed(app.LobbyUi().Room().listed);
    partyLink.Update(frameStart);
    if (app.InJoin()) app.SetRooms(partyLink.Rooms(frameStart));
    if (const online::Party* party = partyLink.Get(); account && party && partyLink.OnServer() && serverParty.host && !party->Event().courseId.empty()) {
      const online::PartyEvent& event = party->Event();
      const launcher::RoomSettings& room = app.LobbyUi().Room();
      // Not each time that it changes a little.
      const online::PartyMember* const host = party->Find(party->Me());
      if (const int ping = host && host->ping >= 0.0f ? static_cast<int>(host->ping * 100.0f + 0.5f) * 10 : -1; ping >= 0 && (toldPing < 0 || std::abs(ping - toldPing) > 20)) toldPing = ping;
      account->Tell(serverParty, {.listed = room.listed, .open = room.open, .raceOn = party->RaceOn(), .modifiers = app.LobbyUi().Modified(), .gameId = event.playId, .courseId = event.courseId,
                                  .event = app::AccountLink::EventName(app::TypeOf(event.kind, event.mirrored)), .name = room.name, .most = party->Room().most, .computers = std::min<int>(event.opponents, 8), .ping = toldPing});
    }
    for (const auto& [title, line] : partyLink.TakeNews()) app.Note(title, line, platform::NowSeconds());
    if (!partyLink.Get()) sharesHere.reset(), chatReports.Clear(), hereSince.clear();
    for (const std::string& said : app.TakeSaid()) {
      if (partyLink.Get()) partyLink.Get()->Say(said);
    }
    if (const auto said = app.TakeShareAnswer()) sharesHere = *said;
    const int sharing = app.GetSettings().online.shareOutfits;
    const u32 sentBefore = outfitSharing.Revision();
    // Through the server only signed in. It decides itself whom it trusts with that in a party that anybody can find.
    const bool sharesThere = account && partyLink.OnServer() && account->SignedIn() && !serverParty.party.empty();
    app::OutfitSharing::Server lookServer;
    if (sharesThere) {
      lookServer = {.slot = serverParty.relay.slot,
                    .send = [&](const std::string& what, std::vector<u8> packed) { account->SendLook(serverParty, what, std::move(packed)); },
                    .sent = [&] { return account->TakeLookSent(); },
                    .get = [&](u8 slot) { account->GetLook(serverParty, slot); },
                    .got = [&] { return account->TakeLook(); },
                    .list = [&] { account->ListLooks(serverParty); },
                    .listed = [&] { return account->TakeLooks(); },
                    .open = serverParty.host ? app.LobbyUi().Room().listed : serverParty.listed};
    }
    outfitSharing.Update(partyLink.OnServer() && !sharesThere ? nullptr : partyLink.Get(), sharing == launcher::OnlineSettings::kShareOn || (sharing == launcher::OnlineSettings::kShareAsk && sharesHere.value_or(false)), frameStart, sharesThere ? &lookServer : nullptr);
    if (lobbyRoom && outfitSharing.Revision() != sentBefore) lobbyRoom->Renew();
    if (outfitSharing.TakeNotTrusted()) app.Note("Others see your default outfit", "The server doesn't show what you painted here yet. Finish more races first.", platform::NowSeconds());
    if (online::Party* party = partyLink.Get(); party || partyRound > 0) {
      const auto close = [&] {
        window->SetTextInput(false);
        menuOpen = false;
        onlineView.reset();
        shake({});
        app.OnEventEnded();
        frame = 0;
      };
      if (onlineView && (!party || (!party->Racing() && !(onlineView->Spectates() && party->RaceOn() && party->Round() == watchRound)))) {
        close();
        log::Info("SSX Online: back in the lobby");
      }
      if (party && party->Racing() && party->Round() != partyRound) {
        partyRound = party->Round();
        app.StopTyping(uiContext);
        partyScripted = false;
        app.LobbyUi().SetReady(false);  // that was for this race: the next one is another matter, however they leave it
        setMenu(false);
        app.ShowVote(app::VoteOf(*party));
        loadingFrames = 0;
        if (!onlineView || !onlineView->NextRound()) {
          close();
          const online::PartyMember* me = party->Find(party->Me());
          const online::PartyEvent& event = party->Event();
          const std::string best = app.GetSettings().online.ghost || raceBest ? bestGhost(event.courseId, event.kind, event.playId, event.mirrored) : std::string();
          if (!startOnline(event.courseId, me->characterId, event.playId, 0, {event.kind, online::ReadChoices(event.choices), event.mirrored, party->Seed()}, party, best)) {
            party->LeaveRace();
            app.OnEventFailed("Its game isn't installed, or is being installed right now.");
          }
        }
      }
      if (!party) partyRound = 0, app.ShowVote({});
    }
    if (const auto end = partyLink.TakeEnd()) app.OnPartyClosed(end->title, end->reason);
    launcher::PartyView partyView = partyLink.View();
    partyView.askSharing = sharing == launcher::OnlineSettings::kShareAsk && !sharesHere && !onlineView && partyLink.Get() && (!partyLink.OnServer() || sharesThere) && partyLink.Get()->GetStage() == online::Party::Stage::Lobby && app::OutfitSharing::Wanted(*partyLink.Get());
    partyView.sharesThere = sharesThere;
    if (sharesThere) {
      for (const app::OutfitSharing::Seen& s : outfitSharing.SeenHere()) partyView.painted.push_back({s.number, s.name, s.characterId});
    }
    for (int i = 0; i < opt.lobbyCrowd && partyView.state == launcher::PartyView::State::Open; ++i) {
      const auto& riders = onlineRiders.begin()->second;
      partyView.players.push_back({.name = std::format("Pretend {}", i + 2), .characterId = opt.lobbyCrowdAs.empty() ? riders[static_cast<size_t>(i + 1) % riders.size()] : opt.lobbyCrowdAs, .ready = i % 3 != 2, .canPlay = i % 5 != 4, .ping = 20 + i * 37});
    }
    // What the server says of who is there. Names are what each game says of itself, so a tag goes only to the one who has that name.
    if (account && partyLink.OnServer() && partyLink.Get()) partyView.onlyReads = !account->SignedIn();
    if (account && partyLink.OnServer() && partyLink.Get() && !serverParty.party.empty()) {
      const launcher::ServerAccount me = account->View().account;
      const std::vector<app::AccountLink::Seat> seats = account->Seats(serverParty);
      for (launcher::PartyPlayer& p : partyView.players) {
        const auto same = [&](const auto& other) { return other.name == p.name; };
        const auto seat = std::find_if(seats.begin(), seats.end(), same);
        if (seat != seats.end() && std::count_if(partyView.players.begin(), partyView.players.end(), same) == 1) p.tag = seat->tag;
      }
      // The server only tells of those with an account. Guests can call themselves anything, also what somebody else is called, so
      // that is known by their place there, once the server was asked after they came.
      const double now = platform::NowSeconds(), asked = now - account->SeatsAge();
      std::set<int> guests;
      size_t at = 0;
      for (const online::PartyMember& m : partyLink.Get()->Members()) {
        if (m.computer || at >= partyView.players.size()) continue;
        launcher::PartyPlayer& p = partyView.players[at++];
        const double since = hereSince.try_emplace(m.id, now).first->second;
        if (seats.empty() || m.slot <= 0 || asked < since + 1.0) continue;
        if (std::none_of(seats.begin(), seats.end(), [&](const app::AccountLink::Seat& s) { return s.slot == m.slot; })) p.tag = "Guest", guests.insert(m.slot);
      }
      std::erase_if(hereSince, [&](const auto& one) { return !partyLink.Get()->Find(one.first); });
      partyLink.Get()->SetOnlyRead(std::move(guests));
      if (account->SignedIn()) {
        std::vector<app::ChatReports::Player> here;
        for (const online::PartyMember& m : partyLink.Get()->Members()) {
          if (!m.computer) here.push_back({m.id, m.name, m.id == partyLink.Get()->Me(), m.slot});
        }
        chatReports.Update(partyLink.Get()->Chat(), here, seats, now - account->SeatsAge(), now);
        for (const app::ChatReports::Message& m : chatReports.All()) partyView.reportable.push_back({static_cast<int>(m.number), m.name, m.text, m.before});
      }
      partyView.powers = me.powers;
      // Whose own room it is can do all but hide in it. This goes by its name, which only shows the buttons: the server knows better.
      if (partyView.roomHosts && !serverParty.title.empty()) partyView.room.name = serverParty.title;
      if (partyView.sets && partyLink.Get()->Room().listed == online::Listed::Unknown) partyView.room.listed = serverParty.listed;
      if (partyView.roomHosts && (serverParty.mine || (!me.name.empty() && partyView.room.name == app::OwnRoomName(me.name)))) partyView.powers.rooms = partyView.powers.remove = partyView.powers.close = true;
      partyView.mine = serverParty.mine;
      partyView.large = partyView.roomHosts && partyView.powers.control && !serverParty.direct;
      // Whoever has control of a room has the computer riders in it, as its owner does at first.
      partyView.ridesComputers = partyView.roomHosts && partyView.keeper.empty() && (serverParty.rides || (partyView.sets && !serverParty.direct));
      // Admins give others control of a room, or take it.
      if (partyView.roomHosts && partyView.sets) partyView.powers.rooms = true;
      if (static std::pair<std::string, bool> hadControl; !partyView.settling && std::exchange(hadControl, std::pair(serverParty.party, partyView.sets && !partyView.mine)) != hadControl) {
        if (hadControl.second) app.Note("You have control of the room", "Set the event and the room like a host", platform::NowSeconds());
        else if (controlOf == serverParty.party) app.Note("The room is somebody else's again", "You had control of it", platform::NowSeconds());
        controlOf = hadControl.second ? serverParty.party : std::string();
      }
      if (partyView.powers.Any()) {
        for (const app::AccountLink::Seat& s : seats) {
          if (s.slot != serverParty.relay.slot && s.slot > 0) partyView.seats.push_back({s.slot, s.name});
        }
      }
    }
    // Who has gone away leaves a party on the server, which pays for what goes there. Not a host whose going would end it for others.
    {
      const double now = platform::NowSeconds();
      const online::Party* const party = partyLink.Get();
      const bool others = party && std::any_of(party->Members().begin(), party->Members().end(), [&](const online::PartyMember& m) { return !m.computer && m.id != party->Me(); });
      const bool waits = onlineView && (!onlineView->Shows() || app.VoteRunning());
      if (game) idle.Touch(now);
      idle.Update(now, !waits, party && partyLink.OnServer() && !serverParty.direct && !(serverParty.host && others));
      if (idle.Leaves()) {
        log::Info("SSX Online: nobody has touched the controls for {:.0f} s, so this player leaves the party", opt.idle);
        app.SaveIfChanged();
        if (onlineView) {
          window->SetTextInput(false);
          menuOpen = false;
          onlineView.reset();
          app.OnEventEnded();
          shake({});
          frame = 0;
        }
        partyLink.Leave();
        idle.Update(now, true, false);
        app.OnPartyClosed("You left the party", std::format("Nobody touched the controls for {:.0f} minutes.", std::max(1.0, opt.idle / 60.0)));
        partyView = partyLink.View();
      }
    }
    app.SetParty(partyView);
    // What the player whose room it is changes in the lobby from here on goes to the room.
    std::optional<app::LobbyWish> lobbyWas;
    if (partyView.sets && app.LobbyOpen() && app.LobbyUi().Kind() == launcher::LobbyKind::Online && app.LobbyUi().CurrentGame()) lobbyWas = app::WishOf(app.LobbyUi());
    endsEvents = partyView.state == launcher::PartyView::State::Open && (partyView.host || (partyView.roomHosts && partyView.powers.rooms));
    quitEndsIt = partyView.host && partyView.players.size() > 1 ? "The party ends for everybody." : "";

    if (onlineView) {
      const std::vector<u32> notTheirs = menuOpen ? onlineView->PadsWithoutMenu(menuPlayer) : std::vector<u32>{};
      std::vector<ui::InputSource> claimed;
      for (const u32 pad : notTheirs) claimed.push_back(app::InputMapper::PadSource(pad));
      input.SetClaimedSources(std::move(claimed));
      input.BeginFrame();  // so that nothing pressed here reaches the launcher afterwards
      events.clear();
      bool toggleMenu = menuAsked(frame);
      consoleScripted(frame);
      window->SetTextInput(g_console.Shown());
      window->PollEvents(events);
      takeIdle(events);
      noteControllers(events);
      for (const platform::Event& e : events) touch.OnEvent(e);
      touch.SetEnabled(app.GetSettings().controls.touchControls);
      touch.TakeEvents(events, !menuOpen);
      for (const platform::Event& e : events) {
        if (e.type == platform::EventType::Quit) running = false;
        else if (g_console.TakeEvent(e, false)) continue;
        else if (e.type == platform::EventType::KeyDown && e.key == platform::Key::F3 && !e.repeat) toggleFps();
        else if (e.type == platform::EventType::KeyDown && e.key == platform::Key::F11 && !e.repeat) app.ToggleFullScreen();
        else if (picturePressed(e)) pictureAsked = true;
        else if (menuOpen && e.type == platform::EventType::GamepadButtonDown && std::find(notTheirs.begin(), notTheirs.end(), e.gamepadId) != notTheirs.end()) continue;
        else if ((e.type == platform::EventType::KeyDown && e.key == platform::Key::F1 && !e.repeat) ||
                 (e.type == platform::EventType::GamepadButtonDown &&
                  (e.gamepadButton == platform::GamepadButton::Guide ||
                   (menuOpen && e.gamepadButton == platform::GamepadButton::Start && !app.InGameMenuSettings())))) {
          onlineView->AskedBy(e);
          toggleMenu = true;
        } else {
          if (menuOpen && !ignoresMouse(e)) input.OnEvent(e);
          onlineView->OnEvent(e);
        }
      }
      for (const ScriptedKey& k : opt.gameKeyboard) {
        if (frame != k.from && frame != k.to + 1) continue;
        platform::Event e;
        e.type = frame == k.from ? platform::EventType::KeyDown : platform::EventType::KeyUp;
        e.key = k.key;
        if (!idle.OnEvent(e, platform::NowSeconds())) onlineView->OnEvent(e);
      }
      const launcher::OnlineSettings& look = app.GetSettings().online;
      app::OnlineView::Look seen{static_cast<float>(look.renderDistance), look.fullRiderDetail, look.namesShowThrough, look.metricSpeed, look.ghost, look.sideBySide, static_cast<float>(look.fieldOfView) / 100.0f, {}};
      for (const launcher::GameOptionList& list : onlineLooks) {
        if (list.gameId != onlineView->GameId()) continue;
        for (const launcher::GameOption& o : list.options) {
          const std::string key = launcher::SettingsScreen::OnlineLookKey(o.key);
          if (!o.choices.empty()) seen.hud.push_back(o.key + "=" + launcher::GameOptionText(app.GetSettings().gameOptions, list.gameId, key, o.defaultChoice));
          else if (launcher::GameOptionValue(app.GetSettings().gameOptions, list.gameId, key, o.defaultValue)) seen.hud.push_back(o.key);
        }
      }
      onlineView->SetLook(seen);
      onlineTimes.Spent(app::FrameTimes::Rest);
      onlineView->Hold(app.VoteRunning(), app.VoteTurning());
      const app::OnlineView::State state = onlineView->Update(dt);
      onlineTimes.Spent(app::FrameTimes::Race);
      showRecords();
      if (const auto best = onlineView->TakeNewBest()) {
        std::string result = best->kind == online::EventKind::Slopestyle ? launcher::PointsText(best->points) + " points" : launcher::RunTimeText(best->time);
        app.Note(best->ofAll ? "New best run" : "New best run as " + nameOf(best->characterId), result, platform::NowSeconds());
        if (launcher::OnLeaderboards(app::TypeOf(best->kind, false))) newBests[best->ghost] = std::move(result);
      }
      if (account && !newBests.empty()) sendRuns(true);
      if (const auto verdict = onlineView->TakeVerdict()) {
        const online::Ghost& run = verdict->run;
        const bool points = run.rules.kind == online::EventKind::Slopestyle || (verdict->time && verdict->points != run.points);
        const auto result = [&](double time, u32 scored) { return points ? launcher::PointsText(scored) + " points in " + launcher::RunTimeText(time) : launcher::RunTimeText(time); };
        std::vector<std::string> lines;
        if (verdict->Holds()) lines = {std::format("Ridden again it finishes with the same result: {}.", result(run.time, run.points))};
        else if (run.party) lines = {"It was ridden in a party. Without the others it goes another way, so it can't be checked by itself."};
        else lines = {"Ridden again it isn't the same run."};  // no more than that, which would only help who made it up; the detailed log has it
        app.OnRunValidated(verdict->Holds(), std::move(lines), run.party.has_value());
        shake({});
        onlineView.reset();
        frame = 0;
        continue;
      }
      shake(look.vibration ? onlineView->Rumble() : std::vector<std::pair<u32, online::Riders::Motors>>{});
      const bool lobbyChosen = onlineView->TakeLobbyRequest(), quitChosen = onlineView->TakeQuitRequest();
      toggleMenu = onlineView->TakeMenuRequest() || toggleMenu;
      if (toggleMenu && state == app::OnlineView::State::Showing) setMenu(!menuOpen);
      if (onlineView->TakeLeaveAsked()) app.Note("Leave the race?", "Press it again to leave", platform::NowSeconds());
      if (state == app::OnlineView::State::Failed || onlineView->LeaveRequested()) {
        if (state == app::OnlineView::State::Failed) {
          if (onlineView->Watching() || onlineView->Validating()) app.OnRunUnavailable(onlineView->Error());
          else app.OnEventFailed(onlineView->Error());
        }
        if (partyLink.Get()) partyLink.Get()->LeaveRace();
        shake({});
        onlineView.reset();
        if (!opt.onlineCourse.empty() && !opt.screenshotPath.empty()) return 1;
        frame = 0;
        continue;
      }
      window->GetPixelSize(pixelW, pixelH);
      device->Resize(static_cast<u32>(pixelW), static_cast<u32>(pixelH));
      const bool showing = state == app::OnlineView::State::Showing;
      const bool capture = !opt.screenshotPath.empty() && (showing ? frame == opt.screenshotFrame : opt.screenshotFrame < 2);  // 1: while it loads
      if (!showing && std::find(opt.loadingPictures.begin(), opt.loadingPictures.end(), loadingFrames++) != opt.loadingPictures.end()) pictureAsked = true;
      pictureAsked = pictureAsked || (showing && pictureScripted(frame));
      if (capture || pictureAsked) device->CaptureNextFrame();
      onlineTimes.Spent(app::FrameTimes::Rest);
      rhi::CommandList* cl = device->BeginFrame();
      onlineTimes.Spent(app::FrameTimes::Waiting);
      if (!cl) {
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        continue;
      }
      u32 bw = 0, bh = 0;
      device->GetBackbufferSize(bw, bh);
      const Rect view = FitAspect(static_cast<float>(bw), static_cast<float>(bh),
                                  launcher::AspectRatioValue(app.GetSettings().display.aspectRatio));
      canvas.Begin(view.w, view.h);
      if (showing) {
        onlineView->DrawOverlay(canvas, theme, Vec2(view.w, view.h));
        touch.SetPicture(view);
        if (!menuOpen) touch.Draw(canvas, theme.fontSemiBold, Vec2(view.w, view.h));
        if (menuOpen) app.SetRaceInfo(onlineView->Info());
        else if (onlineView->InfoAsked()) app.DrawRace(canvas, Vec2(view.w, view.h), onlineView->Info(), platform::NowSeconds());
      } else if (app.VoteRunning() || !onlineView->DrawLoading(canvas, Vec2(view.w, view.h), dt)) {
        waitingUi.BeginFrame({}, {view.w, view.h}, ui::ScreenScale({view.w, view.h}), dt);
        app.DrawLoading(waitingUi, canvas, onlineView->Validating() ? "Validating run" : onlineView->Waiting() ? "Waiting for the others" : "Loading course");
        waitingUi.EndFrame();
      }
      ui::Cue cue = ui::Cue::None;
      const launcher::GameMenuAction menuAction = menuOpen ? showMenu(view, dt, frame, cue) : launcher::GameMenuAction::None;
      fps.CountFrame(frameStart);
      g_console.Draw(canvas, theme.fontSemiBold, Vec2(view.w, view.h));
      fps.Draw(canvas, theme.fontSemiBold, view.h / 1080.0f);
      drawFrameDebug(Vec2(view.w, view.h), {});
      if (!pictureAsked) app.DrawNotices(canvas, Vec2(view.w, view.h), platform::NowSeconds());
      showIdle(Vec2(view.w, view.h));
      if (opt.label) DrawLabel(canvas, theme.fontSemiBold, Vec2(view.w, view.h), "SSX ONLINE");
      if (opt.label || fps.shown || (!showing && app.GetSettings().showVersion)) DrawVersion(canvas, theme.fontSemiBold, Vec2(view.w, view.h));
      updateSound(idleCue(cue));
      canvas.Upload(*cl);
      if (showing || onlineView->Readying()) {
        onlineTimes.Spent(app::FrameTimes::Rest);
        onlineView->Prepare(*cl, view, dt);
        onlineTimes.Spent(app::FrameTimes::Preparing);
        onlineView->Draw(*cl, view);
        onlineTimes.Spent(app::FrameTimes::Drawing);
      }
      rhi::RenderPassDesc pass;
      pass.colorLoad = showing ? rhi::LoadOp::Load : rhi::LoadOp::Clear;
      cl->BeginRendering(pass);
      canvas.Draw(*cl, Vec2(view.x, view.y));
      cl->EndRendering();
      device->EndFrame();
      if (capture) {
        rhi::ImageData image;
        const bool saved = device->TakeCapturedFrame(image) && app::WritePng(opt.screenshotPath, image);
        if (saved) log::Info("Saved screenshot {} ({}x{})", opt.screenshotPath, image.width, image.height);
        else log::Error("Screenshot failed");
        exitCode = saved ? 0 : 1;
        running = false;
      } else if (pictureAsked) {
        keepPictureOf("SSX Online", view);
      }
      if (showing) ++frame, onlineTimes.EndFrame();
      else onlineTimes.Pause();
      if (showing && debugShown) frameDebug.Picture(app::FrameTimes::kNames, onlineTimes.Last());
      applySettings();
      auto rowsPressed = menuAction == launcher::GameMenuAction::Resume ? app.TakeCheatChanges() : std::vector<std::pair<std::string, int>>{};
      const bool joins = std::erase_if(rowsPressed, [&](const auto& row) { return row.first == kJoinRow; }) > 0;
      if (joins) joinAsked = true;
      const bool ends = std::erase_if(rowsPressed, [&](const auto& row) { return row.first == kEndRow; }) > 0;
      const bool endsHere = ends && partyLink.Get() && partyLink.Get()->IsHost();  // else the room does, and says so
      if (ends && !endsHere && account && partyLink.OnServer()) account->Order(serverParty, "end", {}, {});
      if (menuAction == launcher::GameMenuAction::Resume && !joins && !endsHere) {
        setMenu(false);
        for (const auto& [row, pressed] : rowsPressed) {
          if (row == kLetInRow || row == kTurnAwayRow) answerAsker(row == kLetInRow);
          else onlineView->OpenMap(row, menuPlayer);
        }
      } else if (menuAction == launcher::GameMenuAction::Restart) {
        setMenu(false);
        if (app.ModsChanged() && raceAgain) {  // everything is read again, with the mods that are on now
          log::Info("SSX Online: loading the race again for its mods");
          onlineView.reset();
          shake({});
          if (!raceAgain()) app.OnEventEnded();
          frame = 0;
          continue;
        }
        onlineView->Restart();
      } else if (menuAction == launcher::GameMenuAction::Quit || lobbyChosen || quitChosen || joins || endsHere) {
        app.SaveIfChanged();
        window->SetTextInput(false);
        menuOpen = false;
        const bool leaves = menuAction == launcher::GameMenuAction::Quit && endsEvents && partyLink.Get() && !onlineView->Spectates();
        const bool watched = onlineView->Watching();  // from the leaderboards, which are still there
        onlineView.reset();
        shake({});
        if (watched) {
          frame = 0;
          continue;
        }
        if (partyLink.Get()) partyLink.Get()->LeaveRace();
        if (partyLink.Get() && (quitChosen || leaves) && !joins) {
          partyLink.Leave();
          app.LeaveParty();
        } else if (quitChosen || joins) {
          partyLink.Leave();
          app.OpenOnline();
        } else {
          app.OnEventEnded();
        }
        frame = 0;
        continue;
      }
      const launcher::Settings& now = app.GetSettings();
      const bool paced = now.graphics.frameLimit == 0 && now.graphics.vsync && !opt.background;
      // A race on Unlimited draws as fast as it can, as a game does; its menu keeps the display's rate.
      const bool free = paced || (unlimited() && !menuOpen && showing);
      const int rate = opt.backend == rhi::Backend::Null ? 60 : free ? 0 : wantedRate();
      if (rate > 0) {
        // On a fixed beat, as a running game: a rate that falls a little short of a multiple of the display's shows
        // every now and then a picture that is older than the others.
        limitBeat = std::max(limitBeat + 1.0 / rate, platform::NowSeconds() - 1.0 / rate);
        if (showing) onlineTimes.Spent(app::FrameTimes::Rest);
        LimitFrameRate(limitBeat - 1.0 / rate, rate);
        if (showing) onlineTimes.Spent(app::FrameTimes::Limit);
      }
      continue;
    }

    onlineTimes.Pause();
    input.SetClaimedSources(app.ClaimedSources());
    input.BeginFrame();
    events.clear();
    window->PollEvents(events);
    takeIdle(events);
    noteControllers(events);
    for (const platform::Event& e : events) touch.OnEvent(e);  // it hears of controllers and of the first touch here
    if (frame == 30 && app::SharedGhosts::IsGhost(opt.installPath)) addGhost(opt.installPath);  // as if dropped, once all is there
    if (std::exchange(replaysWanted, app.InReplays()) != app.InReplays() && app.InReplays()) listReplays();
    if (const bool wanted = app.InLeaderboards() || app.LobbyOpen(); std::exchange(ghostsWanted, wanted) != wanted && wanted && sharedGhosts.Refresh()) {
      recordsShown = ~u32{0};
      showRecords();
    }
    for (const platform::Event& e : events) {
      if (e.type == platform::EventType::Quit) running = false;
      else if (g_console.TakeEvent(e, uiContext.TextInputActive())) continue;
      else if (e.type == platform::EventType::KeyDown && e.key == platform::Key::F3 && !e.repeat) toggleFps();
      else if (e.type == platform::EventType::KeyDown && e.key == platform::Key::F11 && !e.repeat) app.ToggleFullScreen();
      else if (picturePressed(e)) pictureAsked = true;
      else if ((e.type == platform::EventType::KeyDown && e.key == platform::Key::F1 && !e.repeat) ||
               (e.type == platform::EventType::GamepadButtonDown && e.gamepadButton == platform::GamepadButton::Guide)) app.ToggleSettings(uiContext);
      else if (e.type == platform::EventType::KeyDown && e.key == platform::Key::U && !e.repeat && app.ToggleUnstartedGames()) {}
      else if (e.type == platform::EventType::FileDropped && app::SharedGhosts::IsGhost(e.path)) addGhost(e.path);
      else if (e.type == platform::EventType::FileDropped) app.OnFileDropped(e.path);
      else if (e.type == platform::EventType::FileChosen) app.OnFileChosen(e.path);
      else if (!opt.keys.empty() && (e.type == platform::EventType::MouseMove || e.type == platform::EventType::MouseButtonDown ||
                                     e.type == platform::EventType::MouseButtonUp ||
                                     e.type == platform::EventType::MouseWheel)) {
        // Scripted runs (--keys) ignore the real mouse so a cursor over the window can't move focus.
      } else {
        input.OnEvent(e);
        if (outfitRoom && !app.InSettings()) outfitRoom->OnEvent(e);
        if (studio && !outfitRoom && !app.InSettings()) studio->OnEvent(e);
        if (maker && !outfitRoom && !studio && !app.InSettings()) maker->OnEvent(e);
        if (lobbyRoom) lobbyRoom->OnEvent(e, static_cast<float>(pixelW), app.InLobby() && !outfitRoom && !app.InSettings());
      }
    }
    if (studio) {
      if (const auto picked = app.TakePicture()) {
        if (std::string why; !studio->Use(picked->first, picked->second, why)) app.OnPictureRefused(picked->first, {why, std::format("File: {}", platform::FileName(picked->second))});
      }
      studio->Update(dt);
    }
    if (maker) maker->Update(dt);
    if (outfitRoom) {
      outfitRoom->SetOwnScreen(!studio && !maker && ownOutfitScreen(outfitRoom->CharacterId()));
      if (const launcher::LobbyGame* plays = app.LobbyUi().CurrentGame()) {
        if (const OnlineGame* rides = FindOnlineGame(plays->id)) outfitRoom->SetAbilities(rides->style({})->Abilities(app.LobbyUi().Choices(), app.LobbyUi().MapContentId()));
      }
      outfitRoom->Update(dt);
    } else if (app.InLobby() && !onlineView) {
      std::string character = app.LobbyUi().CharacterContentId(0);
      if (online::ContentGame(character) == online::kMadeGame) character.clear();  // they have no outfits
      const app::MenuStep step("the outfit screen read ahead");
      outfitsAhead.Update(character, outfitOf(character), ownOutfitScreen(character), contentOf, dt);
    } else if (!app.LobbyOpen() || onlineView) {
      outfitsAhead.Clear();
    }
    // The party in their waiting room, which is that of the game that is played, so that all of them see the same, or of the
    // one this player's character is from where that one has none.
    const online::Party* waiting = app.LobbyOpen() && app.LobbyUi().Kind() == launcher::LobbyKind::Online && !app.LobbyUi().ListsPlayers() ? partyLink.Get() : nullptr;
    const online::PartyMember* waits = waiting ? waiting->Find(waiting->Me()) : nullptr;
    online::Recipe waitsAs;  // a character that was made waits where the one whose body they have would
    const bool madeWaits = waits && online::ContentGame(waits->characterId) == online::kMadeGame && online::ReadRecipe(outfitOf(waits->characterId), waitsAs);
    if (const std::string game(waits ? online::ContentGame(madeWaits ? waitsAs.base.id : waits->characterId) : std::string_view()); game.empty()) {
      lobbyRoom.reset();  // nor for somebody of a game that has nothing to show yet
    } else {
      std::vector<std::string> games{game};
      if (const launcher::LobbyGame* played = app.LobbyUi().CurrentGame(); played && played->id != game) games.insert(games.begin(), played->id);
      if (!lobbyRoom || lobbyRoom->Games() != games) lobbyRoom = std::make_unique<app::LobbyRoom>(*device, std::move(games), [&](const std::string& id) { return withOthers(contentOf(id)); });
      std::vector<app::LobbyRoom::Member> members;
      for (const online::PartyMember& m : waiting->Members()) {
        if (!m.computer) members.push_back({m.id, m.characterId, m.shown, m.id == waiting->Me()});
      }
      for (size_t i = members.size(); i < partyView.players.size(); ++i) members.push_back({static_cast<u32>(1000 + i), partyView.players[i].characterId, {}, false});  // pretended
      lobbyRoom->SetCourse(app.LobbyUi().MapContentId(), app.LobbyUi().MapImage());
      lobbyRoom->Update(members, dt);
      if (float turn = 0.0f, tilt = 0.0f; !lobbyTurned && !opt.lobbyCamera.empty() && lobbyRoom->Scene({1.0f, 1.0f}).shown) {
        lobbyTurned = true;
        const size_t comma = opt.lobbyCamera.find(',');
        turn = static_cast<float>(std::atof(opt.lobbyCamera.c_str()));
        if (comma != std::string::npos) tilt = static_cast<float>(std::atof(opt.lobbyCamera.c_str() + comma + 1));
        // As a player does it: across the whole window is once round.
        platform::Event drag;
        drag.type = platform::EventType::MouseButtonDown, drag.mouseButton = platform::MouseButton::Right;
        lobbyRoom->OnEvent(drag, 360.0f, true);
        drag.type = platform::EventType::MouseMove, drag.x = -turn, drag.y = tilt;
        lobbyRoom->OnEvent(drag, 360.0f, true);
        drag.type = platform::EventType::MouseButtonUp;
        lobbyRoom->OnEvent(drag, 360.0f, true);
      }
    }
    input.Update(dt);
    // Scripted input starts after a few frames so the first layout exists to navigate.
    if (frame >= 3 && static_cast<size_t>(frame - 3) < opt.keys.size()) {
      if (opt.keys[static_cast<size_t>(frame - 3)] == "settings") app.ToggleSettings(uiContext);  // F1
      else if (opt.keys[static_cast<size_t>(frame - 3)] == "picture") pictureAsked = true;  // F12
      else if (opt.keys[static_cast<size_t>(frame - 3)] == "console") g_console.Toggle();
      else if (opt.keys[static_cast<size_t>(frame - 3)].starts_with("console-")) g_console.Run(opt.keys[static_cast<size_t>(frame - 3)].substr(8));
      else if (opt.keys[static_cast<size_t>(frame - 3)] == "pad-added") app.NoteController("Test Controller", true, platform::NowSeconds());
      else if (opt.keys[static_cast<size_t>(frame - 3)] != "x" && idle.OnEvent({.type = platform::EventType::KeyDown}, platform::NowSeconds())) {}  // as pressed keys are
      else if (!InjectKey(input, opt.keys[static_cast<size_t>(frame - 3)])) {
        log::Warn("Unknown scripted key '{}'", opt.keys[static_cast<size_t>(frame - 3)]);
      }
    }

    window->GetPixelSize(pixelW, pixelH);
    device->Resize(static_cast<u32>(pixelW), static_cast<u32>(pixelH));

    // The launcher's own pictures, for F3's full view: what passed since the last one, and how much of it was waiting.
    static constexpr const char* kMenuParts[] = {"Working on it", "Waiting for the graphics card", "Waiting for the frame rate"};
    const double beforeCard = platform::NowSeconds();
    if (debugShown && menuPicture.last > 0.0) {
      const double rest = std::max(beforeCard - menuPicture.last - menuPicture.card - menuPicture.limit, 0.0);
      frameDebug.Picture(kMenuParts, std::array{rest, menuPicture.card, menuPicture.limit});
    }
    menuPicture = {beforeCard, 0.0, 0.0};

    // Ask before BeginFrame: a backend may need to render the captured frame differently.
    const bool capture = !opt.screenshotPath.empty() && frame == opt.screenshotFrame;
    const bool posing = studio && studio->Posing() && !app.InSettings();  // for an outfit's own picture
    if (capture || pictureAsked || posing) device->CaptureNextFrame();

    rhi::CommandList* cl = device->BeginFrame();
    if (!cl) {
      std::this_thread::sleep_for(std::chrono::milliseconds(16));  // minimised or rebuilding the swapchain
      continue;
    }
    menuPicture.card = platform::NowSeconds() - beforeCard;

    u32 bw = 0, bh = 0;
    device->GetBackbufferSize(bw, bh);
    // The picture fills the window, or a centred area of the chosen aspect ratio with black
    // bars around it (Display > Aspect ratio).
    const Rect view = FitAspect(static_cast<float>(bw), static_cast<float>(bh),
                                launcher::AspectRatioValue(app.GetSettings().display.aspectRatio));
    const float uiScale = static_cast<float>(app.GetSettings().graphics.uiScale) / 100.0f;
    const float scale = ui::ScreenScale({view.w, view.h}) * uiScale;

    ui::InputFrame frameInput = input.Frame();
    frameInput.mousePos = frameInput.mousePos - Vec2(view.x, view.y);  // into the picture's coordinates

    canvas.Begin(view.w, view.h);
    uiContext.BeginFrame(frameInput, {view.w, view.h}, scale, dt);
    if (lobbyRoom) lobbyRoom->SetUiScale(uiScale);
    launcher::LobbyScene scene = lobbyRoom ? lobbyRoom->Scene({view.w, view.h}) : launcher::LobbyScene{};
    const bool lobbyShown = scene.shown && app.InLobby();
    app.LobbyUi().SetScene(std::move(scene));
    if (const std::string boardsOf = app.BoardsShown(); !boardsOf.empty() || boardPictures) {
      if (!boardPictures) boardPictures = std::make_unique<app::BoardPictures>(*device), app.WorkshopUi().SetBoardPictures(&boardPictures->All());
      boardPictures->Update(boardsOf, contentOf);
    }
    const launcher::AppResult result = app.Update(uiContext, canvas);
    updateSound(idleCue(uiContext.FrameCue()));
    uiContext.EndFrame();
    fps.CountFrame(frameStart);
    if (!posing) g_console.Draw(canvas, theme.fontSemiBold, Vec2(view.w, view.h));
    if (!posing) fps.Draw(canvas, theme.fontSemiBold, scale);
    if (!posing) drawFrameDebug(Vec2(view.w, view.h), {});
    if (!pictureAsked && !posing) app.DrawNotices(canvas, Vec2(view.w, view.h), platform::NowSeconds());
    if (!posing) showIdle(Vec2(view.w, view.h));
    if (opt.label && !posing) DrawLabel(canvas, theme.fontSemiBold, Vec2(view.w, view.h), "LAUNCHER");
    if (!posing && (opt.label || app.GetSettings().showVersion)) DrawVersion(canvas, theme.fontSemiBold, Vec2(view.w, view.h));
    window->SetTextInput(uiContext.TextInputActive() || g_console.Shown());

    canvas.Upload(*cl);  // uploads must come before the render pass
    if (outfitRoom) outfitRoom->Draw(*cl, view);
    if (studio) studio->Draw(*cl);
    if (maker) maker->Draw(*cl);
    if (boardPictures) boardPictures->Draw(*cl);
    if (lobbyShown) {
      const app::MenuStep step("drawing the lobby's room");
      lobbyRoom->Draw(*cl, view, dt);
    }
    rhi::RenderPassDesc pass;
    pass.colorLoad = lobbyShown || (outfitRoom && outfitRoom->FillsScreen()) ? rhi::LoadOp::Load : rhi::LoadOp::Clear;
    pass.clear = {0.0f, 0.0f, 0.0f, 1.0f};  // black bars outside the picture
    cl->BeginRendering(pass);
    canvas.Draw(*cl, Vec2(view.x, view.y));
    cl->EndRendering();

    device->EndFrame();

    if (posing) {
      rhi::ImageData image;
      if (!device->TakeCapturedFrame(image)) log::Warn("The outfit gets no picture");
      studio->Take(image, view);
    }
    if (studio) {
      paintedName = studio->OutfitName();
      if (const auto made = studio->TakeMade()) app.OnOutfitMade(made->path, studio->GameId(), made->id, made->replaces);
      if (!app.InStudio()) studio.reset();
    }
    if (maker && !app.InCreator()) maker.reset();
    if (const std::string mod = app.TakePainted(); !mod.empty() && maker && paintedPiece >= 0) wearPainted(mod);
    if (capture && !posing) {
      rhi::ImageData image;
      if (!device->TakeCapturedFrame(image) || !app::WritePng(opt.screenshotPath, image)) {
        log::Error("Screenshot failed: {}", device->GetBackend() == rhi::Backend::Null ? "the null backend renders nothing" : "no frame was captured or the PNG could not be written");
        exitCode = 1;
      } else {
        log::Info("Saved screenshot {} ({}x{})", opt.screenshotPath, image.width, image.height);
      }
      running = false;
    } else if (pictureAsked) {
      keepPictureOf("SSX Universe", view);
    }

    if (outfitRoom && studio) {  // for what is painted there, and nothing that they wear in a race
      if (!app.InOutfits()) studio->Wear(outfitRoom->Outfit()), outfitRoom.reset();
    } else if (outfitRoom && maker) {
      if (!app.InOutfits()) maker->Wear(dressedPiece, outfitRoom->Outfit()), outfitRoom.reset();
    } else if (outfitRoom) {
      auto& outfits = app.MutableSettings().online.outfits;
      if (const std::string outfit = outfitRoom->Outfit(); outfitSeat > 0) app.LobbyUi().SetGuestOutfit(outfitSeat, outfitRoom->CharacterId(), outfit);  // the host's stay
      else if (outfit.empty()) outfits.erase(outfitRoom->CharacterId());
      else if (opt.onlineOutfit.empty()) outfits[outfitRoom->CharacterId()] = outfit;
      if (!app.InOutfits()) {
        outfitRoom.reset();
        app.SaveIfChanged();
      }
    }

    // The new version works once it has shown the launcher for a moment: only then does the old one go.
    if (g_updated.what == install::UpdateStart::New && ++picturesShown >= 60 && picturesShown % 60 == 0 && install::ConfirmUpdate(app::Updater::FolderOf(platform::GetExecutablePath()))) {
      log::Info("Update: version {} works, and {} is gone", g_updated.to, g_updated.from);
      g_updated.what = install::UpdateStart::Nothing;
    }
    if (account) {
      if (app.InServer() && !onServer) account->Look();
      if (app.InServer() && !idle.Away()) account->KeepLooking(), account->ListParties();
      if (auto ticket = account->TakeTicket()) {
        serverParty = std::move(*ticket), toldPing = -1;
        idle.Touch(platform::NowSeconds());  // Discord may have brought them
        app.SetServerRoom(serverParty.listed, serverParty.most);
        const std::string mine = account->View().account.name;  // the server's word, but for a guest
        partyLink.GoThrough(serverParty.relay, serverParty.host, serverParty.code, mine.empty() ? app.GetSettings().online.username : mine);
      }
      onServer = app.InServer();
      app.SetServer(account->View());
      if (std::optional<app::AccountLink::Fetched> got = account->TakeFetched()) {
        std::string file, problem = got->problem;
        if (problem.empty() && got->run == fetching.onServer) file = serverGhosts.AddFrom(fetching, got->ghost, &problem);
        recordsShown = ~u32{0}, showRecords();
        app.OnGhostFetched(file, problem);
      }
      while (const std::optional<app::AccountLink::Deleted> gone = account->TakeDeleted()) {
        if (gone->problem.empty()) forgetRun(gone->run);
        else app.OpenMessage("The run couldn't be deleted", {gone->problem, "Nothing was deleted."});
      }
      if (app.InLeaderboards()) app.LeaderboardsUi().SetOnline(boardsOf(app.LeaderboardsUi().Wanted()));
      sendRuns(false);
      if (const std::string link = account->TakeLink(); !link.empty()) openLink(link);
      if (!app.DialogOpen()) {
        if (auto said = account->TakeSaid()) {
          app.OpenMessage(said->title, said->lines, uiContext.FocusedId(), said->copy);
          if (!said->folder.empty() && !opt.background && platform::CanOpenFolders()) platform::OpenFolder(said->folder);
        }
      }
    }
    if (const std::string text = app.TakeCopied(); !text.empty()) {
      if (opt.background) log::Info("Would copy {} letters", text.size());
      else platform::CopyText(text);
    }
    if (updater) {
      using State = app::Updater::State;
      if (updater->Now() == State::Found && !updateOffered) {
        updateOffered = true;
        const install::UpdateInfo& info = updater->Info();
        launcher::UpdateOffer offer{.version = info.version, .running = kVersionNumber, .about = std::format("{}  \xC2\xB7  {:.1f} MB", info.date, static_cast<double>(info.size) / (1024.0 * 1024.0)), .notes = info.notes, .rebuilds = {}};
        for (const auto& [game, number] : info.importers) {
          const install::GameImporter* const importer = installer.ImporterFor(game);
          if (importer && installer.IsInstalled(game) && number > importer->ImporterVersion()) offer.rebuilds.push_back(importer->GameName());
        }
        app.OfferUpdate(std::move(offer));
      }
      if (app.TakeUpdateAnswer().value_or(false)) updater->Download();
      if (updater->Now() == State::Downloading) {
        if (app.TakeWaitCancelled()) updater->Stop();
        else app.ShowWait(std::format("Getting version {}", updater->Info().version), updater->Doing());
      } else if (updater->Now() == State::Failed && updater->Info().version.empty()) {  // only the look for one: told to who asked
        if (updateAsked) app.OpenMessage("Couldn't look for updates", {updater->Error() + "."}, ui::HashId("update"));
        updateAsked = false;
        updater->Stop();
      } else if (updater->Now() == State::UpToDate && updateAsked) {
        app.Note("SSX Universe is up to date", std::string("Version ") + kVersionNumber, platform::NowSeconds());
        updateAsked = false;
      } else if (updater->Now() == State::Failed) {
        app.EndWait();
        app.OpenMessage("The update didn't work", {updater->Error() + ".", "Nothing has changed."});
        updater->Stop();
      } else if (updater->Now() == State::Ready) {
        app.EndWait();
        app.SaveIfChanged();
        if (std::string error; updater->Swap(error)) {
          g_startAgain = true, running = false;
        } else {
          app.OpenMessage("The update didn't work", {error, "Nothing has changed."});
          updater->Stop();
        }
      }
      const State now = updater->Now();
      app.SetUpdateButton(now == State::Checking ? launcher::UpdateButton::Checking : now == State::Found || now == State::Downloading || now == State::Ready ? launcher::UpdateButton::Get : launcher::UpdateButton::Check);
    }
    if (modsAhead && modsAhead->Wait(0.0)) {
      app.EndWait();
      const std::string gameId = modsAhead->GameId(), list = modsAhead->List(), error = modsAhead->Error();
      modsAhead.reset();
      if (!error.empty()) app.OpenMessage("The mods can't be used", {error, "Switch it off in the Workshop to play without it."});
      else if (!startGame(gameId, modsEntry, list)) log::Warn("{} could not be started", gameId);
    } else if (modsAhead) {
      if (app.TakeWaitCancelled()) modsAhead.reset();
      else app.ShowWait("Getting the mods ready", modsAhead->Doing());
    }

    // Apply settings the player changed this frame.
    applySettings();
    const launcher::Settings& current = app.GetSettings();

    switch (result.action) {
      case launcher::AppAction::Quit: running = false; break;
      case launcher::AppAction::Play: {
        const launcher::GameEntry& entry = app.Main().Entries()[static_cast<size_t>(result.entryIndex)];
        log::Info("Play: {}", entry.name);
        if (modsAhead) break;
        modsAhead = prepareMods(entry.id);
        modsEntry = result.entryIndex;
        if (modsAhead) modsAhead->Wait(0.25);  // no window for a moment
        else if (!startGame(entry.id, result.entryIndex, {})) log::Warn("{} could not be started", entry.name);
        break;
      }
      case launcher::AppAction::StartEvent: {
        log::Info("SSX Online: {}", result.courseId);
        std::vector<app::OnlineView::GuestSetup> guests;
        for (const launcher::LocalGuest& g : result.guests) guests.push_back({g.source - app::InputMapper::PadSource(0), g.characterId, g.outfit.value_or(outfitOf(g.characterId))});
        raceAgain = [&, result, guests] {
          return startOnline(result.courseId, result.characterId, result.gameId, result.opponents, app::RulesOf(result.eventType, result.choices), nullptr, guests.empty() ? result.ghost : std::string(), result.raceBest && guests.empty(), nullptr, false, guests);
        };
        if (raceAgain()) frame = 0;
        else app.OnEventFailed(startProblem.empty() ? "Its game isn't installed, or is being installed right now." : startProblem);
        break;
      }
      case launcher::AppAction::WatchRun:
      case launcher::AppAction::ValidateRun:
        if (rideRun(result.ghost, result.action == launcher::AppAction::WatchRun)) frame = 0;
        break;
      case launcher::AppAction::WatchReplay:
        if (watchReplay(result.ghost)) frame = 0;
        break;
      case launcher::AppAction::KeepReplay:
      case launcher::AppAction::RemoveReplay:
        if (result.action == launcher::AppAction::RemoveReplay) replays.Remove(result.ghost);
        else for (const app::Replays::Entry& e : std::vector(replays.All())) {
          if (e.path == result.ghost) replays.Keep(e.path, !e.kept);
        }
        listReplays();
        break;
      case launcher::AppAction::FetchGhost:
        fetching = result.run;
        account->Fetch(fetching.onServer);
        break;
      case launcher::AppAction::ExportGhost: app.OnGhostExported(sharedGhosts.Export(result.ghost, result.name, app.GetSettings().online.username)); break;
      case launcher::AppAction::RemoveGhost:
        if (sharedGhosts.Remove(result.ghost) || serverGhosts.Remove(result.ghost)) recordsShown = ~u32{0}, showRecords();
        break;
      case launcher::AppAction::RemoveRun: deleteRun(result.run); break;
      case launcher::AppAction::OpenOutfits: openOutfits(result.characterId, result.seat); break;
      case launcher::AppAction::OpenStudio: paintedPiece = -1, paintedShown.reset(), openStudio(result.characterId, result.name, {}); break;
      case launcher::AppAction::MakeCharacter: openCreator(result.characterId); break;
      case launcher::AppAction::DressPiece:
        if (maker) dressPiece(result.row);
        break;
      case launcher::AppAction::PaintPiece:
        if (maker) paintPiece(result.row);
        break;
      case launcher::AppAction::SaveCharacter: {
        if (!maker) break;
        Image picture;
        const std::string recipe = maker->Finish(picture);
        const std::string id = recipe.empty() ? std::string() : madeCharacters.Keep({maker->Id(), recipe, maker->CharacterName(), {}}, picture);
        if (!id.empty()) listMade();
        app.OnCharacterSaved(id);
        break;
      }
      case launcher::AppAction::RemoveCharacter:
        if (madeCharacters.Remove(result.characterId)) listMade();
        else app.OpenMessage("They couldn't be deleted", {"The list of your characters can't be written."});
        break;
      case launcher::AppAction::BrowseForPicture:
        if (opt.background) log::Info("Would ask for a picture");
        else if (!window->ShowOpenFileDialog({{"Pictures (.png)", "png"}})) app.OnFilePickerUnavailable();
        break;
      case launcher::AppAction::ExportTexture:
        if (!studio) break;
        if (!studio->Export(result.row)) app.OpenMessage("The picture couldn't be saved", {studio->Folder()});
        else if (opt.background) log::Info("Would open {}", studio->Folder());
        else if (!platform::CanOpenFolders() || !platform::OpenFolder(studio->Folder())) app.OpenMessage("It is in this folder", {studio->Folder()});
        break;
      case launcher::AppAction::PaintTexture:
        if (studio) studio->Paint(result.row);
        break;
      case launcher::AppAction::ExportSheet:
        if (!studio) break;
        if (const std::string folder = studio->ExportSheet(); folder.empty()) app.OpenMessage("The picture couldn't be saved", {studio->Folder()}, launcher::PaintScreen::OpenId());
        else if (opt.background) log::Info("Would open {}", folder);
        else if (!platform::CanOpenFolders() || !platform::OpenFolder(folder)) app.OpenMessage("It is in this folder", {folder}, launcher::PaintScreen::OpenId());
        break;
      case launcher::AppAction::ResetTexture:
        if (studio) studio->Reset(result.row);
        break;
      case launcher::AppAction::ChooseClothes:
        if (studio) openClothes();
        break;
      case launcher::AppAction::FinalizeOutfit:
        if (studio) studio->Finalize();
        break;
      case launcher::AppAction::HostParty: partyLink.Host(current.online.username); break;
      case launcher::AppAction::JoinParty: partyLink.Join(result.address.empty() ? current.online.joinAddress : result.address, current.online.username); break;
      case launcher::AppAction::LeaveParty: partyLink.Leave(); break;
      case launcher::AppAction::RemovePlayer:
        if (!account || !partyLink.OnServer()) break;
        if (serverParty.host) account->Remove(serverParty, result.slot, result.name);
        else account->Staff(serverParty, "remove", result.slot, result.name);
        break;
      case launcher::AppAction::HidePicture:
        if (account && partyLink.OnServer()) account->Staff(serverParty, "hide", result.slot, result.name);
        break;
      case launcher::AppAction::CloseParty:
        if (account && partyLink.OnServer()) account->Staff(serverParty, "close", 0, {});
        break;
      case launcher::AppAction::OrderParty:
        if (account && partyLink.OnServer()) account->Order(serverParty, result.order, result.courseId, result.eventType, result.slot);
        break;
      case launcher::AppAction::ReportChat:
        if (const auto m = chatReports.Find(static_cast<u32>(result.slot)); m && account && partyLink.OnServer()) account->ReportChat(serverParty, m->account, m->text, m->before, m->name);
        break;
      case launcher::AppAction::ReportPicture:
        if (app::OutfitSharing::Seen seen = outfitSharing.Report(result.slot); seen.number != 0 && account && partyLink.OnServer()) account->Report(serverParty, seen.what, std::move(seen.packed), seen.name);
        break;
      case launcher::AppAction::WatchParty:
        if (online::Party* const party = partyLink.Get(); party && party->CanLookOn() && !onlineView) {
          const online::PartyMember* const me = party->Find(party->Me());
          const online::PartyEvent& event = party->Event();
          watchRound = party->Round();
          loadingFrames = 0;
          app.ShowVote({});
          if (!me || !startOnline(event.courseId, me->characterId, event.playId, 0, {event.kind, online::ReadChoices(event.choices), event.mirrored, party->Seed()}, party, {})) {
            app.OnEventFailed("Its game isn't installed, or is being installed right now.");
          } else {
            frame = 0;
          }
        }
        break;
      case launcher::AppAction::StartParty:
        startAsked = result.anyway ? online::Party::Who::Able : online::Party::Who::Everybody;
        break;
      case launcher::AppAction::BrowseForImage:
        if (!window->ShowOpenFileDialog({{"Disc images (.iso, .bin, .cue)", "iso;bin;cue"}, {"All files", "*"}})) app.OnFilePickerUnavailable();
        break;
      case launcher::AppAction::BrowseForExtras:
        if (opt.background) log::Info("Would ask for a disc with extras");  // test runs only say so
        else if (!window->ShowOpenFileDialog({{"Disc images and texture packs (.iso, .gcm, .7z, .zip)", "iso;gcm;7z;zip"}, {"All files", "*"}})) app.OnFilePickerUnavailable();
        break;
      case launcher::AppAction::BrowseForMods:
        if (opt.background) log::Info("Would ask for mods");  // test runs only say so
        else if (!window->ShowOpenFileDialog({{"Mods (.zip, .7z, or the .json in a mod's folder)", "zip;7z;json"}, {"All files", "*"}}, true)) app.OnFilePickerUnavailable();
        break;
      case launcher::AppAction::CheckForUpdate:
        if (updater) updateAsked = true, updater->Check();
        break;
      case launcher::AppAction::OpenDiscord:
        // Test runs only say so.
        if (opt.background) log::Info("Would open {}", launcher::kDiscordLink);
        else platform::OpenLink(launcher::kDiscordLink);
        break;
      case launcher::AppAction::OpenLink:
        openLink(result.link);
        break;
      case launcher::AppAction::Server:
        if (account) {
          account->Do(result.server);
        }
        break;
      case launcher::AppAction::None: break;
    }

    // What is chosen in the lobby, for the others in the party.
    launcher::EventLobbyScreen& lobby = app.LobbyUi();
    if (online::Party* party = partyLink.Get(); party && app.LobbyOpen() && lobby.Kind() == launcher::LobbyKind::Online && lobby.CurrentGame()) {
      if (partyScripted) {
        // With --keys too, those can choose something else once the lobby is there.
        constexpr int kPicks = 120;  // frames
        const bool picks = opt.keys.empty() || frame < kPicks;
        if (picks) lobby.PickCharacter(opt.onlineRider);
        if (picks && party->IsHost()) lobby.PickGame(GameToPlay(opt)), lobby.SetEventType(opt.onlineEvent), lobby.PickMap(opt.onlineCourse);
        lobby.SetReady(lobby.CanPlay());
      }
      // What the winner says is next, and at the start what the votes came to.
      online::PartyVote vote;
      if (startAsked && party->IsHost() && lobby.Votes()) {
        const u32 chance = std::random_device{}();
        vote = party->CountVotes([&](const online::PartyPick& p) { return lobby.HasMap(app::PickOf(p)); }, chance);
        launcher::PartyPick won;
        if (const auto* play = vote.plays.Won()) won.gameId = play->id;
        if (const auto* course = vote.courses.Won()) {
          const launcher::PartyPick at = app::PickOf(online::PartyPick{{}, course->id, course->kind});
          won.courseId = at.courseId, won.event = at.event;
        }
        lobby.TakeVotes(won, std::random_device{}());
      } else if (party->IsHost()) {
        if (const auto next = party->Next([&](const online::PartyPick& p) { return lobby.Has(app::PickOf(p)); })) lobby.TakePick(app::PickOf(*next));
      }
      party->SetPick(lobby.Turn(), app::PickOf(lobby.Pick()));
      if (lobbyWas && party->Keeps()) {
        app::LobbyWish now = app::WishOf(lobby);
        online::RoomWish wish;
        if (now.event != lobbyWas->event) wish.event = std::move(now.event);
        if (now.room != lobbyWas->room) {
          if (now.room.listed == lobbyWas->room.listed) now.room.listed = online::Listed::Unknown;  // it may not be known here
          wish.room = std::move(now.room);
        }
        if (wish.event || wish.room) party->Wish(std::move(wish));
      }
      const online::EventRules rules = app::RulesOf(lobby.Settings().type, {});
      const int opponents = !online::HasComputers(rules.kind) ? 0 : partyScripted ? opt.onlineOpponents : lobby.Opponents();
      const online::PartyEvent event{lobby.CurrentGame()->id, lobby.MapContentId(), online::WriteChoices(partyScripted ? opt.onlineChoices : lobby.Choices()),
                                     rules.kind, static_cast<u8>(std::clamp(opponents, 0, static_cast<int>(online::Party::kMostComputers))), rules.mirrored};
      if (!startAsked) party->SetEvent(event);
      const online::PartyMember* const host = party->Find(party->Me());  // a room without a name is called after them
      party->SetRoom({.most = static_cast<u8>(lobby.Room().most), .open = lobby.Room().open, .toFinish = static_cast<u16>(lobby.Room().toFinish), .nextPlay = static_cast<online::NextPick>(lobby.Room().nextGame), .nextCourse = static_cast<online::NextPick>(lobby.Room().nextMap), .chat = lobby.Room().chat, .name = lobby.Room().name.empty() && host ? app::OwnRoomName(host->name) : lobby.Room().name});
      // The host's computer riders: characters of the game that is played, in an order of chance for each course.
      const std::string chosen = lobby.CurrentGame()->id + " " + lobby.MapContentId();
      if (static std::string shuffledFor; party->IsHost() && shuffledFor != chosen) {
        shuffledFor = chosen;
        const auto riders = onlineRiders.find(lobby.CurrentGame()->id);
        std::vector<std::string> characters = riders != onlineRiders.end() ? riders->second : std::vector<std::string>{};
        std::mt19937 chance(partyScripted ? 1u : std::random_device{}());
        std::shuffle(characters.begin(), characters.end(), chance);
        party->SetComputers(std::move(characters));
      }
      // In a room on the server that this player made they are its, for whichever game the room comes to, and others in each event.
      if (partyView.ridesComputers) {
        static std::map<std::string, std::vector<std::string>> shuffled;
        if (static std::optional<u32> shuffledIn; shuffledIn != party->Turn()) {
          shuffledIn = party->Turn();
          shuffled = onlineRiders;
          std::mt19937 chance{std::random_device{}()};
          for (auto& [play, riders] : shuffled) std::shuffle(riders.begin(), riders.end(), chance);
        }
        online::Party::Offers offers;
        for (const auto& [play, riders] : shuffled) {
          offers[play] = {riders.begin(), riders.begin() + static_cast<std::ptrdiff_t>(std::min(riders.size(), static_cast<size_t>(std::max(lobby.Settings().opponents, 0))))};
        }
        party->OfferComputers(std::move(offers));
      }
      std::vector<std::string> plays;
      for (const launcher::LobbyGame& g : lobby.Content().games) plays.push_back(g.id);
      party->SetPlays(std::move(plays));
      party->SetMine(lobby.CharacterContentId(0), outfitOf(lobby.CharacterContentId(0)), lobby.Ready(), lobby.CanPlay());
      if (startAsked) party->Start(*startAsked, event, std::move(vote));
      if (partyScripted && party->IsHost() && static_cast<int>(party->Members().size()) >= opt.onlineHost) party->Start();
    }

    startAsked.reset();

    ++frame;
    // VSync already holds Match display; a limit as well would beat against it.
    const bool displayPaces = current.graphics.frameLimit == 0 && current.graphics.vsync && !opt.background;
    const double beforeLimit = platform::NowSeconds();
    LimitFrameRate(frameStart, opt.backend == rhi::Backend::Null ? 60 : displayPaces ? 0 : wantedRate());
    menuPicture.limit = platform::NowSeconds() - beforeLimit;
  }

  app.SaveIfChanged();
  // Closed before that moment was over, which is no fault of the new version.
  if (g_updated.what == install::UpdateStart::New && picturesShown > 0) install::ConfirmUpdate(app::Updater::FolderOf(platform::GetExecutablePath()));
  return exitCode;
}

}  // namespace

int main(int argc, char** argv) {
  std::vector<std::string> args = platform::CommandLineArguments(argc, argv);
  // Asked by an older version before it makes way for this one: that it starts here, and is what it was said to be.
  if (constexpr std::string_view kAsked = "--is-version="; args.size() == 1 && args[0].starts_with(kAsked)) return args[0].substr(kAsked.size()) == kVersionNumber ? 0 : 3;
  // Started by hand with options, it says what it does in a console. --select alone is from RestartLauncher.
  const bool byHand = std::any_of(args.begin(), args.end(), [](const std::string& a) { return !a.starts_with("--select="); });
  const bool background = std::find(args.begin(), args.end(), "--background") != args.end();
  const bool quiet = background || platform::StartedByRecompLauncher() || std::find(args.begin(), args.end(), "--prepare") != args.end();
  if (byHand) platform::UseConsole(!quiet);
  Options opt;
  if (!ParseOptions(std::move(args), opt)) return 2;
  if (opt.logDetails) log::SetMinLevel(log::Level::Detail);
  log::SetCopy(KeepLogLine);
  WatchForCrashes(opt);
  if (opt.log) StartLogFile(opt);
  if (opt.prepare) {
    return install::Prepare(LibraryPath(opt), Importers(), opt.discs, [](const std::string& line) {
      std::printf("%s\n", line.c_str());
      std::fflush(stdout);
    });
  }
  const std::string program = platform::GetExecutablePath();
  g_updated = install::StartAfterUpdate(app::Updater::FolderOf(program), kVersionNumber);
  if (g_updated.what == install::UpdateStart::GoBack) return platform::StartProcess(program, ArgsToStartAgain(opt)) ? 0 : 1;
  if (opt.room || opt.admin) {
    const ServerPlace server = OfficialServer(opt);
    const std::string folder = opt.savesPath.empty() ? platform::GetUserDataPath() : opt.savesPath;
    const app::OwnRoom own{.server = server.address, .thisMachine = server.here, .session = platform::JoinPath(folder, "account.dat"), .build = kBuildKey};
    return opt.admin ? app::RunAdmin(own, opt.adminLine, opt.adminYes) : app::RunOwnRoom(own, opt.roomArgs);
  }
  log::Debug("Startup: windows and input");
  if (!platform::Init(opt.log, !opt.background)) return CantStart(opt, "The system gives it no window or input.");
  const int code = Run(opt);
  platform::Shutdown();
  if (g_startAgain) platform::StartProcess(program, ArgsToStartAgain(opt));
  log::SetCopy(nullptr);
  return code;
}
