#pragma once

#include "ssx/launcher/mod_library.h"
#include "ssx/platform/input.h"
#include "ssx/platform/window.h"

#include <array>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::launcher {

// Launcher-wide settings. Per-game settings are specific to each game and come with its module.

// Menu actions that can be rebound on the keyboard.
enum class MenuAction : int { Up, Down, Left, Right, Confirm, Back, Count };
inline constexpr int kMenuActionCount = static_cast<int>(MenuAction::Count);
const char* MenuActionId(MenuAction action);     // "up", "confirm", ... (settings file)
const char* MenuActionLabel(MenuAction action);  // "Menu up", "Confirm", ... (UI)

// Allowed values for option-style settings. Anything else in a settings file snaps to these.
inline constexpr int kUnlimitedFrameRate = -1;  // games draw as fast as they can, VSync or not; menus keep the display's rate
inline constexpr std::array<int, 9> kFrameLimits = {0, 30, 60, 90, 120, 144, 165, 240, kUnlimitedFrameRate};  // 0 = the display's own rate
inline constexpr std::array<int, 5> kUiScales = {75, 90, 100, 110, 125};              // percent

inline constexpr std::array<int, 5> kAnisotropies = {1, 2, 4, 8, 16};
inline constexpr std::array<int, 8> kRenderScales = {0, 1, 2, 3, 4, 5, 6, 8};          // times a game's own resolution; 0 = as fine as it is shown

inline constexpr int kLeastBrightness = 50, kMostBrightness = 150;

struct GraphicsSettings {
  // SDL_GPU driver: "vulkan", "direct3d12", "metal", or empty for automatic. Applies at the next start.
  std::string gpuDriver;
  bool vsync = true;
  int frameLimit = 0;  // frames per second, for the launcher and its games; 0 = the display's rate; one of kFrameLimits
  int uiScale = 100;   // percent; one of kUiScales
  bool showFps = false;
  int anisotropy = 1;   // samples along a texture seen at an angle, in games and SSX Online; 1 = none; one of kAnisotropies
  int renderScale = 0;  // a running game's picture is drawn this many times its own size, 0 = as many as the display shows; one of kRenderScales
  int brightness = 100;  // percent, kLeastBrightness to kMostBrightness, of the picture of games and SSX Online; 100 = as it is
  int sharpness = 0;     // percent; the same picture's edges made clearer; 0 = as it is
  bool operator==(const GraphicsSettings&) const = default;
};

// Screen shapes the picture can be drawn in, with black bars filling the rest of the window.
struct AspectRatioPreset {
  const char* id;     // settings file value, e.g. "4:3"
  const char* label;  // shown to the player
  float ratio;        // width / height; 0 = fill the window
};
inline constexpr std::array<AspectRatioPreset, 8> kAspectRatios = {{
    {"fill", "Fill window", 0.0f},
    {"4:3", "4:3", 4.0f / 3.0f},
    {"5:4", "5:4", 5.0f / 4.0f},
    {"3:2", "3:2", 3.0f / 2.0f},
    {"16:10", "16:10", 16.0f / 10.0f},
    {"16:9", "16:9", 16.0f / 9.0f},
    {"21:9", "21:9 ultrawide", 64.0f / 27.0f},   // marketed as 21:9; real panels are 64:27 (2560x1080)
    {"32:9", "32:9 super ultrawide", 32.0f / 9.0f},
}};
// Ratio for a preset id (0 = fill). Unknown ids fill.
float AspectRatioValue(std::string_view id);

struct DisplaySettings {
  platform::WindowMode mode = platform::WindowMode::Borderless;
  std::string aspectRatio = "fill";  // one of kAspectRatios[].id
  int width = 1600;  // windowed size, or the exclusive fullscreen resolution
  int height = 900;
  bool operator==(const DisplaySettings&) const = default;
};

// Volumes are percentages. Master is for everything. The others are for a launcher style's menu music and sounds, for SSX
// Online, and for games that ask for them (the host API's sound_volume).
struct AudioSettings {
  int master = 80;
  int music = 70;
  int effects = 80;
  int voice = 80;
  bool muteLauncherMusic = false;  // no music behind the launcher's own screens; its menu sounds and the games keep theirs
  bool muteLobby = false;          // nothing is heard of the room an online party waits in
  bool muteInBackground = true;
  bool operator==(const AudioSettings&) const = default;
};

