#include "ssx/core/image.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/ssx3/importer.h"
#include "ssx/games/ssx/events.h"
#include "ssx/games/tricky/events.h"
#include "ssx/install/library.h"
#include "ssx/launcher/launcher_app.h"
#include "ssx/launcher/style.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/rhi/device.h"
#include "test_catalog.h"
#include "test_framework.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <random>
#include <set>
#include <thread>

using namespace ssx;
using namespace ssx::launcher;

namespace {

struct AppHarness {
  std::unique_ptr<rhi::Device> device;
  std::unique_ptr<render::FontAtlas> fonts;
  std::unique_ptr<render::Canvas> canvas;
  ui::Context ctx;
  std::unique_ptr<LauncherApp> app;

  explicit AppHarness(InstallController* installer = nullptr) {
    rhi::DeviceDesc desc;
    desc.backend = rhi::Backend::Null;
    desc.width = 1920;
    desc.height = 1080;
    device = rhi::CreateDevice(desc);
    fonts = std::make_unique<render::FontAtlas>(*device, 1024);
    ui::Theme theme;
    auto load = [&](const char* file) {
      std::vector<u8> bytes;
      platform::ReadFile(std::string(SSX_ASSETS_DIR) + "/fonts/" + file, bytes);
      return fonts->AddFont(file, std::move(bytes));
    };
    theme.fontRegular = load("BarlowCondensed-Regular.ttf");
    theme.fontSemiBold = load("BarlowCondensed-SemiBold.ttf");
    theme.fontBold = load("BarlowCondensed-Bold.ttf");
    canvas = std::make_unique<render::Canvas>(*device, *fonts);
    canvas->Init();

    SettingsEnvironment env;
    env.renderer = "Null";
    env.gpuDrivers = {"vulkan", "direct3d12"};
    env.displayModes = {{1920, 1080, 60}, {1600, 900, 60}, {1280, 720, 60}};
    env.desktopWidth = 1920;
    env.desktopHeight = 1080;
    app = std::make_unique<LauncherApp>(test::MockCatalog(), theme, Settings{}, std::move(env), "", installer);
  }

  AppResult Frame(const ui::InputFrame& in = {}) {
    canvas->Begin(1920, 1080);
    ctx.BeginFrame(in, {1920, 1080}, 1.0f, 1.0f / 60.0f);
    const AppResult r = app->Update(ctx, *canvas);
    ctx.EndFrame();
    return r;
  }
  AppResult Press(bool up, bool down, bool left, bool right, bool accept, bool back = false) {
    ui::InputFrame in;
    in.navUp = up;
    in.navDown = down;
    in.navLeft = left;
    in.navRight = right;
    in.navAccept = accept;
    in.navCancel = back;
    return Frame(in);
  }
  GameMenuAction MenuPress(bool up, bool down, bool accept, bool back = false) {
    ui::InputFrame in;
    in.navUp = up;
    in.navDown = down;
    in.navAccept = accept;
    in.navCancel = back;
    canvas->Begin(1920, 1080);
    ctx.BeginFrame(in, {1920, 1080}, 1.0f, 1.0f / 60.0f);
    const GameMenuAction r = app->UpdateGameMenu(ctx, *canvas);
    ctx.EndFrame();
    return r;
  }
  AppResult Key(platform::Key key) {
    ui::InputFrame in;
    in.keyPressed = key;
    return Frame(in);
  }
  AppResult Type(const std::string& text, int backspaces = 0) {
    ui::InputFrame in;
    in.text = text;
    in.backspaces = backspaces;
    return Frame(in);
  }
};

}  // namespace

// --- SSX Online -----------------------------------------------------------
SSX_TEST(PlayOnSsxOnlineOpensItsMenu) {
  AppHarness h;
  h.app->Main().Select(static_cast<int>(h.app->Main().Entries().size()) - 1);
  h.Frame();
  h.Press(false, false, false, true, false);  // list -> Play
  h.Press(true, false, false, false, false);  // -> settings gear
  h.Press(false, true, false, false, false);  // -> Play
  const AppResult r = h.Press(false, false, false, false, true);
  CHECK(r.action == AppAction::None);  // handled inside the launcher, not a game launch
  CHECK(h.app->InOnline());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::OnlinePlay));  // the top option
}

SSX_TEST(SsxOnlineNeedsAnInstalledGame) {
  AppHarness h;
  for (GameEntry& e : h.app->Main().MutableEntries()) {
    if (e.kind == EntryKind::Game) e.state = InstallState::NotInstalled;
  }
  // From its menu, and straight into a lobby.
  for (const bool lobby : {false, true}) {
    if (lobby) h.app->OpenSingleEvent();
    else h.app->OpenOnline();
    h.Frame();
    CHECK(h.app->DialogOpen());
    CHECK(!h.app->InOnline() && !h.app->InLobby());
    h.Frame();
    h.Press(false, false, false, false, true);  // OK
    CHECK(!h.app->DialogOpen());
    h.Frame();
    CHECK(!h.app->DialogOpen());  // said once
    CHECK_EQ(h.ctx.FocusedId(), ui::HashId("play"));
  }
  h.app->Main().MutableEntries()[2].state = InstallState::Installed;
  h.app->OpenOnline();
  h.Frame();
  CHECK(h.app->InOnline() && !h.app->DialogOpen());
}

SSX_TEST(F1OpensTheSettingsFromAnyScreenAndGoesBack) {
  AppHarness h;
  h.Frame();
  CHECK(h.app->ToggleSettings(h.ctx));  // the main screen
  h.Frame();
  CHECK(h.app->InSettings());
  h.Press(false, false, false, false, false, true);  // Back
  CHECK(!h.app->InSettings());

  h.app->OpenOnline();
  h.Frame();
  h.Press(false, true, false, false, false);  // Online Play -> Direct Connect
  h.Press(false, true, false, false, false);  // -> Single Event
  const ui::WidgetId focus = h.ctx.FocusedId();
  CHECK(h.app->ToggleSettings(h.ctx));
  h.Frame();
  CHECK(h.app->InSettings());
  CHECK(h.app->ToggleSettings(h.ctx));  // F1 again
  h.Frame();
  CHECK(h.app->InOnline());
  CHECK_EQ(h.ctx.FocusedId(), focus);

  h.app->OpenSingleEvent();
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::ItemId(EventLobbyScreen::Item::Map));
  h.Frame();
  h.app->ToggleSettings(h.ctx);
  h.Frame();
  CHECK(h.app->LobbyOpen() && !h.app->InLobby());
  h.Press(false, false, false, false, false, true);
  h.Frame();
  CHECK(h.app->InLobby());
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(EventLobbyScreen::Item::Map));

  // Not under a dialog.
  h.app->OnEventFailed("x");
  CHECK(!h.app->ToggleSettings(h.ctx));
}

SSX_TEST(APartyGoesOnBehindTheSettings) {
  AppHarness h;
  PartyView party;
  party.state = PartyView::State::Open;
  party.host = true;
  h.app->OpenDirectConnect();
  h.app->SetParty(party);
  h.Frame();
  CHECK(h.app->InLobby());
  h.app->ToggleSettings(h.ctx);
  h.Frame();
  h.app->OnEventEnded();  // its race began and ended meanwhile
  h.Frame();
  CHECK(h.app->InLobby());
  h.app->ToggleSettings(h.ctx);
  h.Frame();
  h.app->OnPartyClosed("Over", "The host left.");
  h.Frame();
  CHECK(h.app->InSettings() && h.app->DialogOpen());
  h.Press(false, false, false, false, true);
  h.app->ToggleSettings(h.ctx);
  h.Frame();
  CHECK(h.app->InJoin());
}

namespace {

ServerView SampleServer() {
  ServerView server{.state = ServerView::State::Online, .playersOnline = 9, .account = {.state = ServerAccount::State::SignedIn, .name = "Mac"}};
  for (int i = 0; i < 20; ++i) {
    server.parties.push_back({.id = "p" + std::to_string(i), .host = "Host", .gameId = i % 2 ? "tricky" : "ssx3", .courseId = "ssx3/course/one",
                              .type = i % 4 < 2 ? EventType::Race : EventType::Slopestyle, .players = 2, .most = 6, .ping = 20 + i});
  }
  return server;
}

}  // namespace

SSX_TEST(OnlinePlayLeadsToDirectConnectWhileThereIsNoServer) {
  AppHarness h;
  h.app->MutableSettings().online.username = "Mac";
  h.app->OpenOnline();
  h.Frame();
  h.Frame();
  h.Press(false, false, false, false, true);  // Online Play
  CHECK(h.app->InServer());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::DirectId());
  h.Press(false, false, true, false, false);  // the rest can be looked at, but says so
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::QuickMatchId());
  h.Press(false, false, false, false, true);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // OK
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::QuickMatchId());
  h.ctx.SetFocus(ServerScreen::DirectId());
  h.Press(false, false, false, false, true);
  CHECK(h.app->InJoin());
  h.Frame();
  h.Press(false, false, false, false, false, true);  // and back to where it was opened
  CHECK(h.app->InServer());
  h.Frame();
  h.Press(false, false, false, false, false, true);
  CHECK(h.app->InOnline());
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::OnlinePlay));

  h.app->MutableSettings().online.username.clear();
  h.app->OpenOnlinePlay();
  h.Frame();
  h.Press(false, false, false, false, true);  // Direct Connect needs a name
  CHECK(h.app->InOnline() && h.app->DialogOpen());
}

SSX_TEST(OfficialServersScreenWorksWithAController) {
  AppHarness h;
  const LobbyContent content{.games = {{.id = "ssx3", .name = "SSX 3", .maps = {{"One", "", "", "ssx3/course/one"}}}, {.id = "tricky", .name = "SSX Tricky"}}};
  ServerScreen screen(ui::Theme{});
  ServerView server = SampleServer();
  const auto frame = [&](const ui::InputFrame& in = {}) {
    h.canvas->Begin(1920, 1080);
    h.ctx.BeginFrame(in, {1920, 1080}, 1.0f, 1.0f / 60.0f);
    const ServerResult r = screen.Update(h.ctx, *h.canvas, server, content);
    h.ctx.EndFrame();
    return r;
  };
  const auto accept = [&](ui::WidgetId id) {
    h.ctx.SetFocus(id);
    ui::InputFrame in;
    in.navAccept = true;
    return frame(in);
  };
  ui::InputFrame down, right, back;
  down.navDown = right.navRight = back.navCancel = true;
  screen.Open();
  frame();
  CHECK(accept(ServerScreen::QuickMatchId()).action == ServerAction::QuickMatch);

  // Down the whole list, which scrolls, to Back.
  frame(right);
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::EventFilterId());
  for (int i = 0; i < 20; ++i) {
    frame(down);
    CHECK_EQ(h.ctx.FocusedId(), ServerScreen::PartyId(i));
  }
  frame();
  ServerResult r = accept(ServerScreen::PartyId(19));
  CHECK(r.action == ServerAction::JoinParty && r.partyId == "p19");
  frame(down);
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::BackId());

  // Only slopestyles played as SSX Tricky: 3, 7, ...
  const auto filter = [&](ui::WidgetId which, int entry) {
    accept(which);
    frame();
    accept(ServerScreen::FilterEntryId(entry));
    frame();
    CHECK_EQ(h.ctx.FocusedId(), which);  // closed, and back on what opened it
  };
  filter(ServerScreen::EventFilterId(), 2);
  filter(ServerScreen::GameFilterId(), 2);
  frame();
  CHECK(accept(ServerScreen::PartyId(1)).partyId == "p7");
  CHECK(accept(ServerScreen::RefreshId()).action == ServerAction::Refresh);

  // What can't be joined isn't: full, or with a map that isn't here.
  filter(ServerScreen::EventFilterId(), 0);
  accept(ServerScreen::GameFilterId());
  frame();
  CHECK(frame(back).action == ServerAction::None);  // only closes it
  filter(ServerScreen::GameFilterId(), 0);
  server.parties[0].players = 6;
  server.parties[1].courseId = "other/course/x";
  frame();
  CHECK(accept(ServerScreen::PartyId(0)).action == ServerAction::None);
  CHECK(accept(ServerScreen::PartyId(1)).action == ServerAction::None);

  // A code, letter by letter; the last one leads to Join.
  accept(ServerScreen::CodeId());
  CHECK(screen.Code().empty());  // the press that opened it typed nothing
  frame();
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::LetterId(0));
  frame();
  CHECK(accept(ServerScreen::JoinCodeId()).action == ServerAction::None);  // not without all of it
  for (int i = 0; i < static_cast<int>(kCodeLength); ++i) accept(ServerScreen::LetterId(i));
  frame();
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::JoinCodeId());
  r = accept(ServerScreen::JoinCodeId());
  CHECK(r.action == ServerAction::JoinCode && r.code == kCodeLetters.substr(0, kCodeLength));
  CHECK(frame(back).action == ServerAction::None);  // out of the panel, then of the screen
  frame();
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::CodeId());

  accept(ServerScreen::CreateId());
  frame();
  frame(right);  // only with the code
  h.ctx.SetFocus(ServerScreen::MakeId());
  r = accept(ServerScreen::MakeId());
  CHECK(r.action == ServerAction::CreateParty && !r.listed && r.most == ServerScreen::kMostPlayers);
  frame(back);
  CHECK(frame(back).action == ServerAction::Back);

  CHECK_EQ(SanitizeCode(" ab1o-2c0"), std::string("AB2C"));
  CHECK_EQ(SanitizeCode("ABCDEFGH"), std::string("ABCDEF"));
}

SSX_TEST(GuestsOnlyJoinByCodeUntilTheySignIn) {
  AppHarness h;
  ServerScreen screen(ui::Theme{});
  ServerView server = SampleServer();
  server.account = {};
  const auto frame = [&](const ui::InputFrame& in = {}) {
    h.canvas->Begin(1920, 1080);
    h.ctx.BeginFrame(in, {1920, 1080}, 1.0f, 1.0f / 60.0f);
    const ServerResult r = screen.Update(h.ctx, *h.canvas, server, {}, "Mac");
    h.ctx.EndFrame();
    return r;
  };
  const auto accept = [&](ui::WidgetId id) {
    h.ctx.SetFocus(id);
    ui::InputFrame in;
    in.navAccept = true;
    const ServerResult r = frame(in);
    frame();
    return r;
  };
  screen.Open();
  frame();
  for (const ui::WidgetId id : {ServerScreen::QuickMatchId(), ServerScreen::CreateId(), ServerScreen::AccountId()}) {
    CHECK(accept(id).action == ServerAction::None);
    CHECK_EQ(h.ctx.FocusedId(), ServerScreen::SignInId());
  }
  accept(ServerScreen::CodeId());
  for (int i = 0; i < static_cast<int>(kCodeLength); ++i) accept(ServerScreen::LetterId(i));
  CHECK(accept(ServerScreen::JoinCodeId()).action == ServerAction::JoinCode);

  accept(ServerScreen::QuickMatchId());
  CHECK(accept(ServerScreen::SignInId()).action == ServerAction::SignIn);
  server.account = {.state = ServerAccount::State::SigningIn, .code = "ABCD", .linkAddress = "example.com"};
  frame();
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::OpenSignInId());
  CHECK(accept(ServerScreen::OpenSignInId()).action == ServerAction::OpenSignIn);
  ui::InputFrame back;
  back.navCancel = true;
  CHECK(frame(back).action == ServerAction::CancelSignIn);
  server.account = {.state = ServerAccount::State::SignedIn, .name = "Mac"};
  frame();
  CHECK(accept(ServerScreen::QuickMatchId()).action == ServerAction::QuickMatch);
  accept(ServerScreen::AccountId());
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::SignOutId());
  CHECK(accept(ServerScreen::SignOutId()).action == ServerAction::SignOut);
}

