#include "ssx/platform/filesystem.h"
#include "ssx/core/math.h"
#include "ssx/launcher/settings.h"
#include "test_framework.h"

#include <cmath>

#include <filesystem>
#include <random>
using namespace ssx;
using namespace ssx::launcher;

SSX_TEST(SettingsRoundTripThroughText) {
  Settings s;
  s.graphics.vsync = false;
  s.graphics.gpuDriver = "direct3d12";
  s.graphics.frameLimit = 144;
  s.graphics.uiScale = 110;
  s.graphics.showFps = true;
  s.debugLog = true;
  s.graphics.anisotropy = 8;
  s.graphics.brightness = 130;
  s.graphics.sharpness = 40;
  s.display.mode = platform::WindowMode::Fullscreen;
  s.display.width = 2560;
  s.display.height = 1440;
  s.display.aspectRatio = "4:3";
  s.audio.master = 35;
  s.audio.muteInBackground = false;
  s.audio.muteLauncherMusic = true;
  s.audio.muteLobby = true;
  s.controls.stickDeadzone = 30;
  s.controls.stickSensitivity = 133;
  s.controls.swapConfirmBack = true;
  s.controls.buttonPrompts = "gamecube";
  s.controls.inBackground = false;
  s.controls.touchControls = false;
  s.mods["ssx3"] = {{"powderhound.sharp-boards", true}, {"juno.jackets-2", false}};
  s.controls.menuKeys[static_cast<size_t>(MenuAction::Up)] = platform::Key::W;
  s.controls.menuKeys[static_cast<size_t>(MenuAction::Confirm)] = platform::Key::Space;

  std::vector<std::string> warnings;
  const Settings back = ParseSettings(SerializeSettings(s), &warnings);
  CHECK(back == s);
  CHECK(warnings.empty());
}

SSX_TEST(SettingsIgnoreUnknownAndBadLines) {
  std::vector<std::string> warnings;
  const Settings s = ParseSettings(
      "# comment\n"
      "graphics.vsync = maybe\n"   // bad bool: default kept
      "graphics.future_option = 3\n"  // unknown: ignored
      "no equals sign here\n"
      "audio.music = 45\r\n",      // Windows line ending
      &warnings);
  CHECK(s.graphics.vsync == true);
  CHECK_EQ(s.audio.music, 45);
  CHECK_EQ(warnings.size(), 3u);
}

SSX_TEST(SettingsOutOfRangeValuesAreClampedOrSnapped) {
  const Settings s = ParseSettings(
      "audio.master = 250\n"
      "audio.voice = -4\n"
      "graphics.ui_scale = 108\n"
      "graphics.frame_limit = 75\n"
      "controls.stick_deadzone = 90\n"
      "display.width = 10\n"
      "controls.key.up = NotAKey\n");
  CHECK_EQ(s.audio.master, 100);
  CHECK_EQ(s.audio.voice, 0);
  CHECK_EQ(s.graphics.uiScale, 110);
  CHECK_EQ(s.graphics.frameLimit, 60);
  CHECK_EQ(s.controls.stickDeadzone, 50);
  CHECK_EQ(s.display.width, 640);
  CHECK(s.controls.KeyFor(MenuAction::Up) == platform::Key::Up);
}

SSX_TEST(GameResolutionMatchesTheDisplayUnlessChosen) {
  CHECK_EQ(ParseSettings("").graphics.renderScale, 0);
  // Older versions wrote a 3 for everybody, so only another number was chosen.
  CHECK_EQ(ParseSettings("graphics.render_scale = 3\n").graphics.renderScale, 0);
  CHECK_EQ(ParseSettings("graphics.render_scale = 6\n").graphics.renderScale, 6);
  CHECK_EQ(ParseSettings("graphics.game_resolution = 3\n").graphics.renderScale, 3);
}