// Whose buttons the games' prompts show. In the order of render::ButtonSet; the first is each game's own pictures.
struct ButtonPromptPreset {
  const char* id;     // settings file value
  const char* label;  // shown to the player
};
inline constexpr std::array<ButtonPromptPreset, 6> kButtonPrompts = {{
    {"original", "Original"},
    {"playstation", "PlayStation"},
    {"xbox", "Xbox"},
    {"switch", "Switch"},
    {"gamecube", "GameCube"},
    {"keyboard", "Keyboard and mouse"},
}};
// Place in kButtonPrompts of an id; unknown ones are the original's.
int ButtonPromptIndex(std::string_view id);

// 133 is what the PCSX2 emulator does at first (Pad::DEFAULT_STICK_SCALE), and what many know the games by.
inline constexpr std::array<int, 6> kStickSensitivities = {100, 110, 120, 133, 140, 150};

struct ControlSettings {
  int stickDeadzone = 20;          // percent of full stick travel ignored around the centre
  int stickSensitivity = 100;      // percent of a stick's way that games get, of kStickSensitivities
  bool swapConfirmBack = false;    // gamepad: East confirms, South goes back (Nintendo layout)
  std::string buttonPrompts = "original";  // one of kButtonPrompts[].id
  bool inBackground = true;        // controllers play a running game while another window has the focus; never the launcher's menus
  bool touchControls = true;       // a controller on the touch screen in games, for whoever has no other
  std::array<platform::Key, kMenuActionCount> menuKeys = DefaultMenuKeys();
  bool operator==(const ControlSettings&) const = default;

  static constexpr std::array<platform::Key, kMenuActionCount> DefaultMenuKeys() {
    return {platform::Key::Up, platform::Key::Down, platform::Key::Left,
            platform::Key::Right, platform::Key::Enter, platform::Key::Escape};
  }
  platform::Key KeyFor(MenuAction a) const { return menuKeys[static_cast<size_t>(a)]; }
};

// Stand-in identity for SSX Online until a login system replaces it.
inline constexpr size_t kUsernameMaxChars = 16;
inline constexpr std::array<int, 4> kRenderDistances{1, 2, 4, 8};
inline constexpr int kFewestRoomPlayers = 2, kMostRoomPlayers = 32, kUsualRoomPlayers = 6;  // Direct Connect: as many as online::Party::kMostPlayers
inline constexpr int kMostServerPlayers = 6, kMostAdminPlayers = 32;  // on the official server, and in rooms of those whom it lets look after them
inline constexpr size_t kRoomNameMaxChars = 24;
// Who chooses what a party plays next, for the game and the map each: its host, whoever won the last race, or all of them by vote.
enum class NextEvent { Host, Winner, Vote, VoteRandom, Count };
inline constexpr std::array<int, 5> kFinishTimes{30, 60, 120, 180, 300};

inline constexpr int kMostOpponents = 128;  // computer riders in Single Event
inline constexpr int kLeastFieldOfView = 70, kMostFieldOfView = 150;
struct OnlineSettings {
  std::string username;  // empty = not set; see SanitizeUsername
  std::string joinAddress;  // the last one joined; see SanitizeAddress
  std::string character;    // whom the player chose last in a lobby, by content id; empty = nobody yet
  // The event started last, to go back to: the played game, the course by content id, the kind of event (such as "race"),
  // and how many computer riders. Empty: none yet.
  struct LastEvent {
    std::string game, course, event;
    int opponents = 5;  // up to kMostOpponents
    bool operator==(const LastEvent&) const = default;
  } last;
  // What each character wears, by their content id, as their game writes it. Those in their usual clothes aren't here.
  std::map<std::string, std::string> outfits;
  int renderDistance = 2;          // how many times as far as the course's own game sees: one of kRenderDistances
  int fieldOfView = 100;           // how much of the course is seen, in percent of what the played game shows
  bool fullRiderDetail = true;     // riders keep their finest model at any distance; else they get simpler as their game has it
  bool namesShowThrough = true;    // riders' names can be seen through what is in front of them
  bool metricSpeed = false;        // speeds in km/h, else in mph
  bool sideBySide = false;         // two players on one screen are left and right, else one above the other
  bool chat = true;                // what players of a party say to each other is shown in its lobby, and this one can say something
  bool vibration = true;           // the controller shakes as the played game has it
  bool ghost = true;               // a single event is raced against an earlier run
  enum { kShareOff, kShareAsk, kShareOn };
  int shareOutfits = kShareAsk;    // the outfits from mods, with players of a party who share theirs (ADR 0010)
  int sendRuns = kShareAsk;        // the best runs, to the official server's leaderboards; asked once signed in, or after the first one
  bool joinDirect = false;         // rooms on players' own machines are joined without asking again, though both see each other's address
  bool goOnWithoutHost = false;    // a party goes on when its host leaves, among those who have this on and so get to know each other's address
  // The parties this player hosts: how many fit in, and how many seconds the others have once somebody has finished, one of
  // kFinishTimes.
  int roomPlayers = kUsualRoomPlayers;
  int roomFinish = 60;
  NextEvent roomNextGame = NextEvent::Host, roomNextMap = NextEvent::Host;
  bool roomChat = true;            // those in them can write to each other
  std::string roomName;            // empty: none; see SanitizeRoomName
  bool roomPublic = false;         // others find them in the list of rooms
  bool operator==(const OnlineSettings&) const = default;
};