SSX_TEST(SignInOpensOnlyWebPages) {
  AppHarness h;
  h.app->OpenOnlinePlay();
  ServerView server{.state = ServerView::State::Online, .account = {.state = ServerAccount::State::SigningIn, .link = "https://example.com/x"}};
  for (const bool web : {true, false}) {
    if (!web) server.account.link = "file:///C:/x.exe";
    h.app->SetServer(server);
    h.Frame();
    h.Frame();
    h.ctx.SetFocus(ServerScreen::OpenSignInId());
    const AppResult r = h.Press(false, false, false, false, true);
    CHECK((r.action == AppAction::OpenLink) == web);
    CHECK_EQ(r.link, web ? server.account.link : std::string());
  }
}

SSX_TEST(OnlineMenuListsOnlyWhatIsThere) {
  AppHarness h;
  h.app->OpenOnline();
  h.Frame();
  h.Frame();
  h.Press(false, true, false, false, false);  // Online Play -> Direct Connect
  h.Press(false, true, false, false, false);  // -> Single Event
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::SingleEvent));
  h.Press(false, true, false, false, false);  // straight on: no Tournament or Speedrun yet
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::Leaderboards));
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::UsernameId());
}

namespace {

// Two games with maps, and runs on some of them.
void FillLeaderboards(AppHarness& h) {
  std::vector<GameEventLists> lists;
  for (const char* id : {"ssx3", "tricky"}) {
    GameEventLists game{id, {}, {{"Rider", "", std::string(id) + "/rider/r"}}};
    for (int i = 0; i < 20; ++i) game.maps.push_back({"Map " + std::to_string(i), "", "", std::string(id) + "/course/" + std::to_string(i), i % 2 ? EventType::Slopestyle : EventType::Race});
    lists.push_back(std::move(game));
  }
  h.app->SetEventLists(std::move(lists));
  h.app->SetLeaderboards({{"ssx3/course/2", "ssx3", EventType::Race, "ssx3/rider/r", "Rider", 61.0, 10, 100},
                          {"ssx3/course/2", "ssx3", EventType::Race, "ssx3/rider/r", "Rider", 62.0, 10, 100},
                          {"ssx3/course/2", "tricky", EventType::Race, "ssx3/rider/r", "Rider", 70.0, 10, 100},
                          {"tricky/course/15", "ssx3", EventType::Slopestyle, "ssx3/rider/r", "Rider", 90.0, 5000, 200}});
}

}  // namespace

SSX_TEST(LeaderboardsOpenFromTheOnlineMenu) {
  AppHarness h;
  FillLeaderboards(h);
  h.app->OpenOnline();
  h.Frame();
  h.Frame();
  for (int i = 0; i < 3; ++i) h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::Leaderboards));
  h.Press(false, false, false, false, true);
  CHECK(h.app->InLeaderboards() && !h.app->LobbyOpen());
  h.Frame();
  // On the latest run, wherever that is.
  const LeaderboardScreen& boards = h.app->LeaderboardsUi();
  CHECK_EQ(boards.CourseId(), std::string("tricky/course/15"));
  CHECK(boards.Event() == EventType::Slopestyle && boards.PlayedAs() == "ssx3");
  CHECK_EQ(boards.Runs(boards.CourseId()).size(), size_t{1});
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::MapId(15));
  h.Press(false, true, false, false, false);  // the next map, on the kind of event it is for
  h.Frame();
  CHECK_EQ(boards.CourseId(), std::string("tricky/course/16"));
  CHECK(boards.Event() == EventType::Race);
  // Right goes to the kinds of event, a drop-down. What it is on is only taken once it is pressed.
  h.Press(false, false, false, true, false);
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::EventChoiceId());
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::EntryId(static_cast<int>(EventType::Race)));
  h.Press(false, true, false, false, false);
  h.Frame();
  CHECK(boards.Event() == EventType::Race);
  h.Press(false, false, false, false, false, true);  // back closes only the list
  h.Frame();
  CHECK(h.app->InLeaderboards() && boards.Event() == EventType::Race);
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::EventChoiceId());
  h.Press(false, false, false, false, true);
  h.Frame();
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(boards.Event() == EventType::Slopestyle);
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::EventChoiceId());
  h.Press(false, true, false, false, false);  // back to the map it was on, with what was picked
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::MapId(16));
  CHECK(boards.Event() == EventType::Slopestyle);
  h.Press(true, false, false, false, false);
  h.Press(false, true, false, false, false);
  h.Frame();
  CHECK(boards.CourseId() == "tricky/course/16" && boards.Event() == EventType::Race);
  // Settings over them lead back to them, and Back to the menu.
  CHECK(h.app->ToggleSettings(h.ctx) && h.app->InSettings());
  h.Frame();
  CHECK(h.app->ToggleSettings(h.ctx) && h.app->InLeaderboards());
  h.Frame();
  h.Press(false, false, false, false, false, true);
  CHECK(h.app->InOnline());
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::Leaderboards));
}

SSX_TEST(LeaderboardsKeepGamesApart) {
  AppHarness h;
  FillLeaderboards(h);
  h.app->OpenOnline();
  h.Frame();
  h.app->OpenLeaderboards();
  LeaderboardScreen& boards = h.app->LeaderboardsUi();
  boards.OpenAt("ssx3/course/2", EventType::Race, "ssx3");
  h.Frame();
  CHECK_EQ(boards.Runs("ssx3/course/2").size(), size_t{2});
  boards.OpenAt("ssx3/course/2", EventType::Race, "tricky");
  h.Frame();
  CHECK_EQ(boards.Runs("ssx3/course/2").size(), size_t{1});
  CHECK_EQ(boards.Runs("ssx3/course/2")[0]->time, 70.0);
  CHECK(boards.Runs("ssx3/course/3").empty() && boards.Runs("").empty());
  // The same with the drop-downs, and the other game's maps.
  const auto choose = [&](ui::WidgetId button, int entry) {
    h.ctx.SetFocus(button);
    h.Press(false, false, false, false, true);
    h.Frame();
    h.ctx.SetFocus(LeaderboardScreen::EntryId(entry));
    h.Press(false, false, false, false, true);
    h.Frame();
  };
  choose(LeaderboardScreen::PlayedChoiceId(), 1);  // SSX Tricky comes first
  CHECK_EQ(boards.PlayedAs(), std::string("ssx3"));
  CHECK_EQ(boards.Runs("ssx3/course/2").size(), size_t{2});
  choose(LeaderboardScreen::MapsChoiceId(), 0);
  CHECK_EQ(boards.CourseId(), std::string("tricky/course/0"));
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::MapsChoiceId());
  CHECK_EQ(RunTimeText(83.456), std::string("1:23.45"));
  CHECK_EQ(PointsText(1234567), std::string("1,234,567"));
  CHECK_EQ(PointsText(12), std::string("12"));
}

SSX_TEST(DirectConnectNeedsAUsername) {
  AppHarness h;
  h.app->OpenOnline();
  h.Frame();
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::OnlinePlay));  // first on the menu
  h.Press(false, true, false, false, false);  // -> Direct Connect
  h.Press(false, false, false, false, true);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // OK
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::UsernameId());  // sent straight to the box
}

SSX_TEST(DirectConnectHostsAndJoinsWithAController) {
  AppHarness h;
  h.app->MutableSettings().online.username = "Mac";
  h.app->OpenOnline();
  h.Frame();
  h.Press(false, true, false, false, false);  // Online Play -> Direct Connect
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(h.app->InJoin());
  CHECK_EQ(h.ctx.FocusedId(), JoinScreen::HostId());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::HostParty);
  for (const int key : {0, 9, 1}) {  // "1.2" on the keypad
    h.ctx.SetFocus(JoinScreen::KeyId(key));
    h.Press(false, false, false, false, true);
  }
  CHECK(h.app->GetSettings().online.joinAddress == "1.2");
  h.ctx.SetFocus(JoinScreen::JoinId());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::JoinParty);

  // While it connects there is only a way out.
  PartyView party;
  party.state = PartyView::State::Connecting;
  h.app->SetParty(party);
  h.Frame();
  CHECK(h.Press(false, false, false, false, true).action == AppAction::LeaveParty);
  h.app->SetParty({});
  h.Press(false, false, false, false, false, true);
  CHECK(h.app->InOnline());
}

// Names over heads keep off each other and off other people, without going further than they have to.
SSX_TEST(NamesKeepOffOtherPeople) {
  const auto overlap = [](const ssx::Rect& a, const ssx::Rect& b) { return !a.Intersected(b).Empty(); };
  const ssx::Rect area(0, 0, 1000, 800);
  using ssx::launcher::NameTag;
  // On their own: right above the head.
  std::vector<NameTag> tags = {{.head = {500, 400}, .size = {100, 40}, .body = {470, 400, 60, 200}}};
  auto placed = ssx::launcher::PlaceNameTags(tags, area, 5);
  CHECK(placed.size() == 1 && placed[0].x == 450 && placed[0].Bottom() < 400 && placed[0].Bottom() > 380);
  // Behind somebody taller, and beside somebody.
  tags.push_back({.head = {510, 430}, .size = {100, 40}, .body = {480, 430, 60, 200}});
  tags.push_back({.head = {560, 410}, .size = {100, 40}, .body = {530, 410, 60, 200}});
  placed = ssx::launcher::PlaceNameTags(tags, area, 5);
  CHECK(placed.size() == 3);
  for (size_t i = 0; i < placed.size(); ++i) {
    CHECK(placed[i].x >= 0 && placed[i].Right() <= 1000 && placed[i].y >= 0 && placed[i].y > 200);
    for (size_t k = 0; k < tags.size(); ++k) {
      if (k == i) continue;
      CHECK(!overlap(placed[i], placed[k]));
      CHECK(!overlap(placed[i], tags[k].body));
    }
  }
  // They stay inside the area whatever they are told, and none are placed for nobody.
  tags = {{.head = {-500, 3000}, .size = {100, 40}, .body = {}}, {.head = {5000, -90}, .size = {100, 40}, .body = {}}};
  placed = ssx::launcher::PlaceNameTags(tags, area, 5);
  CHECK(placed[0].x == 0 && placed[1].Right() == 1000 && placed[1].y >= 0);
  CHECK(ssx::launcher::PlaceNameTags({}, area, 5).empty());

  // Never over each other in any picture, while six people move about, come nearer and pass each other.
  tags.assign(6, {.size = {120, 40}});
  std::vector<ssx::Rect> shown;
  int jumps = 0;
  for (int step = 0; step < 3000; ++step) {
    const float t = static_cast<float>(step) / 60.0f;
    for (size_t i = 0; i < tags.size(); ++i) {
      const float n = static_cast<float>(i);
      const ssx::Vec2 head{500 + 260 * std::sin(t * (0.2f + 0.07f * n) + n), 450 + 70 * std::cos(t * (0.3f + 0.05f * n) + 2 * n)};
      tags[i].head = head, tags[i].body = {head.x - 35, head.y, 70, 200};
    }
    const auto places = ssx::launcher::PlaceNameTags(tags, area, 5);
    if (shown.empty()) shown = places;
    const auto before = shown;
    ssx::launcher::GlideNameTags(shown, places, 0.11f);
    for (size_t i = 0; i < tags.size(); ++i) {
      tags[i].before = {places[i].x - (tags[i].head.x - 60), places[i].y - (tags[i].head.y - 40 - 10)};
      jumps += std::abs(shown[i].x - before[i].x) + std::abs(shown[i].y - before[i].y) > 60;
      for (size_t k = 0; k < i; ++k) CHECK(!overlap(shown[i], shown[k]));
    }
  }
  CHECK(jumps < 150);  // of 18000
}

SSX_TEST(APartysLobbyFollowsItsHost) {
  AppHarness h;
  h.app->SetEventLists({{"ssx3", {{"One", "", "", "ssx3/course/one"}, {"Two", "", "", "ssx3/course/two"}}, {{"Mac", "", "ssx3/rider/mac"}, {"Zoe", "", "ssx3/rider/zoe"}}}});
  h.app->OpenDirectConnect();
  PartyView party;
  party.state = PartyView::State::Open;
  party.most = 8;
  party.gameId = "ssx3";
  party.courseId = "ssx3/course/two";
  party.players = {{.name = "Host", .characterId = "ssx3/rider/zoe", .host = true, .canPlay = true}, {.name = "Mac", .me = true}};
  h.app->SetParty(party);
  h.Frame();
  h.Frame();
  CHECK(h.app->InLobby());
  EventLobbyScreen& lobby = h.app->LobbyUi();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(EventLobbyScreen::Item::Character));  // the first that is theirs to choose
  CHECK(lobby.MapName() == "Two" && lobby.CanPlay());
  // Its players standing together change nothing about how it is used, also with fewer places than players.
  lobby.SetScene({.shown = true, .people = {{.placed = true, .shown = true, .head = {0.7f, 0.3f}, .body = {0.68f, 0.3f, 0.05f, 0.3f}}}});
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(EventLobbyScreen::Item::Character));
  h.ctx.SetFocus(EventLobbyScreen::StartId());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None);
  CHECK(lobby.Ready());
  party.courseId = "ssx3/course/one";  // ready for something else
  h.app->SetParty(party);
  h.Frame();
  CHECK(lobby.MapName() == "One" && !lobby.Ready());
  party.courseId = "other/course/x";
  h.app->SetParty(party);
  h.Frame();
  CHECK(!lobby.CanPlay());
  h.Press(false, false, false, false, true);
  CHECK(!lobby.Ready());

  // Leaving asks first. The party's end leads back too, and says why.
  h.Press(false, false, false, false, false, true);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // Stay
  CHECK(!h.app->DialogOpen() && h.app->InLobby());
  h.app->SetParty({});
  h.app->OnPartyClosed("The party is over", "The host left.");
  h.Frame();
  CHECK(h.app->InJoin() && h.app->DialogOpen());
}

SSX_TEST(APartysHostStartsOnceAllAreReady) {
  AppHarness h;
  h.app->SetEventLists({{"ssx3", {{"One", "", "", "ssx3/course/one"}}, {{"Mac", "", "ssx3/rider/mac"}}}});
  h.app->OpenDirectConnect();
  PartyView party;
  party.state = PartyView::State::Open;
  party.host = true;
  party.most = 8;
  party.players = {{.name = "Mac", .me = true, .host = true, .canPlay = true}, {.name = "Zoe", .canPlay = true}};
  h.app->SetParty(party);
  h.Frame();
  CHECK(h.app->LobbyUi().PickMap("ssx3/course/one"));
  h.ctx.SetFocus(EventLobbyScreen::StartId());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);
  party.players[1].ready = true;
  h.app->SetParty(party);
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::StartId());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::StartParty);
}

SSX_TEST(UsernameBoxTypesWithoutMovingFocusAndIsSanitised) {
  AppHarness h;
  h.app->OpenOnline();
  h.Frame();
  h.Frame();
  for (int i = 0; i < static_cast<int>(kOnlineMenu.size()); ++i) h.Press(false, true, false, false, false);  // down past the last mode -> username
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::UsernameId());
  ui::InputFrame enter;
  enter.navAccept = true;
  enter.keyPressed = platform::Key::Enter;
  h.Frame(enter);  // start editing
  CHECK(h.app->OnlineUi().EditingUsername());
  h.Frame();
  CHECK(h.ctx.TextInputActive());

  h.Type("Mac  Fraser!x", 1);                 // typed, then one Backspace
  h.Press(true, false, false, false, false);  // arrow keys must not move focus while typing
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::UsernameId());
  h.Key(platform::Key::Enter);                // done
  CHECK(!h.app->OnlineUi().EditingUsername());
  h.Frame();
  CHECK(!h.ctx.TextInputActive());
  CHECK(h.app->GetSettings().online.username == "Mac Fraser");

  h.Press(false, false, false, false, false, true);  // Back to the main screen
  CHECK(!h.app->InOnline());
}