SSX_TEST(UsernameRoundTripsAndIsSanitised) {
  Settings s;
  s.online.username = "Mac Fraser";
  CHECK(ParseSettings(SerializeSettings(s)).online.username == "Mac Fraser");
  CHECK(ParseSettings("").online.username.empty());
  s.online.joinAddress = "my-pc.example:27020";
  CHECK(ParseSettings(SerializeSettings(s)).online.joinAddress == "my-pc.example:27020");
  CHECK(ParseSettings("online.join_address = 1.2 .3<4>\n").online.joinAddress == "1.2.34");
  s.online.ghost = false;
  s.online.sideBySide = true;
  s.online.chat = false;
  s.online.goOnWithoutHost = s.online.joinDirect = true;
  CHECK(!ParseSettings(SerializeSettings(s)).online.ghost && ParseSettings("").online.ghost);
  CHECK(ParseSettings(SerializeSettings(s)).online.joinDirect && !ParseSettings("").online.joinDirect);
  CHECK(ParseSettings(SerializeSettings(s)).online.goOnWithoutHost && !ParseSettings("").online.goOnWithoutHost);
  CHECK(!ParseSettings(SerializeSettings(s)).online.chat && ParseSettings("").online.chat);
  CHECK(ParseSettings(SerializeSettings(s)).online.sideBySide && !ParseSettings("").online.sideBySide);
  s.online.roomChat = false, s.online.roomPlayers = 13, s.online.roomFinish = 180, s.online.roomNextGame = NextEvent::Winner, s.online.roomNextMap = NextEvent::VoteRandom, s.online.roomName = "Friday night", s.online.roomPublic = true, s.online.sendRuns = OnlineSettings::kShareOn;
  CHECK(ParseSettings(SerializeSettings(s)).online == s.online && ParseSettings("online.room_players = 99\n").online.roomPlayers == kMostRoomPlayers && ParseSettings("online.room_next = 2\n").online.roomNextGame == NextEvent::Vote && ParseSettings("online.room_next = 2\n").online.roomNextMap == NextEvent::Vote && ParseSettings("online.room_next_map = 9\nonline.room_name = a <b>  c\n").online.roomName == "a b c");
  s.online.last = {"ssx", "tricky/course/gari", "slopestyle", 2};
  CHECK(ParseSettings(SerializeSettings(s)).online.last == s.online.last);
  CHECK(ParseSettings("online.last_game = ssx\nonline.last_course = not an id\n").online.last.game.empty());
  s.online.character = "ssx3/rider/zoe";
  CHECK(ParseSettings(SerializeSettings(s)).online.character == "ssx3/rider/zoe");
  CHECK(ParseSettings("online.character = not an id\n").online.character.empty());

  CHECK(SanitizeUsername("  Elise   Riggs  ") == "Elise Riggs");             // trimmed, spaces collapsed
  CHECK(SanitizeUsername("Zoe<script>") == "Zoescript");                    // symbols dropped
  CHECK(SanitizeUsername("a_b-c.d") == "a_b-c.d");
  CHECK(SanitizeUsername("ABCDEFGHIJKLMNOPQRSTUVWXYZ") == "ABCDEFGHIJKLMNOP");  // 16 characters
  CHECK(SanitizeUsername("\xE3\x83\x9E\xE3\x83\x83\xE3\x82\xAF") == "\xE3\x83\x9E\xE3\x83\x83\xE3\x82\xAF");  // non-Latin kept
  CHECK(SanitizeUsername("tab\there") == "tab here");
  s.online.outfits["game/rider/x"] = "+12-7";
  CHECK(ParseSettings(SerializeSettings(s)).online.outfits == s.online.outfits);
  CHECK(ParseSettings("outfit. = a\noutfit.game/rider/x = a b\noutfit.game/rider/y =\n").online.outfits.empty());
  CHECK(ParseSettings("outfit.game/rider/x = " + std::string(kOutfitMaxChars + 1, 'a') + "\n").online.outfits.empty());
  CHECK(ParseSettings("online.username = ##bad name!!\n").online.username == "bad name");
}

SSX_TEST(LauncherStyleRoundTripsAndKeepsGamesNotInstalled) {
  Settings s;
  CHECK(s.launcherStyle == "last_game" && s.matchOnlineGame);
  s.launcherStyle = "ssx3";
  CHECK(ParseSettings(SerializeSettings(s)).launcherStyle == "ssx3");
  CHECK(ParseSettings("launcher.style = \n").launcherStyle == "last_game");
  s.launcherStyle = "default";
  s.matchOnlineGame = false;
  s.lastGame = "tricky";
  CHECK(ParseSettings(SerializeSettings(s)) == s);
  CHECK(ParseSettings("launcher.last_game = ../x\n").lastGame.empty());
}

SSX_TEST(FitAspectLetterboxesAndPillarboxes) {
  const Rect pillar = FitAspect(1920, 1080, 4.0f / 3.0f);  // bars left and right
  CHECK(pillar == Rect(240, 0, 1440, 1080));
  const Rect letter = FitAspect(1920, 1080, 32.0f / 9.0f);  // bars top and bottom
  CHECK(letter == Rect(0, 270, 1920, 540));
  CHECK(FitAspect(1920, 1080, 16.0f / 9.0f) == Rect(0, 0, 1920, 1080));  // already that shape
  CHECK(FitAspect(1920, 1080, 0.0f) == Rect(0, 0, 1920, 1080));          // fill
  CHECK(FitAspect(1600, 1200, 16.0f / 10.0f) == Rect(0, 100, 1600, 1000));
}

SSX_TEST(SettingsFileWithByteOrderMarkIsRead) {
  std::vector<std::string> warnings;
  const Settings s = ParseSettings("\xEF\xBB\xBFonline.username = Mac Fraser\naudio.master = 40\n", &warnings);
  CHECK(s.online.username == "Mac Fraser");
  CHECK_EQ(s.audio.master, 40);
  CHECK(warnings.empty());
}

SSX_TEST(KeyIdsRoundTrip) {
  for (int i = 1; i < static_cast<int>(platform::Key::Count); ++i) {
    const auto k = static_cast<platform::Key>(i);
    CHECK(platform::KeyFromId(platform::KeyId(k)) == k);
  }
  CHECK(platform::KeyFromId("nonsense") == platform::Key::Unknown);
}

SSX_TEST(PortableIniKeepsDataBesideTheProgram) {
  std::random_device rd;
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_universe_portable_" + std::to_string(rd()));
  std::filesystem::create_directories(dir);
  const std::string base = dir.string() + "/";
  CHECK(platform::PortableDataPath(base).empty());
  CHECK(platform::WriteFile(base + "portable.ini", ""));  // an empty file is enough
  const std::string data = platform::PortableDataPath(base);
  CHECK(data == base + "Data/");
  CHECK(std::filesystem::is_directory(data));

  // What RecompLauncher had it use goes on being used, but never in place of a Data of our own.
  std::filesystem::create_directories(base + "recompdata");
  CHECK(platform::PortableDataPath(base) == data);
  std::filesystem::remove_all(data);
  CHECK(platform::PortableDataPath(base) == base + "recompdata/" && !std::filesystem::exists(data));
  std::filesystem::remove(base + "portable.ini");
  CHECK(platform::PortableDataPath(base) == base + "recompdata/");
  std::filesystem::remove_all(dir);
}