// Whether an outfit and whose it is can be in the settings file: printable, without spaces, and not endless.
inline constexpr size_t kOutfitMaxChars = 800;
bool IsOutfit(std::string_view characterId, std::string_view outfit);
bool IsCharacterId(std::string_view characterId);

// Keeps letters, digits, spaces and _ - . (any script), trims and collapses spaces, and
// cuts to kUsernameMaxChars characters.
std::string SanitizeUsername(std::string_view name);
std::string SanitizeRoomName(std::string_view name);  // likewise

// What can be in a machine's address: ASCII letters, digits, dots, hyphens and a colon before the port.
inline constexpr size_t kAddressMaxChars = 64;
std::string SanitizeAddress(std::string_view address);

// Values of the options each game's module offers (GameOption), keyed "<game id>.<option
// key>": "true"/"false" for on/off options, a choice id for the others. Only options the
// player changed are stored; the rest use the game's default. Kept even for games not
// installed, so reinstalling keeps them.
using GameOptionValues = std::map<std::string, std::string>;
std::string GameOptionText(const GameOptionValues& values, std::string_view gameId, std::string_view key, std::string_view defaultValue);
void SetGameOptionText(GameOptionValues& values, std::string_view gameId, std::string_view key, std::string_view value);
bool GameOptionValue(const GameOptionValues& values, std::string_view gameId, std::string_view key, bool defaultValue);
void SetGameOptionValue(GameOptionValues& values, std::string_view gameId, std::string_view key, bool value);
// Game ids, option keys and choice ids: lowercase letters, digits and '_'.
bool IsGameOptionKey(std::string_view key);

struct Settings {
  std::string launcherStyle = "last_game";  // the launcher's look: kDefaultStyle, kLastGameStyle or a game's id (ssx/launcher/style.h)
  bool matchOnlineGame = true;             // SSX Online's menus look like the game picked there instead, if that has a look
  bool showVersion = true;                 // the version and commit in the corner of the launcher's screens
  bool debugLog = false;                   // every run writes a log file
  static constexpr int kDiscordJoinOff = 0, kDiscordJoinAsk = 1, kDiscordJoinFriends = 2;
  int discordJoin = kDiscordJoinAsk;      // who can join a party there that this player hosts on the official server
  bool discordActivity = true;             // Discord shows on the player's profile what they play
  std::vector<std::string> closedCategories;  // of the settings pages, closed by the player: SettingsScreen::CategoryKey
  std::string lastGame;                    // id of the game launched last, not SSX Online; empty: none yet
  GraphicsSettings graphics;
  DisplaySettings display;
  AudioSettings audio;
  ControlSettings controls;
  OnlineSettings online;
  GameOptionValues gameOptions;
  ModChoices mods;  // the mods of each game, in order, and which are on
  bool operator==(const Settings&) const = default;
};

// Clamps every value into its allowed range and snaps option values to their lists.
void Sanitize(Settings& settings);

// Player-facing name of a GPU driver id: "Vulkan", "Direct3D 12", "Metal", "Automatic" for empty.
const char* GpuDriverLabel(std::string_view driver);

// Plain-text "key = value" format, one setting per line, '#' comments. Unknown keys are
// ignored and bad values fall back to defaults, so old or hand-edited files never break
// the launcher. `warnings` (optional) collects what was ignored.
std::string SerializeSettings(const Settings& settings);
Settings ParseSettings(std::string_view text, std::vector<std::string>* warnings = nullptr);

// File helpers. Load returns defaults (and false) when the file is missing or unreadable.
bool LoadSettingsFile(const std::string& path, Settings& out);
bool SaveSettingsFile(const std::string& path, const Settings& settings);

}  // namespace ssx::launcher