SSX_TEST(UsernameStopsAtSixteenCharacters) {
  AppHarness h;
  h.app->OpenOnline();
  h.Frame();
  h.Frame();
  for (int i = 0; i < static_cast<int>(kOnlineMenu.size()); ++i) h.Press(false, true, false, false, false);
  ui::InputFrame enter;
  enter.navAccept = true;
  enter.keyPressed = platform::Key::Enter;
  h.Frame(enter);
  h.Frame();
  h.Type("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
  h.Key(platform::Key::Enter);
  CHECK(h.app->GetSettings().online.username == "ABCDEFGHIJKLMNOP");
}

SSX_TEST(GearOpensSettingsAndBackReturns) {
  AppHarness h;
  h.Frame();
  h.Press(false, false, false, true, false);  // list -> Play
  h.Press(true, false, false, false, false);  // -> settings gear
  h.Press(false, false, false, false, true);  // accept
  CHECK(h.app->InSettings());
  h.Frame();
  h.Press(false, false, false, false, false, true);  // back
  CHECK(!h.app->InSettings());
}

SSX_TEST(VSyncToggleChangesTheSetting) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Graphics);
  h.Frame();
  h.Frame();
  CHECK(h.app->GetSettings().graphics.vsync);
  h.Press(false, false, false, true, false);  // tab -> Graphics API (the Renderer row is read-only)
  h.Press(false, true, false, false, false);  // -> VSync
  h.Press(false, false, false, false, true);  // toggle
  CHECK(!h.app->GetSettings().graphics.vsync);
}

SSX_TEST(GraphicsApiChoiceCyclesThroughDrivers) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Graphics);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // -> Graphics API (Automatic)
  h.Press(false, false, false, true, false);  // -> Vulkan
  CHECK(h.app->GetSettings().graphics.gpuDriver == "vulkan");
  h.Press(false, false, false, true, false);  // -> Direct3D 12
  CHECK(h.app->GetSettings().graphics.gpuDriver == "direct3d12");
  h.Press(false, false, false, true, false);  // wraps to Automatic
  CHECK(h.app->GetSettings().graphics.gpuDriver.empty());
}

SSX_TEST(LeftAndRightChangeAnOptionWithoutLeavingTheRow) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Graphics);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // -> Graphics API
  h.Press(false, true, false, false, false);  // -> VSync
  h.Press(false, true, false, false, false);  // -> Frame rate
  h.Press(false, false, false, true, false);  // Match display -> 30
  h.Press(false, false, false, true, false);  // 30 -> 60
  CHECK_EQ(h.app->GetSettings().graphics.frameLimit, 60);
  h.Press(false, false, true, false, false);  // 60 -> 30
  CHECK_EQ(h.app->GetSettings().graphics.frameLimit, 30);
  h.Press(false, false, true, false, false);  // 30 -> Match display
  h.Press(false, false, true, false, false);  // wraps to Unlimited
  CHECK_EQ(h.app->GetSettings().graphics.frameLimit, kUnlimitedFrameRate);
  const Settings loaded = ParseSettings(SerializeSettings(h.app->GetSettings()));
  CHECK_EQ(loaded.graphics.frameLimit, kUnlimitedFrameRate);
}

SSX_TEST(SliderStepsWithLeftAndRight) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Audio);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // tab -> Master volume
  h.Press(false, false, true, false, false);  // 80 -> 75
  CHECK_EQ(h.app->GetSettings().audio.master, 75);
  for (int i = 0; i < 30; ++i) h.Press(false, false, false, true, false);
  CHECK_EQ(h.app->GetSettings().audio.master, 100);
}

SSX_TEST(RebindingAKeySwapsWithTheActionThatHadIt) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Controls);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> the launcher's tab
  h.Press(false, true, false, false, false);  // -> Stick deadzone
  h.Press(false, true, false, false, false);  // -> Swap buttons
  h.Press(false, true, false, false, false);  // -> Button prompts
  h.Press(false, false, false, true, false);  // Original -> PlayStation
  CHECK(h.app->GetSettings().controls.buttonPrompts == "playstation");
  h.Press(false, true, false, false, false);  // -> Touch screen controls
  h.Press(false, false, false, false, true);
  CHECK(!h.app->GetSettings().controls.touchControls);
  h.Press(false, true, false, false, false);  // -> Menu up
  h.Press(false, false, false, false, true);  // start listening
  CHECK(h.app->SettingsUi().CapturingKey());
  h.Key(platform::Key::W);
  CHECK(!h.app->SettingsUi().CapturingKey());
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Up) == platform::Key::W);

  h.Press(false, true, false, false, false);  // -> Menu down
  h.Press(false, false, false, false, true);
  h.Key(platform::Key::W);                    // W moves to Down; Up takes Down's old key
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Down) == platform::Key::W);
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Up) == platform::Key::Down);
}

SSX_TEST(EscapeCancelsListeningWithoutLeavingSettings) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Controls);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);
  for (int i = 0; i < 5; ++i) h.Press(false, true, false, false, false);
  h.Press(false, false, false, false, true);  // listening on Menu up
  ui::InputFrame esc;
  esc.keyPressed = platform::Key::Escape;
  esc.navCancel = true;  // Esc is also bound to Back
  h.Frame(esc);
  CHECK(!h.app->SettingsUi().CapturingKey());
  CHECK(h.app->InSettings());
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Up) == platform::Key::Up);
}

SSX_TEST(AspectRatioRowCyclesPresets) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Display);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // -> Window mode
  h.Press(false, true, false, false, false);  // -> Resolution
  h.Press(false, true, false, false, false);  // -> Aspect ratio
  h.Press(false, false, false, true, false);  // Fill window -> 4:3
  CHECK(h.app->GetSettings().display.aspectRatio == "4:3");
  h.Press(false, false, true, false, false);  // back to Fill window
  h.Press(false, false, true, false, false);  // wraps to 32:9
  CHECK(h.app->GetSettings().display.aspectRatio == "32:9");
}

SSX_TEST(ResolutionIsDisabledInBorderlessMode) {
  AppHarness h;
  h.app->MutableSettings().display.mode = platform::WindowMode::Borderless;
  h.app->OpenSettings(SettingsPage::Display);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // -> Window mode
  h.Press(false, true, false, false, false);  // Down skips the disabled Resolution row -> Aspect ratio
  h.Press(false, true, false, false, false);  // -> Launcher style
  h.Press(false, true, false, false, false);  // -> Reset
  h.Press(false, false, false, false, true);
  CHECK(h.app->GetSettings().display.mode == platform::WindowMode::Windowed);  // reset to defaults
}

// --- Per-game settings -----------------------------------------------------
SSX_TEST(GamesPageStartsOnTheSelectedGame) {
  AppHarness h;
  h.app->Main().Select(2);  // SSX 3
  h.app->OpenSettings(SettingsPage::Games);
  h.Frame();
  CHECK(h.app->SettingsUi().SelectedGame() == "ssx3");
}

SSX_TEST(GameTabsSelectAsFocusMovesAndEndWithSsxOnline) {
  AppHarness h;
  h.app->Main().Select(5);  // SSX (2012), the last game
  h.app->OpenSettings(SettingsPage::Games);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> the selected game's tab
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("ssx2012"));
  h.Press(false, false, false, true, false);  // SSX Online is the last
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("online"));
  h.Press(false, false, false, true, false);
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("online"));
  h.Press(false, false, true, false, false);
  h.Press(false, false, true, false, false);  // Left selects SSX Blur
  CHECK(h.app->SettingsUi().SelectedGame() == "blur");
}

SSX_TEST(UninstallRowOnlyForInstalledGames) {
  AppHarness h;
  h.app->Main().Select(0);  // SSX (2000): not installed
  h.app->OpenSettings(SettingsPage::Games);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> SSX (2000) tab
  h.Press(false, true, false, false, false);  // Down: nothing below to reach
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("ssx"));
  h.Press(false, false, false, true, false);  // -> SSX Tricky (installed)
  h.Press(false, true, false, false, false);  // -> Uninstall
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::UninstallId());
  h.Press(true, false, false, false, false);  // Up returns to Tricky's tab, not the nearest one
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("tricky"));
}

namespace {
// A library on disk holding a fake SSX 3 install: just a record and a file, no game data.
struct FakeLibrary {
  std::filesystem::path root;
  std::filesystem::path original;  // stands in for the player's ISO, which must survive
  FakeLibrary() {
    std::random_device rd;
    root = std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()));
    const auto paths = install::InstallPaths::For(root.string(), "ssx3", "ps2-ntsc-u");
    platform::CreateDirectories(paths.files);
    platform::CreateDirectories(platform::JoinPath(paths.root, "image"));
    platform::WriteFile(platform::JoinPath(paths.files, "DUMMY.BIN"), "synthetic");
    platform::WriteFile(paths.image, "synthetic image");
    install::Manifest m;
    m.gameId = "ssx3";
    m.versionId = "ps2-ntsc-u";
    m.bootSerial = "SLUS_207.72";
    m.importerVersion = games::ssx3::Importer().ImporterVersion();  // current: no rebuild queued
    platform::WriteFile(paths.manifest, install::SerializeManifest(m));
    original = root.parent_path() / (root.filename().string() + "_original.iso");
    platform::WriteFile(original.string(), "original");
  }
  ~FakeLibrary() {
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::remove(original, ec);
  }
};
}  // namespace

SSX_TEST(UnstartedGamesHideAndComeBackInPlace) {
  AppHarness h;
  h.app->Main().Select(2);  // SSX 3
  h.Frame();
  CHECK(h.app->ToggleUnstartedGames());
  h.Frame();
  CHECK_EQ(h.app->Main().Entries().size(), size_t{4});
  CHECK_EQ(h.app->Main().Entries()[0].id, std::string("ssx"));
  CHECK_EQ(h.app->Main().Entries()[1].id, std::string("tricky"));
  CHECK_EQ(h.app->Main().Entries()[2].id, std::string("ssx3"));
  CHECK_EQ(h.app->Main().Entries()[3].id, std::string("online"));
  CHECK_EQ(h.app->Main().Selected(), 2);
  h.app->OpenSettings(SettingsPage::Games);
  h.Frame();
  CHECK(!h.app->ToggleUnstartedGames());  // only on the main screen
  AppHarness again;
  again.app->Main().SetShowUnstarted(false);
  again.app->Main().SetShowUnstarted(true);
  const auto full = CreateDefaultCatalog();
  CHECK_EQ(again.app->Main().Entries().size(), full.size());
  for (size_t i = 0; i < full.size(); ++i) CHECK_EQ(again.app->Main().Entries()[i].id, full[i].id);
}

SSX_TEST(InstallControllerUninstallsOffTheUiThread) {
  FakeLibrary lib;
  InstallController installer(lib.root.string(), {&games::ssx3::Importer()});
  installer.Start(false);
  CHECK(installer.IsInstalled("ssx3"));
  CHECK(!installer.Uninstall("tricky"));  // not installed (and no importer)

  std::vector<GameEntry> entries = CreateDefaultCatalog();
  CHECK(installer.Uninstall("ssx3"));
  CHECK(installer.Busy());
  CHECK(!installer.Uninstall("ssx3"));  // one at a time
  installer.Update(entries);
  std::optional<InstallController::Finished> done;
  for (int i = 0; i < 500 && !done; ++i) {
    installer.Update(entries);
    done = installer.TakeFinished();
    if (!done) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  CHECK(done.has_value());
  if (done) {
    CHECK(done->ok);
    CHECK(done->uninstall);
  }
  CHECK(!installer.IsInstalled("ssx3"));
  CHECK(!installer.Busy());
  CHECK(entries[2].state == InstallState::NotInstalled);
  CHECK(!std::filesystem::exists(lib.root / "ssx3"));
  CHECK(std::filesystem::exists(lib.original));
}

SSX_TEST(UninstallAsksFirstAndCancelKeepsTheGame) {
  FakeLibrary lib;
  InstallController installer(lib.root.string(), {&games::ssx3::Importer()});
  installer.Start(false);
  AppHarness h(&installer);
  h.app->Main().Select(2);  // SSX 3
  h.app->OpenSettings(SettingsPage::Games);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> SSX 3 tab
  h.Press(false, true, false, false, false);  // -> Uninstall
  h.Press(false, false, false, false, true);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // Cancel is the focused, primary button
  CHECK(!h.app->DialogOpen());
  CHECK(h.app->InSettings());
  CHECK(installer.IsInstalled("ssx3"));
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::UninstallId());

  h.Press(false, false, false, false, true);  // ask again
  h.Frame();
  h.Press(false, false, true, false, false);  // Cancel -> Uninstall (buttons run right to left)
  h.Press(false, false, false, false, true);
  CHECK(!h.app->DialogOpen());
  for (int i = 0; i < 500 && installer.Busy(); ++i) {
    h.Frame();
    if (installer.Busy()) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  h.Frame();
  CHECK(!installer.IsInstalled("ssx3"));
  CHECK(h.app->Main().Entries()[2].state == InstallState::NotInstalled);
  CHECK(!h.app->DialogOpen());  // success needs no message
  CHECK(std::filesystem::exists(lib.original));
}

// --- Choosing a disc image ---------------------------------------------------
SSX_TEST(InstallDialogOffersAFilePickerAndCancelKeepsItOpen) {
  std::random_device rd;
  const auto root = std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()));
  {
    InstallController installer(root.string(), {&games::ssx3::Importer()});  // empty library
    installer.Start(false);
    AppHarness h(&installer);
    h.app->Main().Select(2);  // SSX 3, not installed here
    h.Frame();
    h.Press(false, false, false, true, false);  // list -> settings gear
    h.Press(false, true, false, false, false);  // -> Install
    h.Press(false, false, false, false, true);
    CHECK(h.app->DialogOpen());
    h.Frame();
    // No disc in a drive, so "Choose image..." is the focused, primary button.
    const AppResult r = h.Press(false, false, false, false, true);
    CHECK(r.action == AppAction::BrowseForImage);
    CHECK(h.app->DialogOpen());  // stays up while the system picker is open
    CHECK(h.Frame().action == AppAction::None);  // asked once, not every frame

    h.app->OnFileChosen("");  // cancelled in the picker
    h.Frame();
    CHECK(h.app->DialogOpen());

    h.app->OnFileChosen((root / "missing.iso").string());  // a file that can't be read
    h.Frame();
    CHECK(h.app->DialogOpen());  // replaced by the "can't be installed" message
    h.Press(false, false, false, false, true);  // OK
    CHECK(!h.app->DialogOpen());
    CHECK(!installer.Busy());
  }
  std::error_code ec;
  std::filesystem::remove_all(root, ec);
}

// --- Single Event lobby ------------------------------------------------------
namespace {
using Item = EventLobbyScreen::Item;

ui::InputFrame From(ui::InputSource source, bool cancel = false) {
  ui::InputFrame in;
  in.navSource = source;
  in.navCancel = cancel;
  return in;
}

// A press on a claimed (guest) controller, as the input mapper reports it.
ui::InputFrame Guest(ui::InputSource source, ui::NavButton button) {
  ui::InputFrame in;
  in.claimedNav.push_back({source, button});
  return in;
}
}  // namespace

