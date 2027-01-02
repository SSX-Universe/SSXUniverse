#include "ssx/launcher/settings.h"

#include "ssx/core/log.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <format>

namespace ssx::launcher {
namespace {

constexpr int kFormatVersion = 1;

struct ActionNames {
  const char* id;
  const char* label;
};
constexpr std::array<ActionNames, kMenuActionCount> kActionNames = {{
    {"up", "Menu up"},
    {"down", "Menu down"},
    {"left", "Menu left"},
    {"right", "Menu right"},
    {"confirm", "Confirm"},
    {"back", "Back"},
}};

const char* WindowModeId(platform::WindowMode mode) {
  switch (mode) {
    case platform::WindowMode::Windowed: return "windowed";
    case platform::WindowMode::Borderless: return "borderless";
    case platform::WindowMode::Fullscreen: return "fullscreen";
  }
  return "windowed";
}

bool ParseWindowMode(std::string_view v, platform::WindowMode& out) {
  if (v == "windowed") out = platform::WindowMode::Windowed;
  else if (v == "borderless") out = platform::WindowMode::Borderless;
  else if (v == "fullscreen") out = platform::WindowMode::Fullscreen;
  else return false;
  return true;
}

bool ParseInt(std::string_view v, int& out) {
  int value = 0;
  const auto [ptr, ec] = std::from_chars(v.data(), v.data() + v.size(), value);
  if (ec != std::errc() || ptr != v.data() + v.size()) return false;
  out = value;
  return true;
}

bool ParseBool(std::string_view v, bool& out) {
  if (v == "true" || v == "1" || v == "on") out = true;
  else if (v == "false" || v == "0" || v == "off") out = false;
  else return false;
  return true;
}

std::string_view Trim(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
  return s;
}

template <size_t N>
int Nearest(const std::array<int, N>& options, int value) {
  int best = options[0];
  for (int o : options) {
    if (std::abs(o - value) < std::abs(best - value)) best = o;
  }
  return best;
}

}  // namespace

std::string SanitizeAddress(std::string_view address) {
  std::string out;
  for (const char c : address) {
    const bool fits = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == ':' || c == '-';
    if (fits && out.size() < kAddressMaxChars) out += c;
  }
  return out;
}

static std::string SanitizeName(std::string_view name, size_t maxChars) {
  std::string out;
  size_t chars = 0;
  bool pendingSpace = false;
  for (size_t i = 0; i < name.size() && chars < maxChars;) {
    const unsigned char lead = static_cast<unsigned char>(name[i]);
    size_t len = 1;
    if (lead >= 0xF0) len = 4;
    else if (lead >= 0xE0) len = 3;
    else if (lead >= 0xC0) len = 2;
    len = std::min(len, name.size() - i);
    if (lead == ' ' || lead == '\t') {
      pendingSpace = !out.empty();
    } else {
      // ASCII: letters, digits and _ - . only. Non-ASCII letters (other scripts) are kept;
      // control characters never get this far.
      const bool ascii = lead < 0x80;
      const bool allowed = !ascii || std::isalnum(lead) || lead == '_' || lead == '-' || lead == '.';
      if (allowed && (ascii || len > 1)) {
        if (pendingSpace && chars + 1 < maxChars) {
          out.push_back(' ');
          ++chars;
        }
        pendingSpace = false;
        out.append(name, i, len);
        ++chars;
      }
    }
    i += len;
  }
  return out;
}

std::string SanitizeUsername(std::string_view name) { return SanitizeName(name, kUsernameMaxChars); }
std::string SanitizeRoomName(std::string_view name) { return SanitizeName(name, kRoomNameMaxChars); }

const char* MenuActionId(MenuAction a) { return kActionNames[static_cast<size_t>(a)].id; }
const char* MenuActionLabel(MenuAction a) { return kActionNames[static_cast<size_t>(a)].label; }

int ButtonPromptIndex(std::string_view id) {
  for (size_t i = 0; i < kButtonPrompts.size(); ++i) {
    if (id == kButtonPrompts[i].id) return static_cast<int>(i);
  }
  return 0;
}

float AspectRatioValue(std::string_view id) {
  for (const AspectRatioPreset& p : kAspectRatios) {
    if (id == p.id) return p.ratio;
  }
  return 0.0f;
}

const char* GpuDriverLabel(std::string_view driver) {
  if (driver.empty()) return "Automatic";
  if (driver == "vulkan") return "Vulkan";
  if (driver == "direct3d12") return "Direct3D 12";
  if (driver == "metal") return "Metal";
  return "Unknown";
}

static bool IsPlain(std::string_view text, size_t most) {
  return !text.empty() && text.size() <= most && std::all_of(text.begin(), text.end(), [](char c) { return c > ' ' && c < 0x7F; });
}

bool IsCharacterId(std::string_view characterId) {
  constexpr size_t kIdMaxChars = 200;
  return IsPlain(characterId, kIdMaxChars) && characterId.find('=') == std::string_view::npos;
}

bool IsOutfit(std::string_view characterId, std::string_view outfit) { return IsCharacterId(characterId) && IsPlain(outfit, kOutfitMaxChars); }

void Sanitize(Settings& s) {
  if (s.graphics.gpuDriver != "vulkan" && s.graphics.gpuDriver != "direct3d12" && s.graphics.gpuDriver != "metal") {
    s.graphics.gpuDriver.clear();
  }
  if (std::find(kFrameLimits.begin(), kFrameLimits.end(), s.graphics.frameLimit) == kFrameLimits.end()) {
    s.graphics.frameLimit = s.graphics.frameLimit <= 0 ? 0 : Nearest(kFrameLimits, s.graphics.frameLimit);
  }
  s.graphics.uiScale = Nearest(kUiScales, s.graphics.uiScale);
  s.graphics.anisotropy = Nearest(kAnisotropies, s.graphics.anisotropy);
  s.graphics.renderScale = Nearest(kRenderScales, s.graphics.renderScale);
  s.graphics.brightness = std::clamp(s.graphics.brightness, kLeastBrightness, kMostBrightness);
  s.graphics.sharpness = std::clamp(s.graphics.sharpness, 0, 100);

  s.display.width = std::clamp(s.display.width, 640, 16384);
  s.controls.stickSensitivity = Nearest(kStickSensitivities, s.controls.stickSensitivity);
  s.controls.buttonPrompts = kButtonPrompts[static_cast<size_t>(ButtonPromptIndex(s.controls.buttonPrompts))].id;
  if (std::none_of(kAspectRatios.begin(), kAspectRatios.end(), [&](const AspectRatioPreset& p) { return s.display.aspectRatio == p.id; })) {
    s.display.aspectRatio = "fill";
  }
  s.display.height = std::clamp(s.display.height, 360, 16384);

  for (int* v : {&s.audio.master, &s.audio.music, &s.audio.effects, &s.audio.voice}) *v = std::clamp(*v, 0, 100);

  s.controls.stickDeadzone = std::clamp(s.controls.stickDeadzone, 0, 50);
  s.online.username = SanitizeUsername(s.online.username);
  s.online.joinAddress = SanitizeAddress(s.online.joinAddress);
  if (!IsCharacterId(s.online.character)) s.online.character.clear();
  if (OnlineSettings::LastEvent& last = s.online.last; !IsGameOptionKey(last.game) || !IsCharacterId(last.course) || !IsGameOptionKey(last.event)) last = {};
  s.online.last.opponents = std::clamp(s.online.last.opponents, 0, kMostOpponents);
  s.online.renderDistance = Nearest(kRenderDistances, s.online.renderDistance);
  s.online.fieldOfView = std::clamp(s.online.fieldOfView, kLeastFieldOfView, kMostFieldOfView);
  s.online.roomPlayers = std::clamp(s.online.roomPlayers, kFewestRoomPlayers, kMostRoomPlayers);
  s.online.roomFinish = Nearest(kFinishTimes, s.online.roomFinish);
  for (NextEvent* next : {&s.online.roomNextGame, &s.online.roomNextMap}) *next = static_cast<NextEvent>(std::clamp(static_cast<int>(*next), 0, static_cast<int>(NextEvent::Count) - 1));
  s.online.roomName = SanitizeRoomName(s.online.roomName);
  s.discordJoin = std::clamp<int>(s.discordJoin, Settings::kDiscordJoinOff, Settings::kDiscordJoinFriends);
  s.online.sendRuns = std::clamp<int>(s.online.sendRuns, OnlineSettings::kShareOff, OnlineSettings::kShareOn);
  s.online.shareOutfits = std::clamp<int>(s.online.shareOutfits, OnlineSettings::kShareOff, OnlineSettings::kShareOn);
  std::erase_if(s.online.outfits, [](const auto& o) { return !IsOutfit(o.first, o.second); });

  const auto defaults = ControlSettings::DefaultMenuKeys();
  for (size_t i = 0; i < s.controls.menuKeys.size(); ++i) {
    if (s.controls.menuKeys[i] == platform::Key::Unknown) s.controls.menuKeys[i] = defaults[i];
  }

}

bool IsGameOptionKey(std::string_view key) {
  return !key.empty() && std::all_of(key.begin(), key.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

std::string GameOptionText(const GameOptionValues& values, std::string_view gameId, std::string_view key, std::string_view defaultValue) {
  const auto it = values.find(std::format("{}.{}", gameId, key));
  return it == values.end() ? std::string(defaultValue) : it->second;
}

void SetGameOptionText(GameOptionValues& values, std::string_view gameId, std::string_view key, std::string_view value) {
  values[std::format("{}.{}", gameId, key)] = std::string(value);
}

bool GameOptionValue(const GameOptionValues& values, std::string_view gameId, std::string_view key, bool defaultValue) {
  return GameOptionText(values, gameId, key, defaultValue ? "true" : "false") == "true";
}

void SetGameOptionValue(GameOptionValues& values, std::string_view gameId, std::string_view key, bool value) {
  SetGameOptionText(values, gameId, key, value ? "true" : "false");
}

std::string SerializeSettings(const Settings& s) {
  std::string out;
  out += "# SSX Universe launcher settings. Safe to edit; unknown or invalid lines are ignored.\n";
  out += std::format("version = {}\n\n", kFormatVersion);

  out += std::format("graphics.gpu_driver = {}\n", s.graphics.gpuDriver.empty() ? "auto" : s.graphics.gpuDriver);
  out += std::format("graphics.vsync = {}\n", s.graphics.vsync);
  out += std::format("graphics.frame_limit = {}\n", s.graphics.frameLimit);
  out += std::format("graphics.ui_scale = {}\n", s.graphics.uiScale);
  out += std::format("graphics.show_fps = {}\n", s.graphics.showFps);
  out += std::format("graphics.texture_filtering = {}\n", s.graphics.anisotropy);
  out += std::format("graphics.game_resolution = {}\n", s.graphics.renderScale);
  out += std::format("graphics.brightness = {}\n", s.graphics.brightness);
  out += std::format("graphics.sharpness = {}\n\n", s.graphics.sharpness);

  out += std::format("display.mode = {}\n", WindowModeId(s.display.mode));
  out += std::format("display.width = {}\n", s.display.width);
  out += std::format("display.height = {}\n", s.display.height);
  out += std::format("display.aspect_ratio = {}\n", s.display.aspectRatio);
  out += std::format("launcher.style = {}\n", s.launcherStyle);
  out += std::format("launcher.match_online_game = {}\n", s.matchOnlineGame);
  out += std::format("launcher.show_version = {}\n", s.showVersion);
  if (!s.closedCategories.empty()) {
    out += "launcher.closed_categories =";
    for (const std::string& c : s.closedCategories) out += std::format("{} {}", &c == &s.closedCategories.front() ? "" : ",", c);
    out += "\n";
  }
  out += std::format("launcher.debug_log = {}\n", s.debugLog);
  out += std::format("launcher.discord_activity = {}\n", s.discordActivity);
  out += std::format("launcher.discord_join = {}\n", s.discordJoin);
  if (!s.lastGame.empty()) out += std::format("launcher.last_game = {}\n", s.lastGame);
  out += '\n';

  out += std::format("audio.master = {}\n", s.audio.master);
  out += std::format("audio.music = {}\n", s.audio.music);
  out += std::format("audio.effects = {}\n", s.audio.effects);
  out += std::format("audio.voice = {}\n", s.audio.voice);
  out += std::format("audio.mute_launcher_music = {}\n", s.audio.muteLauncherMusic);
  out += std::format("audio.mute_lobby = {}\n", s.audio.muteLobby);
  out += std::format("audio.mute_in_background = {}\n\n", s.audio.muteInBackground);

  out += std::format("controls.stick_deadzone = {}\n", s.controls.stickDeadzone);
  out += std::format("controls.stick_sensitivity = {}\n", s.controls.stickSensitivity);
  out += std::format("controls.swap_confirm_back = {}\n", s.controls.swapConfirmBack);
  out += std::format("controls.button_prompts = {}\n", s.controls.buttonPrompts);
  out += std::format("controls.in_background = {}\n", s.controls.inBackground);
  out += std::format("controls.touch_controls = {}\n", s.controls.touchControls);
  for (int i = 0; i < kMenuActionCount; ++i) {
    const auto a = static_cast<MenuAction>(i);
    out += std::format("controls.key.{} = {}\n", MenuActionId(a), platform::KeyId(s.controls.KeyFor(a)));
  }
  out += std::format("\nonline.username = {}\n", s.online.username);
  out += std::format("online.join_address = {}\n", s.online.joinAddress);
  out += std::format("online.character = {}\n", s.online.character);
  if (const OnlineSettings::LastEvent& last = s.online.last; !last.game.empty()) {
    out += std::format("online.last_game = {}\nonline.last_course = {}\nonline.last_event = {}\nonline.last_opponents = {}\n", last.game, last.course, last.event, last.opponents);
  }
  out += std::format("online.draw_distance = {}\n", s.online.renderDistance);
  out += std::format("online.field_of_view = {}\n", s.online.fieldOfView);
  out += std::format("online.full_rider_detail = {}\n", s.online.fullRiderDetail);
  out += std::format("online.names_show_through = {}\n", s.online.namesShowThrough);
  out += std::format("online.metric_speed = {}\n", s.online.metricSpeed);
  out += std::format("online.side_by_side = {}\n", s.online.sideBySide);
  out += std::format("online.chat = {}\n", s.online.chat);
  out += std::format("online.send_runs = {}\n", s.online.sendRuns);
  out += std::format("online.share_outfits = {}\n", s.online.shareOutfits);
  out += std::format("online.join_direct = {}\n", s.online.joinDirect);
  out += std::format("online.go_on_without_host = {}\n", s.online.goOnWithoutHost);
  out += std::format("online.room_players = {}\nonline.room_finish = {}\n", s.online.roomPlayers, s.online.roomFinish);
  out += std::format("online.room_next_game = {}\nonline.room_next_map = {}\nonline.room_chat = {}\nonline.room_name = {}\n", static_cast<int>(s.online.roomNextGame), static_cast<int>(s.online.roomNextMap), s.online.roomChat, s.online.roomName);
  out += std::format("online.room_public = {}\n", s.online.roomPublic);
  out += std::format("online.ghost = {}\n", s.online.ghost);
  out += std::format("online.vibration = {}\n", s.online.vibration);
  for (const auto& [who, outfit] : s.online.outfits) out += std::format("outfit.{} = {}\n", who, outfit);
  if (!s.gameOptions.empty()) out += "\n";
  for (const auto& [key, value] : s.gameOptions) out += std::format("game.{} = {}\n", key, value);
  if (!s.mods.empty()) out += "\n";
  for (const auto& [game, mods] : s.mods) {
    // In the order they are used in, "+" on and "-" off.
    out += std::format("mods.{} =", game);
    for (const ModChoice& m : mods) out += std::format("{} {}{}", &m == &mods.front() ? "" : ",", m.enabled ? '+' : '-', m.id);
    out += '\n';
  }

  return out;
}

Settings ParseSettings(std::string_view text, std::vector<std::string>* warnings) {
  Settings s;
  if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);  // UTF-8 byte-order mark (Notepad, PowerShell)
  auto warn = [&](std::string msg) {
    if (warnings) warnings->push_back(std::move(msg));
  };

  size_t pos = 0;
  int lineNo = 0;
  while (pos <= text.size()) {
    const size_t end = std::min(text.find('\n', pos), text.size());
    const std::string_view line = Trim(text.substr(pos, end - pos));
    pos = end + 1;
    ++lineNo;
    if (line.empty() || line.front() == '#') continue;

    const size_t eq = line.find('=');
    if (eq == std::string_view::npos) {
      warn(std::format("line {}: no '='", lineNo));
      continue;
    }
    const std::string_view key = Trim(line.substr(0, eq));
    const std::string_view value = Trim(line.substr(eq + 1));

    bool ok = true;
    if (key == "version") {
      int v = 0;
      ok = ParseInt(value, v);
    } else if (key == "graphics.gpu_driver") {
      s.graphics.gpuDriver = value == "auto" ? std::string() : std::string(value);
      ok = value == "auto" || value == "vulkan" || value == "direct3d12" || value == "metal";
    } else if (key == "graphics.vsync") ok = ParseBool(value, s.graphics.vsync);
    else if (key == "graphics.frame_limit") ok = ParseInt(value, s.graphics.frameLimit);
    else if (key == "graphics.ui_scale") ok = ParseInt(value, s.graphics.uiScale);
    else if (key == "graphics.show_fps") ok = ParseBool(value, s.graphics.showFps);
    else if (key == "graphics.texture_filtering") ok = ParseInt(value, s.graphics.anisotropy);
    else if (key == "graphics.brightness") ok = ParseInt(value, s.graphics.brightness);
    else if (key == "graphics.sharpness") ok = ParseInt(value, s.graphics.sharpness);
    else if (key == "graphics.game_resolution") ok = ParseInt(value, s.graphics.renderScale);
    else if (key == "graphics.render_scale") {
      // From before there was Match display. 3 was what everybody had at first, so it isn't taken for a choice.
      int scale = 0;
      ok = ParseInt(value, scale);
      if (ok && scale > 0 && scale != 3) s.graphics.renderScale = scale;
    }
    else if (key == "launcher.show_version") ok = ParseBool(value, s.showVersion);
    else if (key == "launcher.closed_categories") {
      s.closedCategories.clear();
      for (std::string_view left = value; !left.empty();) {
        const size_t comma = left.find(',');
        std::string_view word = left.substr(0, comma);
        left = comma == std::string_view::npos ? std::string_view() : left.substr(comma + 1);
        while (word.starts_with(' ')) word.remove_prefix(1);
        while (word.ends_with(' ')) word.remove_suffix(1);
        const bool known = std::all_of(word.begin(), word.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.'; });
        if (!word.empty() && known && std::find(s.closedCategories.begin(), s.closedCategories.end(), word) == s.closedCategories.end()) s.closedCategories.emplace_back(word);
      }
    }
    else if (key == "launcher.debug_log") ok = ParseBool(value, s.debugLog);
    else if (key == "launcher.discord_activity") ok = ParseBool(value, s.discordActivity);
    else if (key == "launcher.discord_join") ok = ParseInt(value, s.discordJoin);
    else if (key == "display.mode") ok = ParseWindowMode(value, s.display.mode);
    else if (key == "display.width") ok = ParseInt(value, s.display.width);
    else if (key == "display.height") ok = ParseInt(value, s.display.height);
    else if (key == "display.aspect_ratio") {
      s.display.aspectRatio = std::string(value);
      ok = std::any_of(kAspectRatios.begin(), kAspectRatios.end(), [&](const AspectRatioPreset& p) { return value == p.id; });
    }
    else if (key == "launcher.style") {
      // A game's id or a folder of the player's own; one that isn't there (any more) shows the launcher's own look.
      ok = !value.empty() && value.size() <= 300;
      if (ok) s.launcherStyle = std::string(value);
    }
    else if (key == "launcher.match_online_game") ok = ParseBool(value, s.matchOnlineGame);
    else if (key == "launcher.last_game") {
      ok = IsGameOptionKey(value);
      if (ok) s.lastGame = std::string(value);
    }
    else if (key == "audio.master") ok = ParseInt(value, s.audio.master);
    else if (key == "audio.music") ok = ParseInt(value, s.audio.music);
    else if (key == "audio.effects") ok = ParseInt(value, s.audio.effects);
    else if (key == "audio.voice") ok = ParseInt(value, s.audio.voice);
    else if (key == "audio.mute_launcher_music") ok = ParseBool(value, s.audio.muteLauncherMusic);
    else if (key == "audio.mute_lobby") ok = ParseBool(value, s.audio.muteLobby);
    else if (key == "audio.mute_in_background") ok = ParseBool(value, s.audio.muteInBackground);
    else if (key == "controls.stick_deadzone") ok = ParseInt(value, s.controls.stickDeadzone);
    else if (key == "controls.stick_sensitivity") ok = ParseInt(value, s.controls.stickSensitivity);
    else if (key == "controls.swap_confirm_back") ok = ParseBool(value, s.controls.swapConfirmBack);
    else if (key == "controls.button_prompts") {
      s.controls.buttonPrompts = std::string(value);
      ok = std::any_of(kButtonPrompts.begin(), kButtonPrompts.end(), [&](const ButtonPromptPreset& p) { return value == p.id; });
    } else if (key == "controls.in_background") ok = ParseBool(value, s.controls.inBackground);
    else if (key == "controls.touch_controls") ok = ParseBool(value, s.controls.touchControls);
    else if (key == "online.username") s.online.username = std::string(value);
    else if (key == "online.join_address") s.online.joinAddress = std::string(value);
    else if (key == "online.character") s.online.character = std::string(value);
    else if (key == "online.last_game") s.online.last.game = std::string(value);
    else if (key == "online.last_course") s.online.last.course = std::string(value);
    else if (key == "online.last_event") s.online.last.event = std::string(value);
    else if (key == "online.last_opponents") ok = ParseInt(value, s.online.last.opponents);
    else if (key == "online.draw_distance") ok = ParseInt(value, s.online.renderDistance);
    else if (key == "online.render_distance") {  // up to 0.0.10, where it was written whether chosen or not, and 1 at first
      int had = 1;
      ok = ParseInt(value, had);
      if (ok && had > 1) s.online.renderDistance = had;
    }
    else if (key == "online.field_of_view") ok = ParseInt(value, s.online.fieldOfView);
    else if (key == "online.full_rider_detail") ok = ParseBool(value, s.online.fullRiderDetail);
    else if (key == "online.names_show_through") ok = ParseBool(value, s.online.namesShowThrough);
    else if (key == "online.vibration") ok = ParseBool(value, s.online.vibration);
    else if (key == "online.metric_speed") ok = ParseBool(value, s.online.metricSpeed);
    else if (key == "online.side_by_side") ok = ParseBool(value, s.online.sideBySide);
    else if (key == "online.send_runs") ok = ParseInt(value, s.online.sendRuns);
    else if (key == "online.share_outfits") ok = ParseInt(value, s.online.shareOutfits);
    else if (key == "online.room_players") ok = ParseInt(value, s.online.roomPlayers);
    else if (int next = 0; key == "online.room_next_game") ok = ParseInt(value, next), s.online.roomNextGame = static_cast<NextEvent>(next);
    else if (key == "online.room_next_map") ok = ParseInt(value, next), s.online.roomNextMap = static_cast<NextEvent>(next);
    else if (key == "online.room_next") ok = ParseInt(value, next), s.online.roomNextGame = s.online.roomNextMap = static_cast<NextEvent>(next);  // up to 0.0.10 it was one for both
    else if (key == "online.room_public") ok = ParseBool(value, s.online.roomPublic);
    else if (key == "online.room_name") s.online.roomName = value;
    else if (key == "online.room_finish") ok = ParseInt(value, s.online.roomFinish);
    else if (key == "online.join_direct") ok = ParseBool(value, s.online.joinDirect);
    else if (key == "online.room_chat") ok = ParseBool(value, s.online.roomChat);
    else if (key == "online.chat") ok = ParseBool(value, s.online.chat);
    else if (key == "online.go_on_without_host") ok = ParseBool(value, s.online.goOnWithoutHost);
    else if (key == "online.ghost") ok = ParseBool(value, s.online.ghost);
    else if (key.starts_with("outfit.")) {
      // outfit.<character's content id>
      ok = IsOutfit(key.substr(7), value);
      if (ok) s.online.outfits[std::string(key.substr(7))] = std::string(value);
    }
    else if (key.starts_with("game.")) {
      // game.<game id>.<option key>
      const std::string_view rest = key.substr(5);
      const size_t dot = rest.find('.');
      // The value is on/off, a choice id or a key's; whether the game still offers that choice is
      // checked where the option is shown, since the game's module may not be loaded here.
      bool v = false;
      ok = dot != std::string_view::npos && IsGameOptionKey(rest.substr(0, dot)) && IsGameOptionKey(rest.substr(dot + 1));
      if (ok && ParseBool(value, v)) s.gameOptions[std::string(rest)] = v ? "true" : "false";
      else if (ok && (IsGameOptionKey(value) || platform::KeyFromId(value) != platform::Key::Unknown)) s.gameOptions[std::string(rest)] = std::string(value);
      else ok = false;
    }
    else if (key.starts_with("mods.")) {
      ok = IsGameOptionKey(key.substr(5));
      std::vector<ModChoice> mods;
      for (size_t from = 0; ok && from < value.size();) {
        const size_t comma = std::min(value.find(',', from), value.size());
        const std::string_view word = Trim(value.substr(from, comma - from));
        from = comma + 1;
        const std::string_view id = word.empty() ? word : word.substr(1);
        const bool twice = std::any_of(mods.begin(), mods.end(), [&](const ModChoice& m) { return m.id == id; });
        if (!word.empty() && (word[0] == '+' || word[0] == '-') && IsModId(id) && !twice) mods.push_back({std::string(id), word[0] == '+'});
        else if (!word.empty()) warn(std::format("line {}: '{}' isn't a mod's id with + or -", lineNo, word));
      }
      if (ok && !mods.empty()) s.mods[std::string(key.substr(5))] = std::move(mods);
    }
    else if (key.starts_with("controls.key.")) {
      const std::string_view action = key.substr(13);
      ok = false;
      for (int i = 0; i < kMenuActionCount; ++i) {
        if (action == MenuActionId(static_cast<MenuAction>(i))) {
          const platform::Key k = platform::KeyFromId(value);
          if (k != platform::Key::Unknown) {
            s.controls.menuKeys[static_cast<size_t>(i)] = k;
            ok = true;
          }
        }
      }
    } else {
      warn(std::format("line {}: unknown setting '{}'", lineNo, key));
      continue;
    }
    if (!ok) warn(std::format("line {}: bad value '{}' for '{}'", lineNo, value, key));
  }

  Sanitize(s);
  return s;
}

bool LoadSettingsFile(const std::string& path, Settings& out) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(path, bytes)) {
    out = Settings{};
    return false;
  }
  std::vector<std::string> warnings;
  out = ParseSettings(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()), &warnings);
  for (const std::string& w : warnings) log::Warn("Settings {}: {}", path, w);
  return true;
}

bool SaveSettingsFile(const std::string& path, const Settings& settings) {
  if (!platform::WriteFile(path, SerializeSettings(settings))) {
    log::Error("Could not save settings to {}", path);
    return false;
  }
  return true;
}

}  // namespace ssx::launcher