SSX_TEST(LobbyContentListsOnlyInstalledGames) {
  const LobbyContent c = BuildLobbyContent(test::MockCatalog(), {});  // Tricky and SSX 3 installed; Blur copying
  CHECK_EQ(c.games.size(), 2u);
  if (c.games.size() == 2) {
    CHECK(c.games[0].id == "tricky");
    CHECK(c.games[1].id == "ssx3");
    CHECK(!c.games[1].maps.empty());
    CHECK(!c.games[1].characters.empty());
    CHECK(c.games[1].placeholderMaps);
    CHECK(c.games[1].placeholderCharacters);
  }
}

SSX_TEST(LobbyContentUsesTheListsAGameSupplies) {
  const std::vector<LobbyMap> courses = {{"Course A", "Peak 1"}, {"Course B", ""}};
  const LobbyContent c = BuildLobbyContent(test::MockCatalog(), {{"ssx3", courses, {}}, {"blur", {{"Not installed", ""}}, {}}});
  CHECK_EQ(c.games.size(), 2u);
  if (c.games.size() == 2) {
    CHECK(c.games[0].placeholderMaps);  // Tricky gave nothing
    CHECK(c.games[1].maps == courses);
    CHECK(!c.games[1].placeholderMaps);
    CHECK(c.games[1].placeholderCharacters);  // characters still stand-ins
  }
}

SSX_TEST(GameOptionsShowOnTheGamesPageAndAreSaved) {
  AppHarness h;
  h.app->SetGameOptions({{"ssx3", {{"skip_intros", "Skip intro videos", false}, {"debug_menu", "Enable debug menu", true}}}});
  h.app->OpenSettings(SettingsPage::Games);
  h.app->SettingsUi().SelectGame("ssx3");
  h.Frame();
  h.ctx.SetFocus(SettingsScreen::GameTabId("ssx3"));
  h.Frame();
  h.Press(false, true, false, false, false);  // tab -> first option
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameOptionId("ssx3", "skip_intros"));
  h.Press(false, false, false, false, true);  // turn it on
  CHECK(GameOptionValue(h.app->MutableSettings().gameOptions, "ssx3", "skip_intros", false));
  CHECK(GameOptionValue(h.app->MutableSettings().gameOptions, "ssx3", "debug_menu", true));  // untouched: the default
  h.Press(true, false, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("ssx3"));  // back up to the selected game

  Settings s;
  SetGameOptionValue(s.gameOptions, "ssx3", "skip_intros", true);
  SetGameOptionValue(s.gameOptions, "ssx", "debug_menu", false);
  CHECK(ParseSettings(SerializeSettings(s)) == s);
  std::vector<std::string> warnings;
  const Settings odd = ParseSettings("game.ssx3 = true\ngame.SSX3.x = true\ngame.ssx3.skip_intros = not valid\n", &warnings);
  CHECK(odd.gameOptions.empty());
  CHECK_EQ(warnings.size(), 3u);
  CHECK(GameOptionValue(ParseSettings("game.ssx3.skip_intros = on\n").gameOptions, "ssx3", "skip_intros", false));
}

SSX_TEST(LongGameOptionListsScrollWithTheFocus) {
  AppHarness h;
  GameOptionList list{"ssx3", {}};
  for (int i = 0; i < 24; ++i) {
    const std::string n = std::to_string(i);
    list.options.push_back({"option_" + n, "Option " + n, false, {}, "", i < 12 ? "First" : "Second"});
  }
  h.app->SetGameOptions({list});
  h.app->OpenSettings(SettingsPage::Games);
  h.app->SettingsUi().SelectGame("ssx3");
  h.Frame();
  h.ctx.SetFocus(SettingsScreen::GameTabId("ssx3"));
  h.Frame();
  // Every option can be reached, past the bottom of the screen and back to the tab.
  for (int i = 0; i < 24; ++i) {
    h.Press(false, true, false, false, false);
    CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameOptionId("ssx3", "option_" + std::to_string(i)));
  }
  h.Press(false, false, false, false, true);
  CHECK(GameOptionValue(h.app->MutableSettings().gameOptions, "ssx3", "option_23", false));
  for (int i = 0; i < 24; ++i) h.Press(true, false, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("ssx3"));
}

SSX_TEST(GameOptionsCanBeAChoice) {
  AppHarness h;
  GameOption distance{"render_distance", "Render distance", false, {{"original", "Original"}, {"far", "Far"}, {"maximum", "Maximum"}}, "original"};
  h.app->SetGameOptions({{"ssx3", {distance}}});
  SetGameOptionText(h.app->MutableSettings().gameOptions, "ssx3", "render_distance", "gone");  // no longer offered
  h.app->OpenSettings(SettingsPage::Games);
  h.app->SettingsUi().SelectGame("ssx3");
  h.Frame();
  h.ctx.SetFocus(SettingsScreen::GameOptionId("ssx3", "render_distance"));
  h.Frame();
  h.Press(false, false, false, true, false);  // from the default, Original -> Far
  CHECK(GameOptionText(h.app->MutableSettings().gameOptions, "ssx3", "render_distance", "") == "far");

  Settings s;
  SetGameOptionText(s.gameOptions, "ssx3", "render_distance", "very_far");
  CHECK(ParseSettings(SerializeSettings(s)) == s);
}

SSX_TEST(GameOptionsCanBeKeys) {
  AppHarness h;
  GameOption jump{"key_jump", "Jump", false, {}, "Space", "Keyboard", true, true};
  GameOption boost{"key_boost", "Boost", false, {}, "E", "Keyboard", true, true};
  h.app->SetGameOptions({{"ssx3", {jump, boost}}});
  h.app->OpenSettings(SettingsPage::Controls);
  h.app->SettingsUi().SelectGame("ssx3");
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> its tab
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("ssx3"));
  h.Press(false, false, true, false, false);  // beside the launcher's own
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId(SettingsScreen::kLauncherTab));
  CHECK(h.app->SettingsUi().SelectedGame() == "ssx3");  // the Games page keeps its game
  h.Press(false, false, false, true, false);
  h.Frame();  // the tab's rows are there from the next frame on
  const auto key = [&](const GameOption& o) { return GameOptionKey(h.app->GetSettings().gameOptions, "ssx3", o); };
  CHECK(key(jump) == platform::Key::Space);
  h.ctx.SetFocus(SettingsScreen::GameOptionId("ssx3", "key_jump"));
  h.Frame();
  h.Press(false, false, false, false, true);  // asks for a key
  CHECK(h.app->SettingsUi().CapturingKey());
  ui::InputFrame in;
  in.keyPressed = platform::Key::E;  // what the other one has: they swap
  h.Frame(in);
  h.Frame();
  CHECK(!h.app->SettingsUi().CapturingKey());
  CHECK(key(jump) == platform::Key::E);
  CHECK(key(boost) == platform::Key::Space);
  CHECK(ParseSettings(SerializeSettings(h.app->GetSettings())) == h.app->GetSettings());

  SetGameOptionText(h.app->MutableSettings().gameOptions, "ssx3", "key_boost", "nonsense");
  CHECK(key(boost) == platform::Key::E);  // no such key: the usual one
  h.ctx.SetFocus(SettingsScreen::ResetKeysId());
  h.Frame();
  h.Press(false, false, false, false, true);
  CHECK(h.app->GetSettings().gameOptions.empty());
  CHECK(key(jump) == platform::Key::Space);
}

SSX_TEST(SsxOnlineHasSettingsOfItsOwn) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Games);
  h.app->SettingsUi().SelectGame("online");
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> its tab
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId("online"));
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::OnlineRowId(SettingsScreen::OnlineRow::RenderDistance));
  h.Press(false, false, false, true, false);  // Original -> Far
  CHECK_EQ(h.app->GetSettings().online.renderDistance, 2);
  h.Press(false, true, false, false, false);
  h.Press(false, false, true, false, false);  // High -> Original
  CHECK(!h.app->GetSettings().online.fullRiderDetail);
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, false, true);
  CHECK(!h.app->GetSettings().online.namesShowThrough);
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, true, false);  // mph -> km/h
  CHECK(h.app->GetSettings().online.metricSpeed);
  CHECK(h.app->GetSettings().gameOptions.empty());  // the games' own are left alone

  h.app->SettingsUi().SetPage(SettingsPage::Mods);  // which it has no tab on
  h.Frame();
  CHECK(h.app->SettingsUi().SelectedGame() != "online");
}

SSX_TEST(ModsPageHasATabPerGame) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Mods);
  h.app->SettingsUi().SelectGame("ssx3");
  h.Frame();
  h.ctx.SetFocus(SettingsScreen::GameTabId("ssx3"));
  h.Frame();
  h.Press(false, false, false, true, false);  // along the tabs
  CHECK(h.app->SettingsUi().SelectedGame() != "ssx3");
  CHECK(h.app->SettingsUi().Page() == SettingsPage::Mods);
  h.Press(false, true, false, false, false);  // nothing below yet: stays on the tabs
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId(h.app->SettingsUi().SelectedGame()));
}

SSX_TEST(LobbyPicturesResolveAgainstTheInstallsArtFolder) {
  std::vector<GameEntry> entries = test::MockCatalog();
  const std::vector<GameEventLists> lists = {{"ssx3", {{"Course A", "", "courses/A.tga"}}, {{"Rider", "characters/rider.tga"}, {"No picture", ""}}}};
  CHECK(BuildLobbyContent(entries, lists).games[1].maps[0].image.empty());  // no art folder known: no picture
  for (GameEntry& e : entries) {
    if (e.id == "ssx3") e.artDir = "lib/ssx3/v/art";
  }
  const LobbyContent c = BuildLobbyContent(entries, lists);
  CHECK(c.games[1].maps[0].image == platform::JoinPath("lib/ssx3/v/art", "courses/A.tga"));
  CHECK(c.games[1].characters[0].image == platform::JoinPath("lib/ssx3/v/art", "characters/rider.tga"));
  CHECK(c.games[1].characters[1].image.empty());
}

SSX_TEST(Ssx3SuppliesItsEventCourses) {
  const std::vector<games::ssx3::EventCourse>& courses = games::ssx3::EventCourses();
  CHECK(!courses.empty());
  CHECK_EQ(courses.size(), 23u);  // 17 courses, and a race and a jam down each peak
  CHECK(std::string(courses.front().code) == "ARA1");
  CHECK(std::string(courses.front().name) == "Snow Jam");
  for (const games::ssx3::EventCourse& course : courses) CHECK(course.peak >= 1 && course.peak <= 3);

  const std::vector<games::ssx3::EventCharacter>& characters = games::ssx3::EventCharacters();
  CHECK_EQ(characters.size(), 30u);
  // Every rider by id, 0 to 29, so a rider's place in the list is its id.
  for (size_t i = 0; i < characters.size(); ++i) CHECK_EQ(characters[i].id, static_cast<int>(i));
  CHECK(std::string(characters[0].name) == "Moby Jones");      // CHARDB's first record
  CHECK(std::string(characters[19].name) == "Svelte Luther");  // same executable name as Luther
}

// The race and the showoff down the same peak are two entries for one content id.
SSX_TEST(MapsListedForEachKindOfEventFollowIt) {
  using launcher::EventType;
  const std::vector<launcher::LobbyMap> maps = {{.name = "Hill", .contentId = "a", .event = EventType::Race},
                                                {.name = "Peak Race", .contentId = "p", .event = EventType::Race},
                                                {.name = "Peak Jam", .contentId = "p", .event = EventType::Slopestyle},
                                                {.name = "Bare", .event = EventType::Race},
                                                {.name = "Bare Too", .event = EventType::Slopestyle}};
  CHECK_EQ(launcher::MapFor(maps, 1, EventType::Slopestyle), 2);
  CHECK_EQ(launcher::MapFor(maps, 2, EventType::Race), 1);
  CHECK_EQ(launcher::MapFor(maps, 2, EventType::Slopestyle), 2);
  CHECK_EQ(launcher::MapFor(maps, 0, EventType::Slopestyle), 0);  // any kind can be held on it
  CHECK_EQ(launcher::MapFor(maps, 3, EventType::Slopestyle), 3);  // no content: nothing to do with each other
  CHECK_EQ(launcher::MapFor(maps, 9, EventType::Race), 9);
  CHECK(launcher::HasMapForEach(maps, 1) && launcher::HasMapForEach(maps, 2));
  CHECK(!launcher::HasMapForEach(maps, 0) && !launcher::HasMapForEach(maps, 3) && !launcher::HasMapForEach(maps, -1));

  AppHarness h;
  h.app->SetEventLists({{.gameId = "ssx3", .maps = maps, .characters = {{.name = "Mac", .contentId = "ssx3/rider/mac"}}}});
  h.app->OpenSingleEvent();
  h.Frame();
  EventLobbyScreen& lobby = h.app->LobbyUi();
  CHECK(lobby.PickMap("p") && lobby.MapName() == "Peak Race");
  lobby.SetEventType(EventType::Slopestyle);
  CHECK(lobby.MapName() == "Peak Jam");
  CHECK(lobby.PickMap("a") && lobby.PickMap("p") && lobby.MapName() == "Peak Jam");
  lobby.SetEventType(EventType::Race);
  CHECK(lobby.MapName() == "Peak Race");
}

SSX_TEST(SingleEventOpensTheLobbyAndBackReturns) {
  AppHarness h;
  h.app->OpenOnline();
  h.Frame();
  h.Frame();
  h.Press(false, true, false, false, false);  // Online Play -> Direct Connect
  h.Press(false, true, false, false, false);  // -> Single Event
  h.Press(false, false, false, false, true);
  CHECK(h.app->InLobby());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Game));
  CHECK_EQ(h.app->LobbyUi().Content().games.size(), 2u);
  h.Frame(From(ui::kKeyboardSource, true));  // back
  CHECK(h.app->InOnline());
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::ModeId(OnlineMode::SingleEvent));
}

SSX_TEST(LobbyStartsAnEventOnTheMapsCourse) {
  AppHarness h;
  h.app->SetEventLists({{"tricky", {{"Course A", "", "", "tricky/course/A"}, {"Course B", "", ""}}, {{"Rider", "", "tricky/rider/one"}}}});
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  CHECK_EQ(h.app->LobbyUi().MapContentId(), "tricky/course/A");
  h.ctx.SetFocus(EventLobbyScreen::StartId());
  h.Frame();
  const AppResult started = h.Press(false, false, false, false, true);
  CHECK(started.action == AppAction::StartEvent);
  CHECK_EQ(started.courseId, "tricky/course/A");
  CHECK_EQ(started.characterId, "tricky/rider/one");
  CHECK_EQ(started.gameId, "tricky");
  CHECK(h.app->InLobby());  // which the event comes back to
  h.app->OnEventFailed("No such file");
  h.Frame();
  h.Press(false, false, false, false, true);  // the message's only button
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::StartId());
}

SSX_TEST(LobbyRemembersTheLastCharacter) {
  const std::vector<GameEventLists> lists = {{"tricky", {{"Course A", "", "", "tricky/course/A"}}, {{"One", "", "tricky/rider/one"}, {"Two", "", "tricky/rider/two"}, {"Three", "", ""}}}};
  std::string saved;
  {
    AppHarness h;
    h.app->SetEventLists(lists);
    h.app->OpenSingleEvent();
    h.Frame();
    h.Frame();
    CHECK_EQ(h.app->LobbyUi().CharacterContentId(0), "tricky/rider/one");
    CHECK(h.app->GetSettings().online.character.empty());  // nobody was chosen
    h.ctx.SetFocus(EventLobbyScreen::ItemId(Item::Character));
    h.Press(false, false, false, false, true);
    h.Frame();
    h.Press(false, false, false, true, false);  // right
    h.Press(false, false, false, false, true);
    CHECK_EQ(h.app->LobbyUi().CharacterContentId(0), "tricky/rider/two");
    saved = h.app->GetSettings().online.character;
    CHECK_EQ(saved, "tricky/rider/two");
    h.app->OpenSingleEvent();  // again
    CHECK_EQ(h.app->LobbyUi().CharacterContentId(0), "tricky/rider/two");
  }
  // The next time the launcher starts, also when the game's lists come late.
  AppHarness h;
  h.app->MutableSettings().online.character = saved;
  h.app->OpenSingleEvent();
  h.Frame();
  CHECK_EQ(h.app->GetSettings().online.character, saved);
  h.app->SetEventLists(lists);
  CHECK_EQ(h.app->LobbyUi().CharacterContentId(0), "tricky/rider/two");
  // Who isn't there any more is only passed over.
  h.app->MutableSettings().online.character = "gone/rider/x";
  h.app->OpenSingleEvent();
  h.Frame();
  CHECK_EQ(h.app->LobbyUi().CharacterContentId(0).substr(0, 7), "tricky/");
  CHECK_EQ(h.app->GetSettings().online.character, "gone/rider/x");
}

SSX_TEST(LobbySaysSoWhenAMapCannotBePlayed) {
  AppHarness h;
  h.app->OpenSingleEvent();  // stand-in maps, which nothing can load
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::StartId());
  h.Frame();
  CHECK(h.app->LobbyUi().MapContentId().empty());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None);
}

SSX_TEST(LobbyChoicesCycleWithLeftAndRight) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);   // Tricky -> SSX 3
  CHECK_EQ(h.app->LobbyUi().Game(), 1);
  h.Press(false, false, true, false, false);   // and back
  CHECK_EQ(h.app->LobbyUi().Game(), 0);
  h.Press(false, false, true, false, false);   // wraps to the last game
  CHECK_EQ(h.app->LobbyUi().Game(), 1);
  // Changing the game keeps the map and character: they mix across games.
  CHECK(h.app->LobbyUi().Seat(0).character == (CharacterChoice{0, 0}));
  CHECK(h.app->LobbyUi().Map() == (MapChoice{0, 0}));
}

SSX_TEST(LobbySaysWhatOfAMixCannotBePlayedYet) {
  AppHarness h;
  GameEventLists listed{"tricky", {{"Garibaldi", "", "", "tricky/course/gari"}}, {{"Eddie", ""}}};
  listed.listedOnly = true;
  h.app->SetEventLists({listed, {"ssx3", {{"One", "", "", "ssx3/course/one"}}, {{"Mac", "", "ssx3/rider/mac"}}}});
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  EventLobbyScreen& lobby = h.app->LobbyUi();
  CHECK_EQ(lobby.Game(), 1);  // the first that has something to play, not only something listed
  CHECK(lobby.CanPlay() && lobby.NotYet().empty());
  // Whoever rode as somebody of a game that can't be played yet still plays the one that can.
  lobby.SetLastCharacter("tricky/rider/eddie");
  CHECK_EQ(lobby.Game(), 1);
  h.Press(false, false, true, false, false);  // the other game, with the same map and character
  CHECK_EQ(lobby.Game(), 0);
  CHECK_EQ(lobby.MapContentId(), "ssx3/course/one");
  CHECK_EQ(lobby.CharacterContentId(0), "ssx3/rider/mac");
  CHECK(!lobby.CanPlay() && !lobby.NotYet().empty());
  h.ctx.SetFocus(EventLobbyScreen::StartId());
  h.Frame();
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // OK
  h.ctx.SetFocus(EventLobbyScreen::ItemId(Item::Game));
  h.Frame();
  h.Press(false, false, false, true, false);
  CHECK(lobby.NotYet().empty());
  // Its map can be ridden by the other game's rules.
  CHECK(lobby.PickMap("tricky/course/gari"));
  CHECK(lobby.CanPlay() && lobby.NotYet().empty());
  CHECK(lobby.PickGame("ssx3") && !lobby.PickGame("nothing"));
  CHECK(lobby.PickMap("ssx3/course/one"));
  // A character that is only listed: the event could be played, but not by them.
  h.ctx.SetFocus(EventLobbyScreen::ItemId(Item::Character));
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::CharacterTabId(0));
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::CharacterEntryId(0));
  h.Frame();
  h.Press(false, false, false, false, true);
  CHECK_EQ(lobby.CharacterName(0), "Eddie");
  CHECK(lobby.CanPlay() && !lobby.NotYet().empty());
  h.ctx.SetFocus(EventLobbyScreen::StartId());
  h.Frame();
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None);
}

SSX_TEST(LobbyStartsWithTheGameOfTheLastCharacter) {
  AppHarness h;
  h.app->MutableSettings().online.character = "ssx3/rider/mac";
  h.app->SetEventLists({{"tricky", {{"One", "", "", "tricky/course/one"}}, {{"Mac", "", "tricky/rider/mac"}}},
                        {"ssx3", {{"One", "", "", "ssx3/course/one"}}, {{"Zoe", "", "ssx3/rider/zoe"}, {"Mac", "", "ssx3/rider/mac"}}}});
  h.app->OpenSingleEvent();
  h.Frame();
  CHECK_EQ(h.app->LobbyUi().Game(), 1);
  CHECK_EQ(h.app->LobbyUi().CharacterContentId(0), "ssx3/rider/mac");
}

SSX_TEST(TrickySuppliesItsEventCoursesAndRiders) {
  const std::vector<games::tricky::EventCourse>& courses = games::tricky::EventCourses();
  CHECK_EQ(courses.size(), 10u);
  CHECK(std::string(courses.front().name) == "Garibaldi");
  std::set<std::string> codes;
  std::set<int> ids;
  for (const games::tricky::EventCourse& course : courses) codes.insert(course.code), ids.insert(course.id);
  CHECK_EQ(codes.size(), courses.size());
  CHECK_EQ(ids.size(), courses.size());
  const std::vector<games::tricky::EventCharacter>& characters = games::tricky::EventCharacters();
  CHECK_EQ(characters.size(), 13u);
  for (const games::tricky::EventCharacter& c : characters) CHECK_EQ(c.cheat, c.id == 12);  // Mix Master Mike
  for (size_t i = 0; i < characters.size(); ++i) CHECK_EQ(characters[i].id, static_cast<int>(i));
}

SSX_TEST(SsxSuppliesItsEventCoursesAndRiders) {
  const std::vector<games::ssx::EventCourse>& courses = games::ssx::EventCourses();
  CHECK_EQ(courses.size(), 8u);
  std::set<std::string> codes;
  std::set<int> ids;
  for (const games::ssx::EventCourse& course : courses) codes.insert(course.code), ids.insert(course.id);
  CHECK_EQ(codes.size(), courses.size());
  CHECK_EQ(ids.size(), courses.size());
  const std::vector<games::ssx::EventCharacter>& characters = games::ssx::EventCharacters();
  CHECK_EQ(characters.size(), 8u);
  for (size_t i = 0; i < characters.size(); ++i) CHECK_EQ(characters[i].id, static_cast<int>(i));
}

SSX_TEST(CharacterPopupHasPortraitsAndATabPerGame) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  for (int i = 0; i < 2; ++i) h.Press(false, true, false, false, false);  // -> Character
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Character));
  h.Press(false, false, false, false, true);
  CHECK(h.app->LobbyUi().CharacterPickerOpen());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::CharacterEntryId(0));  // on the current character
  h.Press(false, false, false, true, false);  // along the row
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::CharacterEntryId(1));
  h.Press(false, true, false, false, false);  // down a row (five to a row)
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::CharacterEntryId(6));
  h.Press(true, false, false, false, false);
  h.Press(true, false, false, false, false);  // up to the tabs
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::CharacterTabId(0));
  h.Press(false, false, false, true, false);  // Tricky -> SSX 3
  CHECK_EQ(h.app->LobbyUi().PickerTab(), 1);
  h.Press(false, false, false, true, false);  // -> Custom: empty, focus stays on the tab
  CHECK_EQ(h.app->LobbyUi().PickerTab(), 2);
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::CharacterTabId(2));
  h.Press(false, false, true, false, false);  // back to SSX 3
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, true, false);
  h.Press(false, false, false, true, false);  // third character
  h.Press(false, false, false, false, true);  // pick
  CHECK(!h.app->LobbyUi().CharacterPickerOpen());
  CHECK(h.app->LobbyUi().Seat(0).character == (CharacterChoice{1, 2}));
  CHECK(h.app->LobbyUi().CharacterSourceName(0) == "SSX 3");
  CHECK_EQ(h.app->LobbyUi().Game(), 0);  // the event's game is unchanged
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Character));

  // Back closes the popup without changing the pick.
  h.Press(false, false, false, false, true);
  h.Frame();
  h.Press(false, false, false, true, false);
  h.Frame(From(ui::kKeyboardSource, true));
  CHECK(!h.app->LobbyUi().CharacterPickerOpen());
  CHECK(h.app->InLobby());
  CHECK(h.app->LobbyUi().Seat(0).character == (CharacterChoice{1, 2}));
}

SSX_TEST(PickersScrollWithTheWheelAndTheScrollBar) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  h.Press(false, true, false, false, false);  // Game -> Map
  h.Press(false, false, false, false, true);  // open the dropdown: ten stand-in maps, seven shown
  h.Frame();
  CHECK_EQ(h.app->LobbyUi().PickerScroll(), 0);

  ui::InputFrame wheel;
  wheel.mousePos = {400, 600};  // over the list
  wheel.wheel = -1.0f;          // towards the user: down
  h.Frame(wheel);
  CHECK_EQ(h.app->LobbyUi().PickerScroll(), 1);
  h.Frame(wheel);
  h.Frame(wheel);
  h.Frame(wheel);
  CHECK_EQ(h.app->LobbyUi().PickerScroll(), 3);  // stops at the end
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::MapEntryId(0));  // the wheel never moves focus
  h.Frame();
  CHECK_EQ(h.app->LobbyUi().PickerScroll(), 3);  // and focus does not pull the list back

  // Drag the scroll bar (right edge of the list) to the top.
  ui::InputFrame press;
  press.mousePos = {704, 800};
  press.mousePressed = press.mouseDown = true;
  h.Frame(press);
  ui::InputFrame drag;
  drag.mousePos = {704, 400};
  drag.mouseMoved = drag.mouseDown = true;
  h.Frame(drag);
  CHECK_EQ(h.app->LobbyUi().PickerScroll(), 0);
  ui::InputFrame release;
  release.mousePos = {704, 400};
  release.mouseReleased = true;
  h.Frame(release);
  CHECK(h.app->LobbyUi().MapPickerOpen());  // the bar is not a click outside the panel

  // A wheel over the character popup scrolls its rows.
  h.Press(false, false, false, false, false, true);  // close the dropdown
  h.Frame();
  h.Press(false, true, false, false, false);  // -> Character
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(h.app->LobbyUi().CharacterPickerOpen());
  wheel.mousePos = {960, 540};
  h.Frame(wheel);
  CHECK_EQ(h.app->LobbyUi().PickerScroll(), 0);  // eight stand-ins: two rows, nothing to scroll
}

SSX_TEST(MapDropdownHasATabPerGameAndCustom) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  CHECK(h.app->LobbyUi().Map() == (MapChoice{0, 0}));
  CHECK(h.app->LobbyUi().MapSourceName() == "SSX Tricky");
  h.Press(false, true, false, false, false);  // Game -> Map
  h.Press(false, false, false, false, true);  // open the dropdown
  CHECK(h.app->LobbyUi().MapPickerOpen());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::MapEntryId(0));  // on the selected map
  for (int i = 0; i < 8; ++i) h.Press(false, true, false, false, false);  // past the visible rows
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::MapEntryId(8));
  for (int i = 0; i < 9; ++i) h.Press(true, false, false, false, false);  // back up to the tabs
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::MapTabId(0));
  h.Press(false, false, false, true, false);  // Tricky -> SSX 3
  CHECK_EQ(h.app->LobbyUi().PickerTab(), 1);
  h.Press(false, false, false, true, false);  // -> Custom, the last tab
  CHECK_EQ(h.app->LobbyUi().PickerTab(), 2);
  h.Press(false, true, false, false, false);  // Custom has no maps yet: focus stays on its tab
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::MapTabId(2));
  h.Press(false, false, true, false, false);  // back to SSX 3
  h.Press(false, true, false, false, false);
  h.Press(false, true, false, false, false);  // second map
  h.Press(false, false, false, false, true);  // pick it
  CHECK(!h.app->LobbyUi().MapPickerOpen());
  CHECK(h.app->LobbyUi().Map() == (MapChoice{1, 1}));
  CHECK(h.app->LobbyUi().MapSourceName() == "SSX 3");
  CHECK_EQ(h.app->LobbyUi().Game(), 0);  // a map from another game doesn't change the event's game
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Map));

  // Back closes the dropdown without changing the map, then leaves focus on Map.
  h.Press(false, false, false, false, true);
  CHECK(h.app->LobbyUi().MapPickerOpen());
  h.Frame();
  h.Press(false, true, false, false, false);
  h.Frame(From(ui::kKeyboardSource, true));
  CHECK(!h.app->LobbyUi().MapPickerOpen());
  CHECK(h.app->InLobby());
  CHECK(h.app->LobbyUi().Map() == (MapChoice{1, 1}));
}

SSX_TEST(EventSettingsReplaceTheListAndBackReturns) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  for (int i = 0; i < 4; ++i) h.Press(false, true, false, false, false);  // -> Event settings
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::EventSettings));
  h.Press(false, false, false, false, true);
  CHECK(h.app->LobbyUi().InEventSettings());
  h.Frame();
  h.Press(false, false, false, true, false);  // Race -> Slopestyle
  CHECK(h.app->LobbyUi().Settings().type == EventType::Slopestyle);
  h.Press(false, true, false, false, false);  // -> Opponents
  CHECK_EQ(h.app->LobbyUi().Settings().opponents, 5);  // a full field by default
  h.Press(false, false, true, false, false);  // 5 -> 4
  CHECK_EQ(h.app->LobbyUi().Settings().opponents, 4);
  h.Frame(From(ui::kKeyboardSource, true));    // back closes the settings, not the lobby
  CHECK(!h.app->LobbyUi().InEventSettings());
  CHECK(h.app->InLobby());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::EventSettings));
}

SSX_TEST(ModifiersHaveAPageOfTheEventSettings) {
  AppHarness h;
  GameEventLists game{"tricky", {{"One", "", "", "tricky/course/one"}}, {{"Mac", "", "tricky/rider/mac"}}};
  game.options = {{"abilities", "Abilities", {{"0", "Own", ""}, {"1", "All", ""}}, "0"}, {"boost", "Boost", {{"usual", "Usual", ""}, {"none", "None", ""}}, "usual", false, true}};
  h.app->SetEventLists({game});
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  EventLobbyScreen& lobby = h.app->LobbyUi();
  h.ctx.SetFocus(EventLobbyScreen::ItemId(Item::EventSettings));
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::ModifiersId());
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(lobby.InModifiers());
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::OptionId("boost"));
  h.Press(false, false, false, true, false);
  CHECK_EQ(lobby.Choices().at("boost"), "none");
  CHECK_EQ(lobby.Choices().size(), 1u);
  h.Frame(From(ui::kKeyboardSource, true));  // back to the settings they are part of, then to the lobby
  h.Frame();
  CHECK(lobby.InEventSettings());
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ModifiersId());
  h.Frame(From(ui::kKeyboardSource, true));
  h.Frame();
  CHECK(!lobby.InEventSettings() && !lobby.InModifiers() && h.app->InLobby());
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::EventSettings));
}

// What was set for playing alone isn't on in a party, and the other way round.
SSX_TEST(ModifiersStayInTheirOwnKindOfLobby) {
  AppHarness h;
  GameEventLists game{"ssx3", {{"One", "", "", "ssx3/course/one"}}, {{"Mac", "", "ssx3/rider/mac"}}};
  game.options = {{"boost", "Boost", {{"usual", "Usual", ""}, {"none", "None", ""}, {"endless", "Endless", ""}}, "usual", false, true}};
  h.app->SetEventLists({game});
  EventLobbyScreen& lobby = h.app->LobbyUi();
  PartyView party;
  party.state = PartyView::State::Open;
  party.most = 8;
  party.gameId = "ssx3", party.courseId = "ssx3/course/one";
  party.choices = {{"boost", "endless"}};
  party.players = {{.name = "Mac", .host = true, .canPlay = true}, {.name = "Zoe", .me = true, .canPlay = true}};
  lobby.Reset(LobbyKind::Online);
  lobby.SetParty(party);  // somebody else's
  CHECK_EQ(lobby.Choices().at("boost"), "endless");
  lobby.Reset(LobbyKind::SingleEvent);
  CHECK(lobby.Choices().empty());
  lobby.Reset(LobbyKind::Online);
  CHECK(lobby.Choices().empty());  // nor are they on in one of their own afterwards
  lobby.Reset(LobbyKind::SingleEvent);
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::ItemId(Item::EventSettings));
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::ModifiersId());
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  h.Press(false, false, false, true, false);
  CHECK_EQ(lobby.Choices().at("boost"), "none");
  lobby.Reset(LobbyKind::Online);
  CHECK(lobby.Choices().empty());
  lobby.Reset(LobbyKind::SingleEvent);
  CHECK_EQ(lobby.Choices().at("boost"), "none");
}

SSX_TEST(WhoJoinsSeesTheModifiersButCannotChangeThem) {
  AppHarness h;
  GameEventLists game{"ssx3", {{"One", "", "", "ssx3/course/one"}}, {{"Mac", "", "ssx3/rider/mac"}}};
  game.options = {{"boost", "Boost", {{"usual", "Usual", ""}, {"none", "None", ""}}, "usual", false, true}};
  h.app->SetEventLists({game});
  h.app->OpenDirectConnect();
  PartyView party;
  party.state = PartyView::State::Open;
  party.host = false;
  party.most = 8;
  party.players = {{.name = "Mac", .host = true, .canPlay = true}, {.name = "Zoe", .me = true, .canPlay = true}};
  party.gameId = "ssx3", party.courseId = "ssx3/course/one";
  party.choices = {{"boost", "none"}};
  h.app->SetParty(party);
  h.Frame();
  h.Frame();
  EventLobbyScreen& lobby = h.app->LobbyUi();
  h.ctx.SetFocus(EventLobbyScreen::ItemId(Item::EventSettings));
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(lobby.InEventSettings());
  h.Press(false, false, false, true, false);  // nor the kind of event
  CHECK(lobby.Settings().type == EventType::Race);
  h.ctx.SetFocus(EventLobbyScreen::ModifiersId());
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(lobby.InModifiers());
  h.Press(false, false, false, true, false);
  CHECK_EQ(lobby.Choices().at("boost"), "none");
}

SSX_TEST(SecondControllerJoinsWithStartAndLeavesWithBack) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame(From(ui::kKeyboardSource));  // the host is on the keyboard
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 1);

  ui::InputFrame join;
  join.startPressed = {5};  // gamepad 4
  h.Frame(join);
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 2);
  CHECK_EQ(h.app->LobbyUi().Seat(1).source, 5u);
  CHECK(h.app->LobbyUi().Seat(1).character != h.app->LobbyUi().Seat(0).character);
  h.Frame(join);  // pressing Start again does nothing
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 2);

  CHECK(h.app->ClaimedSources() == std::vector<ui::InputSource>{5});

  // The guest picks their own character on their controller; the host's menu doesn't move.
  const ui::WidgetId hostFocus = h.ctx.FocusedId();
  const CharacterChoice hostCharacter = h.app->LobbyUi().Seat(0).character;
  const int guestCharacter = h.app->LobbyUi().Seat(1).character.index;
  h.Frame(Guest(5, ui::NavButton::Right));
  CHECK_EQ(h.app->LobbyUi().Seat(1).character.index, guestCharacter + 1);
  h.Frame(Guest(5, ui::NavButton::Left));
  h.Frame(Guest(5, ui::NavButton::Left));
  CHECK_EQ(h.app->LobbyUi().Seat(1).character.index, guestCharacter - 1);
  CHECK(h.app->LobbyUi().Seat(0).character == hostCharacter);
  CHECK_EQ(h.ctx.FocusedId(), hostFocus);

  h.Frame(Guest(5, ui::NavButton::Cancel));  // the guest's back button
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 1);
  CHECK(h.app->ClaimedSources().empty());
  CHECK(h.app->InLobby());  // only the guest left

  h.Frame(join);
  ui::InputFrame unplug;
  unplug.disconnected = {5};
  h.Frame(unplug);
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 1);
}

SSX_TEST(TheHostsOwnControllerCannotJoinAsAGuest) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame(From(3));  // host driving the menus with gamepad 2
  ui::InputFrame start = From(3);
  start.startPressed = {3};
  h.Frame(start);
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 1);
  ui::InputFrame keyboard;
  keyboard.startPressed = {ui::kKeyboardSource};
  h.Frame(keyboard);
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 1);
}

SSX_TEST(LobbyOpensLeaderboardAndStartExplainsWhatIsMissing) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  for (int i = 0; i < 5; ++i) h.Press(false, true, false, false, false);  // -> Leaderboard
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Leaderboard));
  h.Press(false, false, false, false, true);
  CHECK(h.app->InLeaderboards() && h.app->LobbyOpen());
  h.Frame();
  h.Press(false, false, false, false, false, true);  // Back
  CHECK(h.app->InLobby());
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Leaderboard));
  h.Frame();  // the list registers again
  h.Press(false, true, false, false, false);  // down to Start, bottom right
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::StartId());
  h.Press(false, false, false, false, true);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // OK
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::StartId());
}

SSX_TEST(LobbyOutfitsSaysWhenThereAreNone) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  for (int i = 0; i < 3; ++i) h.Press(false, true, false, false, false);  // -> Outfits
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Outfits));
  h.Press(false, false, false, false, true);
  CHECK(h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // OK
  CHECK(!h.app->DialogOpen());
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Outfits));
}

namespace {

// Two lists: hats (one of them can't be worn), and one thing to wear.
struct TestOutfits final : OutfitSource {
  std::string name = "Somebody";
  std::vector<Row> rows;
  int pressed = 0;
  const std::string& Name() const override { return name; }
  const std::vector<Row>& List(int id) override {
    if (id == kTop) rows = {{.id = 1, .name = "Hats", .opens = true}, {.id = 2, .name = "Scarf", .worn = pressed == 2}};
    else rows = {{.id = 11, .name = "Cap"}, {.id = 12, .name = "Anvil", .allowed = false}};
    return rows;
  }
  bool Press(int id) override { return pressed = id, true; }
  const render::CanvasImage* Picture(Vec2, const Rect&, int, int) override { return nullptr; }
  bool Changing() const override { return true; }
};

}  // namespace

SSX_TEST(OutfitScreenOpensListsAndPutsThingsOn) {
  AppHarness h;
  TestOutfits outfits;
  h.app->OpenOutfits(outfits);
  CHECK(!h.app->InOutfits());  // only from the lobby
  h.app->OpenSingleEvent();
  h.Frame();
  h.app->OpenOutfits(outfits);
  h.Frame();
  h.Frame();
  CHECK(h.app->InOutfits());
  CHECK_EQ(h.ctx.FocusedId(), OutfitScreen::RowId(1));
  h.Press(false, false, false, false, true);  // into the hats
  h.Frame();
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), OutfitScreen::RowId(11));
  h.Press(false, false, false, false, true);
  CHECK_EQ(outfits.pressed, 11);
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, false, true);  // that one can't be worn
  CHECK_EQ(outfits.pressed, 11);
  h.Press(false, false, false, false, false, true);  // Back: the list it is in, then the lobby
  h.Frame();
  CHECK(h.app->InOutfits());
  CHECK_EQ(h.ctx.FocusedId(), OutfitScreen::RowId(1));
  h.Press(false, false, false, false, false, true);
  CHECK(h.app->InLobby());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Outfits));
  h.app->OnNoOutfits("They have none.");
  CHECK(h.app->DialogOpen());
}

// The same menu as their own game has it: hats one at a time.
struct OwnOutfits final : OutfitSource {
  Own state = Own::Coming;
  std::vector<Row> rows;
  std::vector<Spot> spots;
  int worn = 11, shownList = -2, shownRow = -2;
  std::string name = "Somebody";
  const std::string& Name() const override { return name; }
  const std::vector<Row>& List(int id) override {
    if (id == kTop) rows = {{.id = 1, .name = "Hats", .opens = true}, {.id = 2, .name = "Boards", .opens = true}};
    else rows = {{.id = 11, .name = "Cap", .worn = worn == 11}, {.id = 12, .name = "Anvil", .allowed = false}, {.id = 13, .name = "Crown", .worn = worn == 13}};
    return rows;
  }
  bool Press(int id) override { return worn = id, true; }
  const render::CanvasImage* Picture(Vec2, const Rect&, int, int) override { return nullptr; }
  bool Changing() const override { return false; }
  Own OwnScreen() const override { return state; }
  bool OneByOne(int list) const override { return list != kTop; }
  const std::vector<Spot>& DrawOwn(render::Canvas&, Vec2, int list, int row) override {
    shownList = list, shownRow = row;
    spots.clear();
    if (list == kTop) spots = {{Spot::Does::Row, 1, Rect(500, 100, 200, 40)}, {Spot::Does::Row, 2, Rect(500, 150, 200, 40)}};
    return spots;
  }
};

SSX_TEST(OutfitScreenOfACharactersOwnGame) {
  AppHarness h;
  OwnOutfits outfits;
  h.app->OpenSingleEvent();
  h.Frame();
  h.app->OpenOutfits(outfits);
  h.Frame();
  CHECK(h.app->InOutfits());  // it waits for it
  CHECK_EQ(outfits.shownList, -2);
  outfits.state = OutfitSource::Own::There;
  h.Frame();
  h.Frame();
  CHECK_EQ(outfits.shownRow, 1);
  h.Press(false, true, false, false, false);
  h.Frame();
  CHECK_EQ(outfits.shownRow, 2);
  h.Press(false, false, false, false, true);  // into it, at what is worn
  h.Frame();
  CHECK_EQ(outfits.shownList, 2);
  CHECK_EQ(outfits.shownRow, 11);
  h.Press(false, false, true, false, false);  // the first one
  CHECK_EQ(outfits.worn, 11);
  h.Press(false, false, false, true, false);  // past the one that can't be worn, and on at once
  h.Frame();
  CHECK_EQ(outfits.worn, 13);
  CHECK_EQ(outfits.shownRow, 13);
  h.Press(false, false, false, false, false, true);  // Back: as before
  h.Frame();
  CHECK_EQ(outfits.worn, 11);
  CHECK_EQ(outfits.shownList, OutfitSource::kTop);
  CHECK_EQ(outfits.shownRow, 2);
  h.Press(false, false, false, false, true);
  h.Frame();
  h.Press(false, false, false, true, false);
  h.Press(false, false, false, false, true);  // that one is kept
  h.Frame();
  CHECK_EQ(outfits.worn, 13);
  CHECK_EQ(outfits.shownList, OutfitSource::kTop);
  h.Press(false, false, false, false, false, true);
  CHECK(h.app->InLobby());
  h.app->OpenOutfits(outfits);
  outfits.state = OutfitSource::Own::Coming;
  h.Frame();
  h.Press(false, false, false, false, false, true);  // nobody has to wait for it
  CHECK(h.app->InLobby());
}

// A list with more in it than its game's screen has rows for.
SSX_TEST(OutfitScreenGoesThroughLongLists) {
  struct Long final : OutfitSource {
    std::vector<Row> rows;
    std::vector<Spot> spots;
    int shownRow = kTop, first = 0;
    std::string name = "Somebody";
    const std::string& Name() const override { return name; }
    const std::vector<Row>& List(int) override {
      rows.clear();
      for (int i = 0; i < 12; ++i) rows.push_back({.id = i, .name = "Hat"});
      return rows;
    }
    bool Press(int) override { return true; }
    const render::CanvasImage* Picture(Vec2, const Rect&, int, int) override { return nullptr; }
    bool Changing() const override { return false; }
    Own OwnScreen() const override { return Own::There; }
    bool OneByOne(int) const override { return false; }
    const std::vector<Spot>& DrawOwn(render::Canvas&, Vec2, int, int row) override {
      shownRow = row;
      first = std::clamp(first, row - 3, row);
      spots.clear();
      for (int i = 0; i < 12; ++i) spots.push_back({Spot::Does::Row, i, Rect(100, 200.0f + 40.0f * static_cast<float>(i - first), 200, 40), i >= first && i < first + 4});
      spots.push_back({Spot::Does::Previous, 0, Rect(320, 160, 30, 30)});
      spots.push_back({Spot::Does::Next, 0, Rect(320, 370, 30, 30)});
      return spots;
    }
  } outfits;
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.app->OpenOutfits(outfits);
  h.Frame();
  h.Frame();
  CHECK_EQ(outfits.shownRow, 0);
  for (int i = 0; i < 6; ++i) h.Press(false, true, false, false, false), h.Frame();
  CHECK_EQ(outfits.shownRow, 6);
  CHECK_EQ(outfits.first, 3);
  for (int i = 0; i < 9; ++i) h.Press(false, true, false, false, false), h.Frame();
  CHECK_EQ(outfits.shownRow, 11);  // the end
  h.Press(true, false, false, false, false);
  h.Frame();
  CHECK_EQ(outfits.shownRow, 10);
  // The mouse gets to the others by the wheel over the list, or the arrows beside it.
  ui::InputFrame wheel;
  wheel.mousePos = {150, 210};
  wheel.wheel = 1.0f;
  h.Frame(wheel);
  h.Frame();
  CHECK_EQ(outfits.shownRow, 9);
  ui::InputFrame arrow;
  arrow.mouseMoved = arrow.mousePressed = arrow.mouseDown = true;
  arrow.mousePos = {335, 385};
  h.Frame(arrow);
  arrow.mousePressed = arrow.mouseDown = false, arrow.mouseReleased = true;
  h.Frame(arrow);
  h.Frame();
  CHECK_EQ(outfits.shownRow, 10);
}

SSX_TEST(LobbyStartIsRightOfTheRowsAndTheCloseButtonOnlyForTheMouse) {
  AppHarness h;
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Game));
  h.Press(true, false, false, false, false);  // nothing above
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Game));
  h.Press(false, true, false, false, false);
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Character));
  h.Press(false, false, false, true, false);
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::StartId());
  h.Press(false, false, true, false, false);  // back to the row it came from
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::ItemId(Item::Character));

  ui::InputFrame mouse;
  mouse.mousePos = {1920 - 24 - 28, 24 + 28};  // the X
  mouse.mouseMoved = mouse.mousePressed = mouse.mouseDown = true;
  h.Frame(mouse);
  mouse.mouseMoved = mouse.mousePressed = mouse.mouseDown = false;
  mouse.mouseReleased = true;
  h.Frame(mouse);
  CHECK(h.app->InOnline());
}

SSX_TEST(SettingsBackGoesToThePagesFirst) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Audio);
  h.Frame();
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), h.app->SettingsUi().TabId(SettingsPage::Audio));
  h.Press(false, false, false, false, true);  // Accept opens the page
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("aud_master"));
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, false, false, true);
  CHECK(h.app->InSettings());
  CHECK_EQ(h.ctx.FocusedId(), h.app->SettingsUi().TabId(SettingsPage::Audio));
  h.Press(false, false, false, false, false, true);
  CHECK(!h.app->InSettings());
}

SSX_TEST(ShoulderButtonsGoThroughPagesAndTabs) {
  AppHarness h;
  const auto step = [&](bool next) {
    ui::InputFrame in;
    (next ? in.navNextTab : in.navPrevTab) = true;
    h.Frame(in);
    h.Frame();
  };
  SettingsScreen& settings = h.app->SettingsUi();
  h.app->OpenSettings(SettingsPage::Graphics);
  h.Frame();
  h.Frame();
  step(true);
  CHECK(settings.Page() == SettingsPage::Display);
  step(false);
  step(false);  // round to the last
  CHECK(settings.Page() == SettingsPage::Mods);
  CHECK_EQ(h.ctx.FocusedId(), settings.TabId(SettingsPage::Mods));
  step(true);
  h.Press(false, false, false, false, true);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("gfx_api"));
  step(true);  // from a page's rows to the next one's
  CHECK(settings.Page() == SettingsPage::Display);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("disp_mode"));

  // On a page with tabs they are what changes, but only from the page itself.
  settings.SetPage(SettingsPage::Games);
  h.ctx.SetFocus(settings.TabId(SettingsPage::Games));
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  const std::string first = settings.SelectedGame();
  step(true);
  CHECK(settings.Page() == SettingsPage::Games);
  CHECK(settings.SelectedGame() != first);
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameTabId(settings.SelectedGame()));
  step(false);
  CHECK(settings.SelectedGame() == first);

  // The lobby's pickers.
  h.app->OpenSingleEvent();
  h.Frame();
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::ItemId(Item::Map));
  h.Press(false, false, false, false, true);
  h.Frame();
  const int tab = h.app->LobbyUi().PickerTab();
  step(true);
  CHECK_EQ(h.app->LobbyUi().PickerTab(), tab + 1);
}

SSX_TEST(UsernameCanBeTypedWithAController) {
  AppHarness h;
  h.app->OpenOnline();
  h.Frame();
  h.ctx.SetFocus(OnlineScreen::UsernameId());
  h.Frame();
  h.Press(false, false, false, false, true);  // no key came with it: a controller
  CHECK(h.app->OnlineUi().KeyboardOpen());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), TextKeyboard::KeyId('Q'));
  CHECK(h.app->GetSettings().online.username.empty());  // the press that opened it typed nothing
  const auto press = [&](ui::WidgetId id) {
    h.ctx.SetFocus(id);
    h.Press(false, false, false, false, true);
  };
  press(TextKeyboard::KeyId('M'));
  press(TextKeyboard::KeyId('A'));  // small letters after the first
  press(TextKeyboard::KeyId('C'));
  press(TextKeyboard::SpaceId());
  press(TextKeyboard::KeyId('F'));
  press(TextKeyboard::KeyId('X'));
  press(TextKeyboard::DeleteId());
  CHECK(h.app->GetSettings().online.username == "Mac F");
  for (int i = 0; i < 20; ++i) press(TextKeyboard::KeyId('1'));
  CHECK_EQ(h.app->GetSettings().online.username.size(), kUsernameMaxChars);
  press(TextKeyboard::ClearId());
  press(TextKeyboard::KeyId('Z'));
  press(TextKeyboard::SpaceId());
  h.Press(false, false, false, false, false, true);  // Back: done, and still on the same screen
  CHECK(!h.app->OnlineUi().KeyboardOpen());
  CHECK(h.app->InOnline());
  CHECK(h.app->GetSettings().online.username == "Z");
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), OnlineScreen::UsernameId());
  // Start is Done, whichever key it is on, and types nothing.
  h.Press(false, false, false, false, true);
  CHECK(h.app->OnlineUi().KeyboardOpen());
  h.Frame();
  ui::InputFrame start;
  start.startPressed.push_back(7);
  h.Frame(start);
  CHECK(!h.app->OnlineUi().KeyboardOpen() && h.app->GetSettings().online.username == "Z");
}

// Every letter can be got to and left again: from each key each way leads to a key.
SSX_TEST(LettersAreAllWithinReach) {
  AppHarness h;
  h.app->OpenOnline();
  h.Frame();
  h.ctx.SetFocus(OnlineScreen::UsernameId());
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  h.Frame();
  std::set<ui::WidgetId> seen{h.ctx.FocusedId()};
  std::vector<ui::WidgetId> open{h.ctx.FocusedId()};
  while (!open.empty()) {
    const ui::WidgetId from = open.back();
    open.pop_back();
    for (int way = 0; way < 4; ++way) {
      h.ctx.SetFocus(from);
      h.Press(way == 0, way == 1, way == 2, way == 3, false);
      CHECK(h.ctx.FocusedId() != from);
      if (seen.insert(h.ctx.FocusedId()).second) open.push_back(h.ctx.FocusedId());
    }
  }
  CHECK_EQ(seen.size(), size_t{44});
}

SSX_TEST(MouseButtonsCanBeBoundToAGame) {
  AppHarness h;
  h.app->SetGameOptions({{"ssx3", {{"key_jump", "Jump", false, {}, "Space", "Keyboard", true, true}, {"key_boost", "Boost", false, {}, "E", "Keyboard", true, true}}}});
  h.app->OpenSettings(SettingsPage::Controls);
  h.app->SettingsUi().SelectGame("ssx3");
  h.Frame();
  h.Frame();
  const auto bound = [&](std::string_view option) { return GameOptionText(h.app->GetSettings().gameOptions, "ssx3", option, ""); };
  const auto listen = [&](std::string_view option) {
    h.ctx.SetFocus(SettingsScreen::GameOptionId("ssx3", option));
    h.Frame();
    h.Press(false, false, false, false, true);
    CHECK(h.app->SettingsUi().CapturingKey());
  };
  listen("key_jump");
  ui::InputFrame in;
  in.mousePos = {900, 220};  // over a tab, which mustn't take the click
  in.mousePressed = in.mouseDown = true;
  in.mouseKey = platform::Key::MouseLeft;
  h.Frame(in);
  CHECK(!h.app->SettingsUi().CapturingKey());
  CHECK(bound("key_jump") == "MouseLeft");
  in = {};
  in.mousePos = {900, 220};
  in.mouseReleased = true;
  h.Frame(in);
  CHECK(!h.app->SettingsUi().CapturingKey());
  listen("key_boost");
  in = {};
  in.wheel = -1.0f;
  in.mouseKey = platform::Key::WheelDown;
  h.Frame(in);
  CHECK(bound("key_boost") == "WheelDown");
  CHECK(ParseSettings(SerializeSettings(h.app->GetSettings())) == h.app->GetSettings());
}

SSX_TEST(MemoryCardSavesScrollAndCardsSwitch) {
  AppHarness h;
  h.app->SetSaveSource([] {
    SaveShelf shelf{"Test Game", {{"Card 1", "", 0, {}}, {"Card 2", "", 0, {}}}};
    for (int i = 0; i < 23; ++i) shelf.cards[0].saves.push_back({"", "SAVE" + std::to_string(i), "A save", 1024, 0, {}, nullptr});
    shelf.cards[1].saves.push_back({"", "OTHER", "A save", 1024, 0, {}, nullptr});
    return std::vector<SaveShelf>{shelf};
  });
  h.app->OpenMemoryCards();
  h.Frame();
  h.Frame();
  for (int i = 0; i < 4; ++i) h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(20));
  h.Press(false, false, false, true, false);
  h.Press(false, false, false, true, false);
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(22));
  h.Press(true, false, false, false, false);
  h.Press(false, false, false, true, false);
  h.Press(false, true, false, false, false);  // nothing right below: the last one
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(22));
  // The last one is on the picture now: a click where it is opens it.
  ui::InputFrame click;
  click.mousePos = {960, 1080 - 110 - 110};
  click.mouseMoved = click.mousePressed = click.mouseDown = true;
  h.Frame(click);
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(22));
  for (int i = 0; i < 5; ++i) h.Press(true, false, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::CardId(0, 0));
  h.Press(false, false, false, true, false);  // onto the other card: it is shown
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(0));
  h.Frame();
  ui::InputFrame shoulder;
  shoulder.navNextTab = true;
  h.Frame(shoulder);  // round to the first again
  h.Frame();
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(5));
}

SSX_TEST(GameMenuStartsOnResumeAndBackResumes) {
  AppHarness h;
  h.app->OpenGameMenu("Test Game");
  CHECK(h.MenuPress(false, false, false) == GameMenuAction::None);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_menu", 0));
  CHECK(h.MenuPress(false, false, true) == GameMenuAction::Resume);
  h.app->OpenGameMenu("Test Game");
  h.MenuPress(false, false, false);
  CHECK(h.MenuPress(false, false, false, true) == GameMenuAction::Resume);
}

SSX_TEST(GameMenuQuitIsTheLastRow) {
  AppHarness h;
  h.app->OpenGameMenu("Test Game");
  h.MenuPress(false, false, false);
  h.MenuPress(false, true, false);
  h.MenuPress(false, true, false);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_menu", 3));
  CHECK(h.MenuPress(false, false, true) == GameMenuAction::Quit);
}

SSX_TEST(GameMenuRestartsWhatCanStartOver) {
  AppHarness h;
  h.app->OpenGameMenu("Test Game", {}, true);
  h.MenuPress(false, false, false);
  h.MenuPress(false, true, false);
  CHECK(h.MenuPress(false, false, true) == GameMenuAction::Restart);
}

SSX_TEST(GameMenuSettingsOpensTheLauncherSettingsAndComesBack) {
  AppHarness h;
  h.app->OpenGameMenu("Test Game");
  h.MenuPress(false, false, false);
  h.MenuPress(false, true, false);
  CHECK(h.MenuPress(false, false, true) == GameMenuAction::None);
  CHECK(h.app->InGameMenuSettings());
  h.MenuPress(false, false, false);
  h.MenuPress(false, false, false, true);  // Back leaves the settings
  CHECK(!h.app->InGameMenuSettings());
  h.MenuPress(false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_menu", 1));
}

SSX_TEST(GameMenuCheatsPageReportsChangesAndBackReturnsToTheBar) {
  AppHarness h;
  h.app->OpenGameMenu("Test Game", {{"freeze", "Freeze", "", true, false}, {"home", "Go home", "A note", false, false}});
  h.MenuPress(false, false, false);
  h.MenuPress(false, true, false);
  h.MenuPress(false, true, false);  // Resume, Settings, Cheats
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_menu", 2));
  h.MenuPress(false, false, true);
  h.MenuPress(false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_cheat", 0));
  h.MenuPress(false, false, true);  // the toggle on
  h.MenuPress(false, true, false);
  h.MenuPress(false, false, true);  // the action
  const auto changes = h.app->TakeCheatChanges();
  CHECK_EQ(changes.size(), size_t(2));
  CHECK(changes[0].first == "freeze" && changes[0].second == 1);
  CHECK(changes[1].first == "home" && changes[1].second == 1);
  CHECK(h.MenuPress(false, false, false, true) == GameMenuAction::None);  // Back: to the bar, not resumed
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_menu", 2));
  CHECK(h.MenuPress(false, false, false, true) == GameMenuAction::Resume);
}

SSX_TEST(GameMenuCheatChoicesStepAndLongListsScroll) {
  AppHarness h;
  std::vector<GameCheat> cheats = {{"sky", "Sky", "", false, false, {"Own", "Night", "Day"}, 1}};
  for (int i = 0; i < 30; ++i) cheats.push_back({"t" + std::to_string(i), "Toggle", "", true, false, {}, 0, i < 15 ? "One" : "Two"});
  h.app->OpenGameMenu("Test Game", cheats);
  h.MenuPress(false, false, false);
  h.MenuPress(false, true, false);
  h.MenuPress(false, true, false);
  h.MenuPress(false, false, true);
  h.MenuPress(false, false, false);
  h.MenuPress(false, false, true);  // steps on to the next choice
  auto changes = h.app->TakeCheatChanges();
  CHECK_EQ(changes.size(), size_t(1));
  CHECK(changes[0].first == "sky" && changes[0].second == 2);
  for (int i = 1; i <= 30; ++i) {  // every row can be reached, also those below the screen
    h.MenuPress(false, true, false);
    CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_cheat", i));
  }
  h.MenuPress(false, false, true);
  changes = h.app->TakeCheatChanges();
  CHECK_EQ(changes.size(), size_t(1));
  CHECK(changes[0].first == "t29" && changes[0].second == 1);
}

SSX_TEST(GameMenuHasTheGamesOwnRowsAndStartsOnSettingsForItsOptions) {
  AppHarness h;
  const std::string game = h.app->Main().Entries().front().id;
  GameMenuExtras extras;
  extras.rows.emplace_back("save", "Save");
  extras.rows.emplace_back("load", "Load");
  extras.gameId = game;
  extras.onSettings = true;
  h.app->OpenGameMenu("Test Game", {{"freeze", "Freeze", "", true, false}}, false, "Paused", extras);
  h.MenuPress(false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("game_menu", 1));  // Settings
  h.MenuPress(false, false, true);
  CHECK(h.app->InGameMenuSettings());
  CHECK(h.app->SettingsUi().Page() == SettingsPage::Games);
  h.MenuPress(false, false, false);
  h.MenuPress(false, false, false, true);
  h.MenuPress(false, false, false);
  h.MenuPress(false, true, false);
  h.MenuPress(false, true, false);
  CHECK(h.MenuPress(false, false, true) == GameMenuAction::Resume);
  const auto changes = h.app->TakeCheatChanges();
  CHECK(changes.size() == 1 && changes[0].first == "load" && changes[0].second == 1);
}

// --- Launcher styles ---------------------------------------------------------
SSX_TEST(LauncherStyleIsReadAndBadPartsAreSkipped) {
  std::random_device rd;
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_universe_style_" + std::to_string(rd()));
  std::filesystem::create_directories(dir);
  const std::string path = dir.string();
  CHECK(ReadStyleName(path).empty());

  // A 4x4 solid letter, 4 tall, in a sheet of its own.
  Image sheet;
  sheet.width = sheet.height = 4;
  sheet.rgba.assign(4 * 4 * 4, 255);
  const std::vector<u8> tga = EncodeTga(sheet);
  platform::WriteFile(platform::JoinPath(path, "f.tga"), std::string_view(reinterpret_cast<const char*>(tga.data()), tga.size()));
  platform::WriteFile(platform::JoinPath(path, "style.xml"), R"(<?xml version="1.0"?>
<!-- a test -->
<style name="Test Style">
  <color name="accent" value="FF0000"/> <color name="panel" value="00FF0080"/> <color name="text" value="nonsense"/>
  <color name="nothing" value="FF0000"/> <shape roundness="0"/> <unknown/>
  <background>
    <stop at="1" color="FFFFFF"/> <stop at="0.5" color="000000"/> <stop at="x" color="FFFFFF"/>
    <picture file="../evil.tga" x="0" y="0" width="1" height="1"/>
    <picture file="p.tga" color="FFFFFF" x="1" y="-2" width="3" height="4" from="bottom" front="yes"/>
    <fill color="FFFFFF" x="1" y="2" width="3"/>
    <fill color="FFFFFF" x="1" y="2" width="fill" height="4" margin="6" to-y="9" seconds="2"/>
    <snow file="s.tga" count="5" size="10" alpha="0.5"/>
  </background>
  <font file="f.tga" cap-height="4" baseline="4"><glyph code="65" x="0" y="0" w="4" h="4" advance="5"/></font>
</style>)");
  CHECK_EQ(ReadStyleName(path), std::string("Test Style"));

  AppHarness h;
  ui::Theme base;
  base.fontSemiBold = 0;
  const std::optional<LoadedStyle> loaded = LoadStyle(path, base, *h.fonts);
  CHECK(loaded.has_value());
  const ui::Theme& t = loaded->theme;
  CHECK(t.accent.r == 1.0f && t.accent.g == 0.0f);
  CHECK(std::abs(t.panel.a - 128.0f / 255.0f) < 1e-4f);
  CHECK(t.textPrimary.r == base.textPrimary.r);
  CHECK(t.backdrop != nullptr);
  CHECK_EQ(t.backdrop->gradient.size(), size_t(2));
  CHECK(t.backdrop->gradient[0].at == 0.5f);  // in order
  CHECK_EQ(t.backdrop->pieces.size(), size_t(2));  // never a file from another folder
  CHECK(t.backdrop->pieces[1].fillWidth && !t.backdrop->pieces[1].fillHeight && t.backdrop->pieces[1].margin == 6.0f);
  CHECK(t.backdrop->pieces[1].toY == 9.0f && t.backdrop->pieces[1].seconds == 2.0f);
  CHECK(t.mainAccent.r == 1.0f && t.mainAccent.g == 0.0f);  // like the rest where it doesn't say
  CHECK(t.backdrop->pieces[0].bottom && t.backdrop->pieces[0].front && !t.backdrop->pieces[0].right);
  CHECK_EQ(t.backdrop->snow.size(), size_t(1));

  // The letter comes from the sheet at the size of the launcher's capitals, others from the launcher's font.
  const float cap = h.fonts->CapHeight(0, 100);
  CHECK(std::abs(h.fonts->CapHeight(t.fontBold, 100) - cap) < 1e-3f);
  CHECK(std::abs(h.fonts->MeasureWidth(t.fontBold, 100, "A") - cap * 5.0f / 4.0f) < 0.01f);
  CHECK(h.fonts->MeasureWidth(t.fontBold, 100, "B") == h.fonts->MeasureWidth(0, 100, "B"));
  const render::GlyphInfo* a = h.fonts->GetGlyph(t.fontBold, 100, U'A');
  CHECK(a && std::abs(-a->yOffset - cap) < cap * 0.2f);
  std::filesystem::remove_all(dir);
}

// The player's own styles: listed beside the games', read again as they are changed, and never lost to a mistake.
SSX_TEST(OwnLauncherStylesAreListedAndFollowTheirFile) {
  std::random_device rd;
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_universe_own_styles_" + std::to_string(rd()));
  std::filesystem::create_directories(dir / "mine");
  std::filesystem::create_directories(dir / "broken");
  const auto write = [&](const char* folder, const char* text) {
    platform::WriteFile(platform::JoinPath(platform::JoinPath(dir.string(), folder), "style.xml"), text);
  };
  write("mine", "<style><color name='accent' value='00FF00'/></style>");
  write("broken", "<style name='Broken'><color");
  CHECK_EQ(ReadStyleName(platform::JoinPath(dir.string(), "mine")), std::string("mine"));  // the folder's name

  AppHarness h;
  h.app->SetOwnStylesDir(dir.string());
  h.app->MutableSettings().launcherStyle = "styles/mine";
  h.app->OpenSettings(SettingsPage::Display);
  h.Frame();
  CHECK_EQ(h.app->StyleDir(), platform::JoinPath(dir.string(), "mine"));
  CHECK(h.app->CurrentTheme().accent.g == 1.0f);

  const auto seconds = [&](int n) {
    for (int i = 0; i < n * 70; ++i) h.Frame();
  };
  const int revision = h.app->StyleRevision();
  write("mine", "<style name='Mine'><color name='accent' value='0000FF'/><!-- longer --></style>");
  seconds(2);
  CHECK(h.app->CurrentTheme().accent.b == 1.0f && h.app->StyleRevision() > revision);
  write("mine", "<style name='Mine'><color name='accent' val");  // saved half way
  seconds(2);
  CHECK(h.app->CurrentTheme().accent.b == 1.0f);
  h.app->MutableSettings().launcherStyle = "styles/broken";
  seconds(2);
  CHECK(h.app->StyleDir().empty());
  h.app->MutableSettings().launcherStyle = "styles/mine";
  seconds(1);
  std::filesystem::remove_all(dir / "mine");
  seconds(2);
  CHECK(h.app->StyleDir().empty());
  std::filesystem::remove_all(dir);
}

// Settings > Display > Launcher style on "Last game played".
SSX_TEST(LauncherStyleFollowsTheGameLaunchedLast) {
  std::random_device rd;
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_universe_last_style_" + std::to_string(rd()));
  AppHarness h;
  auto& entries = h.app->Main().MutableEntries();
  CHECK(entries.size() >= 3);
  const auto styled = [&](size_t entry, const char* accent) {
    const std::filesystem::path art = dir / entries[entry].id, style = art / install::kArtStyleDir;
    std::filesystem::create_directories(style);
    platform::WriteFile(platform::JoinPath(style.string(), "style.xml"), std::string("<style><color name='accent' value='") + accent + "'/></style>");
    entries[entry].artDir = art.string();
  };
  styled(0, "FF0000");
  styled(1, "00FF00");
  h.app->MutableSettings().launcherStyle = kLastGameStyle;
  h.app->OpenSettings(SettingsPage::Display);  // away from the main screen, which shows the chosen game's
  h.Frame();
  CHECK(h.app->StyleDir().empty());  // none launched yet
  h.app->NoteGameLaunched(entries[0].id);
  h.Frame();
  CHECK(h.app->CurrentTheme().accent.r == 1.0f && h.app->CurrentTheme().accent.g == 0.0f);
  h.app->NoteGameLaunched(entries[1].id);
  h.Frame();
  CHECK(h.app->CurrentTheme().accent.g == 1.0f && h.app->CurrentTheme().accent.r == 0.0f);
  h.app->NoteGameLaunched(entries[2].id);  // has no style
  h.Frame();
  CHECK(h.app->StyleDir().empty());
  h.app->MutableSettings().launcherStyle = entries[0].id;  // a style that was picked stays
  h.Frame();
  CHECK(h.app->CurrentTheme().accent.r == 1.0f);
  std::filesystem::remove_all(dir);
}

// And on the main screen the game the player is on shows its own look, until they go elsewhere without playing it.
SSX_TEST(TheMainScreenShowsTheLookOfTheGameThePlayerIsOn) {
  std::random_device rd;
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ssx_universe_preview_style_" + std::to_string(rd()));
  AppHarness h;
  auto& entries = h.app->Main().MutableEntries();
  for (size_t i = 0; i < 2; ++i) {
    const std::filesystem::path art = dir / entries[i].id, style = art / install::kArtStyleDir;
    std::filesystem::create_directories(style);
    platform::WriteFile(platform::JoinPath(style.string(), "style.xml"), std::string("<style><color name='accent' value='") + (i == 0 ? "FF0000" : "00FF00") + "'/></style>");
    entries[i].artDir = art.string();
  }
  const auto red = [&] { return h.app->CurrentTheme().accent.r == 1.0f && h.app->CurrentTheme().accent.g == 0.0f; };
  const auto green = [&] { return h.app->CurrentTheme().accent.g == 1.0f && h.app->CurrentTheme().accent.r == 0.0f; };
  const auto settle = [&](const ui::InputFrame& in = {}) { for (int i = 0; i < 15; ++i) h.Frame(in); };
  h.app->MutableSettings().launcherStyle = kLastGameStyle;
  h.app->NoteGameLaunched(entries[0].id);
  h.Frame();
  CHECK(red());
  h.Press(false, true, false, false, false);
  h.Frame();
  CHECK(red());  // not while only passing over
  settle();
  CHECK(green());
  CHECK(h.app->GetSettings().lastGame == entries[0].id);
  h.Press(false, true, false, false, false);  // one without a look of its own
  settle();
  CHECK(red());
  h.Press(true, false, false, false, false);
  settle();
  CHECK(green());
  h.app->OpenSettings(SettingsPage::Display);  // elsewhere
  h.Frame();
  CHECK(red());
  h.Press(false, false, false, false, false, true);
  h.Frame();
  CHECK(green());  // back on it, at once

  // The mouse has to choose one: passing over the list or resting on it changes nothing.
  ui::InputFrame mouse;
  mouse.mousePos = {150, 100};
  mouse.mouseMoved = true;
  h.Frame(mouse);
  mouse.mouseMoved = false;
  settle(mouse);
  CHECK(green());
  CHECK_EQ(h.app->Main().Selected(), 1);
  mouse.mousePressed = mouse.mouseDown = true;
  h.Frame(mouse);
  mouse.mousePressed = mouse.mouseDown = false;
  mouse.mouseReleased = true;
  h.Frame(mouse);
  mouse.mouseReleased = false;
  settle(mouse);
  CHECK_EQ(h.app->Main().Selected(), 0);
  CHECK(red());
  mouse.mousePos = {900, 400};
  settle(mouse);
  CHECK(red());  // and stays with it

  h.app->NoteGameLaunched(entries[1].id);  // played: it stays
  h.app->OpenSettings(SettingsPage::Display);
  h.Frame();
  CHECK(green());
  h.app->MutableSettings().launcherStyle = kDefaultStyle;  // and only with that setting
  h.Press(false, false, false, false, false, true);
  settle();
  CHECK(h.app->StyleDir().empty());
  std::filesystem::remove_all(dir);
}

SSX_TEST(FontAtlasMakesRoomWhenItFills) {
  AppHarness h;
  render::FontAtlas atlas(*h.device, 128);
  std::vector<u8> bytes;
  platform::ReadFile(std::string(SSX_ASSETS_DIR) + "/fonts/BarlowCondensed-Bold.ttf", bytes);
  const render::FontId font = atlas.AddFont("bold", std::move(bytes));
  const auto frame = [&] {
    atlas.BeginFrame();
    int missing = 0;
    for (char32_t c = U'A'; c <= U'Z'; ++c) missing += atlas.GetGlyph(font, 60, c)->width == 0.0f;
    atlas.Flush();
    return missing;
  };
  CHECK(frame() > 0);
  for (int i = 0; i < 5; ++i) frame();
  CHECK_EQ(frame(), 0);
  CHECK(atlas.Size() > 128);
}

SSX_TEST(F11SwitchesFullScreenAndBack) {
  AppHarness h;
  CHECK(h.app->GetSettings().display.mode == platform::WindowMode::Windowed);
  h.app->ToggleFullScreen();
  CHECK(h.app->GetSettings().display.mode == platform::WindowMode::Borderless);
  h.app->ToggleFullScreen();
  CHECK(h.app->GetSettings().display.mode == platform::WindowMode::Windowed);
}

SSX_TEST(ControllerNoticeShowsForAFewSeconds) {
  AppHarness h;
  CHECK(!h.app->HasNotices(10.0));
  h.app->NoteController("Pad", true, 10.0);
  h.app->NoteController("", false, 10.5);
  CHECK(h.app->HasNotices(11.0));
  h.canvas->Begin(1920.0f, 1080.0f);
  CHECK(h.app->DrawNotices(*h.canvas, Vec2(1920.0f, 1080.0f), 11.0));
  CHECK(!h.app->HasNotices(20.0));
  CHECK(!h.app->DrawNotices(*h.canvas, Vec2(1920.0f, 1080.0f), 20.0));
}

SSX_TEST(CopyingAndDeletingASaveIsShown) {
  AppHarness h;
  std::random_device rd;
  const auto made = std::filesystem::temp_directory_path() / ("ssx_card_show_" + std::to_string(rd()));
  const std::u8string wide = made.u8string();
  const std::string root(wide.begin(), wide.end());
  const std::string one = platform::JoinPath(root, "mc0"), two = platform::JoinPath(root, "mc1");
  platform::CreateDirectories(platform::JoinPath(one, "SAVE"));
  platform::WriteFile(platform::JoinPath(platform::JoinPath(one, "SAVE"), "data"), "x");
  h.app->SetSaveSource([&] {
    SaveShelf shelf{"Test Game", {{"Card 1", one, 0, {}}, {"Card 2", two, 0, {}}}};
    for (SaveCard& card : shelf.cards) {
      const std::string path = platform::JoinPath(card.path, "SAVE");
      if (platform::PathExists(path)) card.saves.push_back({path, "SAVE", "A save", 1024, 0, {}, nullptr});
    }
    return std::vector<SaveShelf>{shelf};
  });
  h.app->OpenMemoryCards();
  h.Frame();
  const auto accept = [&] { h.Press(false, false, false, false, true); h.Frame(); };
  const auto framesUntilAsked = [&] {
    int frames = 0;
    while (h.ctx.FocusedId() != MemoryCardScreen::ActionId(0) && frames < 600) h.Frame(), ++frames;
    return frames;
  };
  accept();  // the save
  accept();  // Copy: done at once, and shown for a while
  CHECK(platform::PathExists(platform::JoinPath(two, "SAVE")));
  h.ctx.SetFocus(ui::kNoWidget);
  const int shown = framesUntilAsked();
  CHECK(shown > 30 && shown < 200);
  accept();  // OK
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(0));
  accept();
  h.Press(false, true, false, false, false);
  accept();  // Delete, which asks
  CHECK(platform::PathExists(platform::JoinPath(one, "SAVE")));
  h.Press(false, true, false, false, false);
  accept();
  CHECK(!platform::PathExists(platform::JoinPath(one, "SAVE")));
  h.ctx.SetFocus(ui::kNoWidget);
  h.Press(false, false, false, false, true);  // skips the rest of it
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::ActionId(0));
  accept();
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::CardId(0, 0));  // nothing left on this one

  ui::InputFrame mouse;
  mouse.mousePos = {1920 - 24 - 28, 24 + 28};  // the X
  mouse.mouseMoved = mouse.mousePressed = mouse.mouseDown = true;
  h.Frame(mouse);
  mouse.mouseMoved = mouse.mousePressed = mouse.mouseDown = false;
  mouse.mouseReleased = true;
  h.Frame(mouse);
  CHECK(!h.app->InMemoryCards());
  platform::RemovePath(root);
}

SSX_TEST(MemoryCardsOpenFromTheMainScreenAndBackLeaves) {
  AppHarness h;
  h.app->SetSaveSource([] {
    SaveShelf shelf{"Test Game", {{"Card 1", "", 0, {}}, {"Card 2", "", 0, {}}}};
    shelf.cards[0].saves.push_back({"", "SAVE", "A save", 1024, 0, {}, nullptr});
    return std::vector<SaveShelf>{shelf};
  });
  h.app->OpenMemoryCards();
  CHECK(h.app->InMemoryCards());
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(0));
  h.Press(false, false, false, false, true);  // the save: what can be done with it
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::ActionId(0));
  h.Press(false, false, false, false, false, true);  // Back: to the save
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), MemoryCardScreen::SaveId(0));
  h.Press(false, false, false, false, false, true);  // Back again: the main screen
  CHECK(!h.app->InMemoryCards());
}
