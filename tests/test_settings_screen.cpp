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
  ServerView server{.state = ServerView::State::Online, .hasParties = true, .account = {.state = ServerAccount::State::SignedIn, .name = "Mac"}, .playersOnline = 9};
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
  h.Press(false, false, false, false, true);  // the box for a name is there
  CHECK(h.app->InJoin());
}

SSX_TEST(BestRunsAreSentOnlyAfterAYes) {
  for (const bool yes : {false, true}) {
    AppHarness h;
    h.app->OpenOnline();
    h.Frame();
    h.app->OpenSingleEvent();
    h.app->AskSendRuns();
    h.Frame();
    h.Frame();
    CHECK(h.app->DialogOpen());
    if (yes) h.Press(false, false, true, false, false);
    h.Press(false, false, false, false, true);
    CHECK(!h.app->DialogOpen());
    CHECK_EQ(h.app->GetSettings().online.sendRuns, yes ? OnlineSettings::kShareOn : OnlineSettings::kShareOff);
    h.Frame();
    CHECK(!h.app->DialogOpen());  // once
  }
  // And as soon as somebody is signed in, but not while they still have to choose a name.
  AppHarness h;
  ServerView server{.state = ServerView::State::Online};
  server.account.state = ServerAccount::State::NeedsName;
  h.app->SetServer(server);
  h.app->OpenOnlinePlay();
  h.Frame();
  h.Frame();
  CHECK(!h.app->DialogOpen());
  server.account.state = ServerAccount::State::SignedIn;
  h.app->SetServer(server);
  h.Frame();
  h.Frame();
  CHECK(h.app->DialogOpen());
  h.Press(false, false, true, false, false);
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(!h.app->DialogOpen() && h.app->GetSettings().online.sendRuns == OnlineSettings::kShareOn);
}

SSX_TEST(SsxOnlineAsksWhoIsNotSignedIn) {
  ServerView server{.state = ServerView::State::Ready};
  for (const bool signIn : {false, true}) {
    AppHarness h;
    const auto enter = [&] {
      h.app->SetServer(server);
      h.app->EnterOnline();
      h.Frame();
      h.Frame();
    };
    server.account.kept = true;  // signed in, though the server hasn't been asked
    enter();
    CHECK(!h.app->DialogOpen() && h.app->InOnline());
    server.account.kept = false;
    enter();
    CHECK(h.app->DialogOpen() && h.app->InOnline());
    if (!signIn) h.Press(false, false, true, false, false);  // to Continue offline
    const AppResult said = h.Press(false, false, false, false, true);
    if (signIn) {
      CHECK(said.action == AppAction::Server || h.Frame().action == AppAction::Server);
      CHECK(h.app->InServer());
      continue;
    }
    h.Frame();
    CHECK(!h.app->DialogOpen() && h.app->InOnline());
    enter();
    CHECK(!h.app->DialogOpen());  // once
    h.ctx.SetFocus(OnlineScreen::ModeId(OnlineMode::OnlinePlay));
    h.Press(false, false, false, false, true);
    h.Frame();
    h.Frame();
    CHECK(!h.app->DialogOpen() && h.app->InServer());
    CHECK_EQ(h.ctx.FocusedId(), ServerScreen::NameId());  // there is no username yet
  }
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
  server.account = {.state = ServerAccount::State::SigningIn, .link = "https://example.com/"};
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
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::AccountTabId(0));
  accept(ServerScreen::ShownId());
  ServerResult sent;
  for (int i = 0; i < 90 && sent.action == ServerAction::None; ++i) sent = frame();
  CHECK(sent.action == ServerAction::SetProfile && !sent.shown);  // by itself, a moment after the last change
  accept(ServerScreen::AccountTabId(2));
  accept(ServerScreen::RenameId());
  accept(ServerScreen::NameId());
  CHECK(screen.KeyboardOpen());
  accept(TextKeyboard::KeyId('K'));
  accept(TextKeyboard::DoneId());
  const ServerResult named = accept(ServerScreen::NameOkId());
  CHECK(named.action == ServerAction::SetName);
  CHECK_EQ(named.name, std::string("Mack"));
  server.account.name = named.name;
  frame();
  CHECK_EQ(h.ctx.FocusedId(), ServerScreen::RenameId());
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
  CHECK_EQ(boards.PlayedAs(), std::string("tricky"));  // a game's maps start with its own runs
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::MapsChoiceId());
  // Down through the kind of event to the maps, none of which changes it, also not one that its game has for another.
  for (const ui::WidgetId at : {LeaderboardScreen::EventChoiceId(), LeaderboardScreen::MapId(0), LeaderboardScreen::MapId(1)}) {
    h.Press(false, true, false, false, false);
    h.Frame();
    CHECK_EQ(h.ctx.FocusedId(), at);
  }
  CHECK(boards.CourseId() == "tricky/course/1" && boards.Event() == EventType::Race);

  // Everybody's in one list, best first, and a button that goes to this player's best, however far down it is.
  std::vector<LeaderboardRun> runs{{"ssx3/course/2", "ssx3", EventType::Race, "ssx3/rider/r", "Rider", 99.0, 10, 100},
                                   {"ssx3/course/2", "ssx3", EventType::Race, "ssx3/rider/r", "Rider", 72.5, 10, 101}};
  runs.push_back(runs.back()), runs.back().shared = true;  // the same run, handed on as a file: counts once
  for (int i = 0; i < 30; ++i) runs.push_back({"ssx3/course/2", "ssx3", EventType::Race, "ssx3/rider/r", "Rider", 60.0 + i, 10, 200 + i, "", true, "Sam"});
  h.app->SetLeaderboards(runs);
  boards.OpenAt("ssx3/course/2", EventType::Race, "ssx3");
  h.Frame();
  CHECK(boards.Shown() == LeaderboardScreen::Whose::All);
  CHECK_EQ(boards.Runs("ssx3/course/2").size(), size_t{32});
  const auto best = [&] {
    ui::InputFrame in;
    in.navPickUp = true;
    h.Frame(in);
    h.Frame();
    h.Frame();
  };
  best();
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::RunId(13));
  h.Press(false, true, false, false, false);
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::RunId(14));
  boards.Show(LeaderboardScreen::Whose::Others);  // they aren't in there
  CHECK_EQ(boards.Runs("ssx3/course/2").size(), size_t{31});
  h.Frame();
  best();
  CHECK(boards.Shown() == LeaderboardScreen::Whose::All);
  CHECK_EQ(h.ctx.FocusedId(), LeaderboardScreen::RunId(13));
  // Only one rider's, until the button goes to a run of another's.
  runs.push_back({"ssx3/course/2", "ssx3", EventType::Race, "ssx3/rider/s", "Second", 65.5, 10, 300, "", true, "Sam", "Old version"});
  h.app->SetLeaderboards(runs);
  h.Frame();
  choose(LeaderboardScreen::RiderChoiceId(), 2);  // everybody, Rider, Second
  CHECK(boards.Rider() == "ssx3/rider/s" && boards.Runs("ssx3/course/2").size() == 1);
  best();
  CHECK(boards.Rider().empty() && h.ctx.FocusedId() == LeaderboardScreen::RunId(14));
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
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), JoinScreen::UsernameId());  // first of all
  h.ctx.SetFocus(JoinScreen::HostId());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None && h.app->DialogOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // OK
  CHECK_EQ(h.ctx.FocusedId(), JoinScreen::UsernameId());  // sent straight to the box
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
  // A vote is still there after an event, what a winner picked isn't.
  for (const NextEvent next : {NextEvent::Vote, NextEvent::Winner}) {
    PartyView voting = party;
    voting.room.nextMap = next, voting.won = true, voting.turn = party.turn + 1;
    h.app->SetParty(voting);
    h.Frame();
    h.ctx.SetFocus(EventLobbyScreen::ItemId(EventLobbyScreen::Item::Map));
    h.Press(false, false, false, false, true);
    h.Frame();
    h.ctx.SetFocus(EventLobbyScreen::MapEntryId(next == NextEvent::Vote ? 3 : 0));  // below no vote and the two random ones
    h.Press(false, false, false, false, true);
    CHECK_EQ(lobby.Pick().courseId, "ssx3/course/one");
    ++voting.turn;
    h.app->SetParty(voting);
    h.Frame();
    CHECK_EQ(lobby.Pick().courseId, next == NextEvent::Vote ? "ssx3/course/one" : "");
  }
  h.app->SetParty(party);
  h.Frame();
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::ItemId(EventLobbyScreen::Item::Character));
  // What the host has set can be looked at, not changed.
  for (const EventLobbyScreen::Item page : {EventLobbyScreen::Item::EventSettings, EventLobbyScreen::Item::RoomSettings}) {
    h.ctx.SetFocus(EventLobbyScreen::ItemId(page));
    h.Press(false, false, false, false, true);
    h.Frame();
    CHECK(page == EventLobbyScreen::Item::EventSettings ? lobby.InEventSettings() : lobby.InRoomSettings());
    const EventSettings was = lobby.Settings();
    for (int row = 0; row < 8 && h.ctx.FocusedId() != EventLobbyScreen::SettingsDoneId(); ++row) {
      h.Press(false, false, true, false, false);
      if (h.ctx.FocusedId() != EventLobbyScreen::MuteId()) h.Press(false, false, false, false, true);  // which is this player's own
      CHECK(lobby.InEventSettings() || lobby.InRoomSettings());
      h.Press(false, true, false, false, false);
    }
    CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::SettingsDoneId());
    CHECK(lobby.Settings().type == was.type && lobby.Settings().opponents == was.opponents);
    h.Press(false, false, false, false, true);
    h.Frame();
    CHECK(!lobby.InEventSettings() && !lobby.InRoomSettings());
  }
  h.ctx.SetFocus(EventLobbyScreen::ItemId(EventLobbyScreen::Item::Character));
  h.Frame();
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
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None);  // Wait has the focus
  CHECK(!h.app->DialogOpen());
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
  h.app->OpenDirectConnect();
  h.Frame();
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), JoinScreen::UsernameId());
  ui::InputFrame enter;
  enter.navAccept = true;
  enter.keyPressed = platform::Key::Enter;
  h.Frame(enter);  // start editing
  CHECK(h.app->JoinUi().EditingUsername());
  h.Frame();
  CHECK(h.ctx.TextInputActive());

  h.Type("Mac  Fraser!x", 1);                 // typed, then one Backspace
  h.Press(true, false, false, false, false);  // arrow keys must not move focus while typing
  CHECK_EQ(h.ctx.FocusedId(), JoinScreen::UsernameId());
  h.Key(platform::Key::Enter);                // done
  CHECK(!h.app->JoinUi().EditingUsername());
  h.Frame();
  CHECK(!h.ctx.TextInputActive());
  CHECK(h.app->GetSettings().online.username == "Mac Fraser");

  h.Press(false, false, false, false, false, true);  // Back
  CHECK(!h.app->InJoin());
}

SSX_TEST(LeftAndRightChangeAnOptionWithoutLeavingTheRow) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Display);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // -> Window mode
  h.ctx.SetFocus(ui::HashId("gfx_limit"));    // Frame rate
  h.Frame();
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

SSX_TEST(RebindingAKeySwapsWithTheActionThatHadIt) {
  AppHarness h;
  h.app->OpenSettings(SettingsPage::Controls);
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> the launcher's tab
  h.Press(false, true, false, false, false);  // -> its first category
  h.Press(false, true, false, false, false);  // -> Button prompts
  h.Press(false, false, false, true, false);  // Original -> PlayStation
  CHECK(h.app->GetSettings().controls.buttonPrompts == "playstation");
  h.ctx.SetFocus(SettingsScreen::KeyWindowId());
  h.Frame();
  h.Press(false, false, false, false, true);  // the window with the menu keys, on Menu up
  CHECK(h.app->SettingsUi().WindowOpen());
  h.Frame();
  h.Press(false, false, false, false, true);  // start listening
  CHECK(h.app->SettingsUi().CapturingKey());
  ui::InputFrame esc;
  esc.keyPressed = platform::Key::Escape;
  esc.navCancel = true;  // Esc is also bound to Back
  h.Frame(esc);          // only stops listening
  CHECK(!h.app->SettingsUi().CapturingKey());
  CHECK(h.app->SettingsUi().WindowOpen());
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Up) == platform::Key::Up);
  h.Press(false, false, false, false, true);
  h.Key(platform::Key::W);
  CHECK(!h.app->SettingsUi().CapturingKey());
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Up) == platform::Key::W);

  h.Press(false, true, false, false, false);  // -> Menu down
  h.Press(false, false, false, false, true);
  h.Key(platform::Key::W);                    // W moves to Down; Up takes Down's old key
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Down) == platform::Key::W);
  CHECK(h.app->GetSettings().controls.KeyFor(MenuAction::Up) == platform::Key::Down);

  h.Press(false, false, false, false, false, true);  // Back closes the window and nothing else
  h.Frame();
  CHECK(!h.app->SettingsUi().WindowOpen());
  CHECK(h.app->InSettings());
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::KeyWindowId());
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

SSX_TEST(AKeptDiscImageCanBeClearedAndTheGameStays) {
  FakeLibrary lib;
  const auto paths = install::InstallPaths::For(lib.root.string(), "ssx3", "ps2-ntsc-u");
  {
    InstallController installer(lib.root.string(), {&games::ssx3::Importer()});
    installer.Start(false);
    CHECK_EQ(installer.KeptImageBytes("ssx3"), u64{15});
    std::string error;
    CHECK(installer.ClearKeptImage("ssx3", error) && error.empty());
    CHECK(installer.IsInstalled("ssx3") && installer.KeptImageBytes("ssx3") == 0 && !std::filesystem::exists(paths.image));
  }
  // A version that would unpack it again leaves it as it is, and says so once.
  std::vector<u8> bytes;
  CHECK(platform::ReadFile(paths.manifest, bytes));
  auto m = install::ParseManifest(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
  CHECK(m.has_value());
  if (!m) return;
  m->importerVersion = 1;
  platform::WriteFile(paths.manifest, install::SerializeManifest(*m));
  InstallController installer(lib.root.string(), {&games::ssx3::Importer()});
  installer.Start(false);
  CHECK(!installer.Busy() && installer.IsInstalled("ssx3"));
  CHECK_EQ(installer.TakeWithoutImage().size(), size_t{1});
  CHECK(installer.TakeWithoutImage().empty());
  CHECK(std::filesystem::exists(platform::JoinPath(paths.files, "DUMMY.BIN")) && std::filesystem::exists(lib.original));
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
  h.Press(false, true, false, false, false);  // -> Clear kept disc image
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::ClearImageId());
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

// What a filter leaves out still has its place in the order, which is what the player's mods are used in.
SSX_TEST(FilteredModsAreMovedAmongTheOthers) {
  AppHarness h;
  WorkshopScreen screen{ui::Theme{}};
  LobbyContent content;
  content.games.push_back({.id = "ssx3", .name = "SSX 3"});
  screen.SetContent(content);
  std::vector<WorkshopMod> mods;
  for (const char* id : {"a", "b", "c"}) mods.push_back({.id = id, .gameId = "ssx3", .name = id, .kind = *id == 'b' ? ModKind::Level : ModKind::Outfit});
  screen.SetMods(mods);
  screen.Open("ssx3");
  const auto frame = [&](const ui::InputFrame& in = {}) {
    h.canvas->Begin(1920, 1080);
    h.ctx.BeginFrame(in, {1920, 1080}, 1.0f, 1.0f / 60.0f);
    screen.Update(h.ctx, *h.canvas);
    h.ctx.EndFrame();
  };
  ui::InputFrame accept, down, take;
  accept.navAccept = down.navDown = take.navPickUp = true;
  frame();
  h.ctx.SetFocus(WorkshopScreen::FilterId(1 + static_cast<int>(ModKind::Outfit)));
  for (const ui::InputFrame& in : {accept, down, take, down, take}) frame(in), frame();
  std::string order;
  for (const WorkshopMod& m : screen.Mods()) order += m.id;
  CHECK(order == "cba");
  CHECK(screen.TakeAsked().what == WorkshopScreen::Ask::Changed);
}

// Several files at once, one of them a mod that is there already: asked about, and what else there is to say comes after.
SSX_TEST(ModsArePickedInTheWorkshop) {
  std::random_device rd;
  const std::string root = (std::filesystem::temp_directory_path() / ("ssx_universe_test_" + std::to_string(rd()))).string();
  {
    AppHarness h;
    h.app->SetModLibrary(std::make_unique<ModLibrary>(platform::JoinPath(root, "Mods"), std::vector<std::string>{"ssx3"}));
    h.app->OpenWorkshop();
    h.Frame();
    h.ctx.SetFocus(WorkshopScreen::ImportId());
    CHECK(h.Press(false, false, false, false, true).action == AppAction::BrowseForMods);
    CHECK(h.Frame().action == AppAction::None);
    h.app->OnFileChosen("");  // cancelled
    h.app->OnFileChosen(platform::JoinPath(root, "disc.iso"));
    h.Frame();
    CHECK(h.app->DialogOpen());  // that is no mod
    h.Press(false, false, false, false, true);
    CHECK(!h.app->DialogOpen());

    const std::string made = platform::JoinPath(root, "made"), details = platform::JoinPath(made, "mod.json");
    platform::CreateDirectories(made);
    platform::WriteFile(details, "{\"format\": 1, \"id\": \"a.made\", \"name\": \"Made\", \"game\": \"ssx3\"}");
    platform::WriteFile(platform::JoinPath(root, "bad.zip"), "junk");
    const auto soon = [&](auto done) {
      for (int i = 0; i < 1000 && !done(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        h.Frame();
      }
      return done();
    };
    h.app->OnFileChosen(details);
    CHECK(soon([&] { return platform::PathExists(platform::JoinPath(root, "Mods/ssx3/made/mod.json")); }));
    h.app->OnFileChosen(details);
    h.app->OnFileChosen(platform::JoinPath(root, "bad.zip"));
    for (int i = 0; i < 2; ++i) {
      CHECK(soon([&] { return h.app->DialogOpen(); }));
      h.Frame();
      h.Press(false, false, false, false, true);  // Keep mine, then OK
    }
    CHECK(!h.app->DialogOpen());

    // A texture pack given to Install Extras: on, over the mod that was there, and the pop-up stays.
    const std::string pack = platform::JoinPath(root, "pack");
    platform::CreateDirectories(platform::JoinPath(pack, "replacements"));
    platform::WriteFile(platform::JoinPath(pack, "mod.json"), "{\"format\": 1, \"id\": \"a.pack\", \"name\": \"Pack\", \"game\": \"ssx3\", \"tags\": [\"PCSX2 Texture Pack\"]}");
    h.app->MutableSettings().mods["ssx3"] = {{"a.made", true}};
    h.app->OpenExtras();
    h.Frame();
    h.app->OnFileDropped(pack);
    CHECK(soon([&] { return h.app->MutableSettings().mods["ssx3"] == std::vector<ModChoice>{{"a.pack", true}, {"a.made", true}}; }));
    CHECK(h.app->DialogOpen());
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
  GameOption jump{"key_jump", "Jump", false, {}, "Space", "Keyboard", true, true, "", platform::PadInput::South};
  GameOption boost{"key_boost", "Boost", false, {}, "E", "Keyboard", true, true, "", platform::PadInput::West};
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
  const auto open = [&](ui::WidgetId row) {
    h.ctx.SetFocus(row);
    h.Frame();
    h.Press(false, false, false, false, true);
    h.Frame();
    CHECK(h.app->SettingsUi().WindowOpen());
  };
  open(SettingsScreen::KeyWindowId());  // on the first of them
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameOptionId("ssx3", "key_jump"));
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
  h.ctx.SetFocus(SettingsScreen::WindowResetId());
  h.Frame();
  h.Press(false, false, false, false, true);
  CHECK(key(jump) == platform::Key::E);  // asks first
  h.Press(false, false, false, false, true);
  CHECK(h.app->GetSettings().gameOptions.empty());
  CHECK(key(jump) == platform::Key::Space);
  h.Press(false, false, false, false, false, true);
  h.Frame();

  // The same with a controller's buttons, any of which can be chosen: Back's own doesn't call it off.
  const auto pad = [&](const GameOption& o) { return GamePadInput(h.app->GetSettings().gameOptions, {"ssx3", {jump, boost}}, o); };
  const auto press = [&](platform::PadInput input) {
    ui::InputFrame pressed;
    pressed.padPressed = input;
    pressed.navCancel = input == platform::PadInput::East;
    h.Frame(pressed);
    h.Frame();
  };
  open(SettingsScreen::PadWindowId());
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::GameOptionId("ssx3", "pad_jump"));
  h.Press(false, false, false, false, true);
  CHECK(h.app->SettingsUi().CapturingKey());
  press(platform::PadInput::East);
  CHECK(pad(jump) == platform::PadInput::East);
  h.Press(false, false, false, false, true);
  press(platform::PadInput::West);  // the other one's: they swap
  CHECK(pad(jump) == platform::PadInput::West);
  CHECK(pad(boost) == platform::PadInput::East);
  CHECK(key(jump) == platform::Key::Space);  // the keys are another matter
  CHECK(ParseSettings(SerializeSettings(h.app->GetSettings())) == h.app->GetSettings());
  h.Press(false, false, false, false, true);
  for (int i = 0; i < 400; ++i) h.Frame();  // nothing pressed: it stops by itself
  CHECK(!h.app->SettingsUi().CapturingKey());
  CHECK(pad(jump) == platform::PadInput::West);
  SetGameOptionText(h.app->MutableSettings().gameOptions, "ssx3", "pad_jump", "nonsense");
  CHECK(pad(jump) == platform::PadInput::South);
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
  const ui::WidgetId graphics = SettingsScreen::CategoryId(SettingsPage::Games, "online", "Graphics"), events = SettingsScreen::CategoryId(SettingsPage::Games, "online", "Events");
  CHECK_EQ(h.ctx.FocusedId(), graphics);
  h.Press(false, false, false, false, true);  // closed: the next thing is the next category
  h.Frame();
  CHECK(ParseSettings(SerializeSettings(h.app->GetSettings())).closedCategories == std::vector<std::string>{"games.online.graphics"});
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), events);
  h.Press(true, false, false, false, false);
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(h.app->GetSettings().closedCategories.empty());
  h.Press(false, true, false, false, false);
  CHECK_EQ(h.ctx.FocusedId(), SettingsScreen::OnlineRowId(SettingsScreen::OnlineRow::RenderDistance));
  h.Press(false, false, false, true, false);  // Original -> Far
  CHECK_EQ(h.app->GetSettings().online.renderDistance, 4);
  h.Press(false, true, false, false, false);
  h.Press(false, false, true, false, false);  // High -> Original
  CHECK(!h.app->GetSettings().online.fullRiderDetail);
  h.Press(false, true, false, false, false);  // the next category
  h.Press(false, true, false, false, false);  // the ghost
  h.Press(false, true, false, false, false);  // sending runs
  h.Press(false, true, false, false, false);  // the chat
  h.Press(false, true, false, false, false);  // modded outfits
  h.Press(false, true, false, false, false);  // direct rooms
  h.Press(false, true, false, false, false);  // without the host
  h.Press(false, false, false, true, false);
  CHECK(h.app->GetSettings().online.goOnWithoutHost);
  h.Press(false, true, false, false, false);
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, true, false);  // mph -> km/h
  CHECK(h.app->GetSettings().online.metricSpeed);
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, true, false);  // the field of view, 100 -> 105
  CHECK_EQ(h.app->GetSettings().online.fieldOfView, 105);
  h.Press(false, true, false, false, false);
  h.Press(false, false, false, false, true);
  CHECK(!h.app->GetSettings().online.namesShowThrough);
  CHECK(h.app->GetSettings().gameOptions.empty());  // the games' own are left alone
}

// Each game's controls there are its own, whatever that game has in its own settings.
SSX_TEST(SsxOnlinesControlsCanBeChanged) {
  AppHarness h;
  const GameOption jump{"key_online_jump", "Jump", false, {}, "Space", "", true, true, "", platform::PadInput::South};
  const GameOption boost{"key_online_boost", "Boost", false, {}, "E", "", true, true, "", platform::PadInput::West};
  const GameOptionList list{"ssx3", {jump, boost}};
  h.app->SetOnlineControls({list});
  h.app->OpenSettings(SettingsPage::Controls);
  h.app->SettingsUi().SelectGame("online");
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> its tab
  h.Frame();
  const auto change = [&](ui::WidgetId row, const ui::InputFrame& to) {
    h.ctx.SetFocus(row);
    h.Frame();
    h.Press(false, false, false, false, true);
    h.Frame();
    CHECK(h.app->SettingsUi().WindowOpen());
    h.Press(false, false, false, false, true);  // the first of them
    CHECK(h.app->SettingsUi().CapturingKey());
    h.Frame(to);
    h.Frame();
    h.Press(false, false, false, false, false, true);
    h.Frame();
    CHECK(!h.app->SettingsUi().WindowOpen());
  };
  const GameOptionValues& values = h.app->GetSettings().gameOptions;
  ui::InputFrame to;
  to.padPressed = platform::PadInput::Start;  // the menu's
  change(SettingsScreen::OnlinePadWindowId("ssx3"), to);
  CHECK(values.empty());
  to.padPressed = platform::PadInput::West;
  change(SettingsScreen::OnlinePadWindowId("ssx3"), to);
  CHECK(GamePadInput(values, list, jump) == platform::PadInput::West && GamePadInput(values, list, boost) == platform::PadInput::South);
  to = {};
  to.keyPressed = platform::Key::E;
  change(SettingsScreen::OnlineKeyWindowId("ssx3"), to);
  CHECK(GameOptionKey(values, "ssx3", jump) == platform::Key::E && GameOptionKey(values, "ssx3", boost) == platform::Key::Space);
  CHECK(!values.contains("ssx3.key_jump") && !values.contains("ssx3.pad_jump"));
  CHECK(ParseSettings(SerializeSettings(h.app->GetSettings())) == h.app->GetSettings());
}

// They go by the game's own, whatever becomes of those, until the player makes them Custom.
SSX_TEST(SsxOnlinesControlsMatchTheGameOrAreCustom) {
  using platform::PadInput;
  const GameOption layout{"controls", "Control layout", false, {{"default", "Original"}, {"pro", "Pro"}}, "default", "Controller", false, true, "", PadInput::Unknown, 1};
  const auto key = [](const char* name, const char* fallback, PadInput plays) { return GameOption{name, "", false, {}, fallback, "", true, true, "", plays}; };
  const GameOptionList game{"ssx3", {layout, key("key_jump", "Space", PadInput::South), key("key_boost", "E", PadInput::West), key("key_pause", "Enter", PadInput::Start)}};
  GameOptionList list{"ssx3", {}};
  FollowGameControls(list, game);
  list.options.push_back(key("key_online_jump", "Space", PadInput::South));
  list.options.push_back(key("key_online_boost", "E", PadInput::West));
  const GameOption &jump = list.options[1], &boost = list.options[2];

  AppHarness h;
  Settings settings;
  settings.gameOptions = {{"ssx3.controls", "custom"}, {"ssx3.controls_base", "pro"}, {"ssx3.pad_jump", "west"}, {"ssx3.pad_boost", "start"}, {"ssx3.pad_pause", "south"}, {"ssx3.key_jump", "J"}};
  const GameOptionValues& values = settings.gameOptions;
  CHECK_EQ(GameLayout(values, list, 1).own, "pro");
  CHECK(GamePadInput(values, list, jump) == PadInput::West);
  CHECK(GamePadInput(values, list, boost) == PadInput::South);  // Start is always the menu's
  CHECK(GameOptionKey(values, list, jump) == platform::Key::J);
  // What was moved before there was a choice stays as it was.
  settings.gameOptions["ssx3.pad_online_jump"] = "north";
  CHECK(GamePadInput(values, list, jump) == PadInput::North && GameOptionKey(values, list, jump) == platform::Key::Space);

  // On the page: Custom starts as they are, and no longer follows the game.
  h.app->SetOnlineControls({list});
  h.app->OpenSettings(SettingsPage::Controls);
  h.app->SettingsUi().SelectGame("online");
  h.Frame();
  h.Frame();
  h.ctx.SetFocus(SettingsScreen::GameOptionId("ssx3", "online_controls"));
  h.Frame();
  h.Press(false, false, false, true, false);
  const GameOptionValues& stored = h.app->GetSettings().gameOptions;
  CHECK_EQ(GameOptionText(stored, "ssx3", "online_controls", ""), "custom");
  CHECK_EQ(GameLayout(stored, list, 1).own, "default");
  CHECK(ParseSettings(SerializeSettings(h.app->GetSettings())) == h.app->GetSettings());
  h.Press(false, false, true, false, false);  // back to the game's, with nothing changed: nothing is left
  CHECK(stored.empty());
}

// The race and the showoff down the same peak are two entries for one content id.
SSX_TEST(MapsListedForEachKindOfEventFollowIt) {
  using launcher::EventType;
  const std::vector<launcher::LobbyMap> maps = {{.name = "Hill", .contentId = "a", .event = EventType::Race},
                                                {.name = "Peak Race", .contentId = "p", .event = EventType::Race},
                                                {.name = "Peak Jam", .contentId = "p", .event = EventType::Slopestyle},
                                                {.name = "Bare", .event = EventType::Race},
                                                {.name = "Bare Too", .event = EventType::Slopestyle},
                                                {.name = "Mountain", .contentId = "m", .onlyFreeride = true}};
  CHECK_EQ(launcher::MapFor(maps, 1, EventType::Slopestyle), 2);
  CHECK_EQ(launcher::MapFor(maps, 2, EventType::Race), 1);
  CHECK_EQ(launcher::MapFor(maps, 2, EventType::Slopestyle), 2);
  CHECK_EQ(launcher::MapFor(maps, 0, EventType::Slopestyle), 0);  // any kind can be held on it
  CHECK_EQ(launcher::MapFor(maps, 3, EventType::Slopestyle), 3);  // no content: nothing to do with each other
  CHECK_EQ(launcher::MapFor(maps, 9, EventType::Race), 9);
  CHECK_EQ(launcher::MapFor(maps, 5, EventType::Freeride), 5);
  CHECK_EQ(launcher::MapFor(maps, 5, EventType::Race), 0);  // nothing else can be held on it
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

  // Picked from a list under its row, which Back closes without leaving the settings.
  h.ctx.SetFocus(EventLobbyScreen::ItemId(EventLobbyScreen::Item::EventSettings));
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::EventTypeId());
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::EventEntryId(0));
  h.Press(false, true, false, false, false);
  CHECK(lobby.Settings().type == EventType::Race);
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(lobby.Settings().type == EventType::Slopestyle && lobby.MapName() == "Peak Jam");
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::EventTypeId());
  h.Press(false, false, false, false, true);
  h.Frame();
  h.Press(false, false, false, false, false, true);
  h.Frame();
  CHECK(lobby.InEventSettings() && h.ctx.FocusedId() == EventLobbyScreen::EventTypeId() && lobby.Settings().type == EventType::Slopestyle);

  // So is the ghost, however many there are.
  std::vector<LeaderboardRun> runs;
  for (int i = 0; i < 30; ++i) {
    runs.push_back({lobby.MapContentId(), lobby.CurrentGame()->id, EventType::Slopestyle, "x/rider/r", "Rider", 60.0, 100u - i, 1, i == 29 ? "none.ghost" : std::format("{}.ghost", i), i >= 2, i >= 2 ? "Sam" : ""});
  }
  h.app->SetLeaderboards(runs);
  const auto open = [&] {
    h.ctx.SetFocus(EventLobbyScreen::GhostId());
    h.Press(false, false, false, false, true);
    h.Frame();
  };
  const auto take = [&](int entry) {
    h.ctx.SetFocus(EventLobbyScreen::GhostEntryId(entry));
    const AppResult got = h.Press(false, false, false, false, true);
    h.Frame();
    return got;
  };
  open();
  CHECK_EQ(h.ctx.FocusedId(), EventLobbyScreen::GhostEntryId(1));
  take(25);
  CHECK(lobby.GhostFile() == "23.ghost" && h.ctx.FocusedId() == EventLobbyScreen::GhostId());
  open();
  take(3);
  CHECK_EQ(lobby.GhostFile(), std::string("1.ghost"));
  // The player's own can be deleted on the leaderboards, once they said so twice.
  LeaderboardScreen& boards = h.app->LeaderboardsUi();
  h.app->OpenLeaderboards();
  boards.OpenAt(runs[0].courseId, runs[0].type, runs[0].gameId);
  h.Frame();
  const auto ask = [&] {
    h.ctx.SetFocus(LeaderboardScreen::RunId(1));
    h.Press(false, false, false, false, true);
    h.Frame();
    for (int i = 0; i < 6; ++i) h.Press(false, true, false, false, false);  // to the last of what can be done with it
    h.Press(false, false, false, false, true);
    h.Frame();
  };
  ask();
  CHECK(h.app->DialogOpen());
  h.Press(false, false, false, false, true);  // Cancel has the focus
  h.Frame();
  CHECK(!h.app->DialogOpen() && lobby.GhostFile() == "1.ghost");
  ask();
  h.Press(false, false, true, false, false);  // Delete, which is left of it
  AppResult deleted = h.Press(false, false, false, false, true);
  if (deleted.action == AppAction::None) deleted = h.Frame();
  CHECK(deleted.action == AppAction::RemoveRun && deleted.run.ghost == "1.ghost" && h.Frame().action == AppAction::None);
  runs.erase(runs.begin() + 1);
  h.app->SetLeaderboards(runs);
  CHECK_EQ(lobby.GhostFile(), std::string("0.ghost"));  // the best again

  // A knockdown is every game's, and goes by the race's map.
  for (launcher::GameEntry& e : h.app->Main().MutableEntries()) {
    if (e.id == "ssx3" || e.id == "ssx") e.state = launcher::InstallState::Installed;
  }
  std::vector<launcher::GameEventLists> lists = {{.gameId = "ssx3", .maps = maps, .characters = {{.name = "Mac", .contentId = "ssx3/rider/mac"}}},
                                                 {.gameId = "ssx", .maps = {{.name = "Own", .contentId = "o"}}, .characters = {{.name = "Zoe", .contentId = "ssx/rider/zoe"}}}};
  h.app->SetEventLists(std::move(lists));
  h.Frame();
  CHECK(lobby.PickGame("ssx3") && lobby.PickMap("p"));
  lobby.SetEventType(EventType::Knockdown);
  CHECK(lobby.Settings().type == EventType::Knockdown && lobby.CurrentGame()->id == "ssx3" && lobby.MapName() == "Peak Race" && !lobby.NotKept().empty());
  CHECK(lobby.PickGame("ssx") && lobby.PickMap("p") && lobby.CurrentGame()->id == "ssx" && lobby.Settings().type == EventType::Knockdown);
  // A time challenge is every game's, ridden alone.
  lobby.SetEventType(EventType::TimeChallenge);
  CHECK(lobby.PickGame("ssx3") && lobby.Settings().type == EventType::TimeChallenge && lobby.Opponents() == 0 && lobby.NotKept().empty());
  CHECK_EQ(lobby.ThisEvent().event, std::string("time_challenge"));
  launcher::EventLobbyScreen party(ui::Theme{}, launcher::LobbyKind::Online);
  party.SetLastEvent(lobby.ThisEvent());
  CHECK(party.Settings().type == EventType::TimeChallenge && party.Opponents() == 0);
  lobby.SetEventType(EventType::Race);
  CHECK(lobby.PickGame("ssx3") && lobby.CurrentGame()->id == "ssx3");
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

// In a party that votes, for what everybody has, and what the race's loading screen shows of it.
SSX_TEST(PartiesVoteForWhatEverybodyHas) {
  AppHarness h;
  h.app->SetEventLists({{"ssx3", {{"One", "", "", "ssx3/course/one"}, {"Two", "", "", "ssx3/course/two"}}, {{"Mac", "", "ssx3/rider/mac"}}}});
  EventLobbyScreen& lobby = h.app->LobbyUi();
  PartyView party;
  party.state = PartyView::State::Open;
  party.host = party.won = true;
  party.room.nextGame = party.room.nextMap = NextEvent::Vote;
  party.players = {{.name = "Mac", .me = true, .host = true, .canPlay = true, .games = {"ssx3"}}, {.name = "Zoe", .canPlay = true, .games = {"ssx3"}}};
  lobby.Reset(LobbyKind::Online);
  lobby.SetParty(party);
  CHECK(lobby.Votes() && lobby.CanPlay() && lobby.Pick().gameId.empty() && lobby.Pick().courseId.empty());  // no vote at first
  CHECK_EQ(lobby.VoteMaps().size(), size_t{2});
  lobby.TakeVotes({"ssx3", "ssx3/course/two"}, 5);
  CHECK_EQ(lobby.MapContentId(), "ssx3/course/two");
  lobby.TakeVotes({}, 5);
  CHECK_EQ(lobby.MapContentId(), "ssx3/course/two");  // nobody voted: it stays
  std::vector<std::string> drawn;
  for (u32 chance = 0; chance < 2; ++chance) lobby.TakeVotes({kAnyPick, kAnyPick}, chance << 12), drawn.push_back(lobby.MapContentId());
  CHECK(drawn[0] != drawn[1]);
  for (u32 chance = 0; chance < 4; ++chance) lobby.TakeVotes({"ssx3", AnyMapOf("ssx3")}, chance << 12), drawn.push_back(lobby.MapContentId());
  CHECK(std::all_of(drawn.begin(), drawn.end(), [](const std::string& id) { return id.starts_with("ssx3/course/"); }));

  VoteReveal reveal;
  VoteResult vote{.games = {.held = true}, .maps = {{{{"", "ssx3/course/one"}, 1}, {{"", kAnyPick}, 1}}, 1, true}, .played = {"ssx3", "ssx3/course/two", EventType::Slopestyle}};
  reveal.Show(vote, lobby.Content(), {{.gameId = "ssx3"}}, lobby.VoteMaps(), {});
  CHECK(reveal.Running() && reveal.Reels().size() == 2);  // though nobody voted for a game
  CHECK(reveal.Reels()[1].items.size() == 2 && reveal.Reels()[1].items[reveal.Reels()[1].won].name == "Two");
  // The game's wheel stops first, then the map's, and only then the race may go on.
  std::vector<float> stops;
  for (float t = 0.05f; reveal.Turning() && t < 60.0f; t += 0.05f) {
    reveal.Update(0.05f);
    if (reveal.TakeHeard().what == VoteReveal::Heard::What::Stops) stops.push_back(t);
  }
  CHECK(stops.size() == 2 && stops[1] - stops[0] > 1.0f && reveal.Running());
  vote.games.held = false;
  reveal.Show(vote, lobby.Content(), {{.gameId = "ssx3"}}, lobby.VoteMaps(), {});
  CHECK(reveal.Reels().size() == 1 && reveal.Reels()[0].title == "MAP");
  reveal.Update(0.05f);
  CHECK(reveal.Turning());
  reveal.Show({}, lobby.Content(), {}, {}, {});
  CHECK(!reveal.Shown());

  // One of them can stay the host's, whom a vote on the other one doesn't change it for.
  using Part = EventLobbyScreen::Part;
  party.room.nextMap = NextEvent::Host;
  lobby.SetParty(party);
  lobby.PickMap("ssx3/course/one");
  CHECK(lobby.Votes(Part::Game) && !lobby.Votes(Part::Map) && lobby.CanPlay());
  lobby.TakeVotes({"ssx3"}, 5u << 12);
  CHECK_EQ(lobby.MapContentId(), "ssx3/course/one");
  party.room.nextGame = NextEvent::Host, party.room.nextMap = NextEvent::Vote;
  lobby.SetParty(party);
  lobby.TakeVotes({{}, "ssx3/course/two"}, 5);
  CHECK(lobby.CurrentGame()->id == "ssx3" && lobby.MapContentId() == "ssx3/course/two");
  party.room.nextGame = NextEvent::Vote;

  party.players[1].games = {"other"};
  lobby.SetParty(party);
  CHECK(!lobby.CanPlay() && lobby.VoteGames().empty());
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
  CHECK(lobby.NotKept().find("modifiers") != std::string::npos);  // no ghost of that, and they are told
  party.choices.clear();
  lobby.SetParty(party);
  CHECK(lobby.NotKept().empty());
  party.players[0].characterId = "made/rider/1";  // somebody else's custom character is in the way as well
  lobby.SetParty(party);
  CHECK(lobby.NotKept().find("Mac") != std::string::npos);
  lobby.Reset(LobbyKind::SingleEvent);
  CHECK(lobby.Choices().empty() && lobby.NotKept().empty());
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

SSX_TEST(HostsRemovePlayersOnlyOnTheServerAndAfterAYes) {
  AppHarness h;
  h.app->SetEventLists({{"ssx3", {{"One", "", "", "ssx3/course/one"}}, {{"Mac", "", "ssx3/rider/mac"}}}});
  h.app->OpenDirectConnect();
  PartyView party;
  party.state = PartyView::State::Open;
  party.host = true, party.most = 6;
  party.gameId = "ssx3", party.courseId = "ssx3/course/one";
  party.players = {{.name = "Mac", .me = true, .host = true, .canPlay = true}, {.name = "Zoe", .canPlay = true}};
  const auto show = [&] { h.app->SetParty(party), h.Frame(), h.Frame(); };
  const auto press = [&](ui::WidgetId id) {
    h.ctx.SetFocus(id);
    h.Frame();
    const AppResult r = h.Press(false, false, false, false, true);
    return r.action != AppAction::None ? r : h.Frame();
  };
  show();
  press(EventLobbyScreen::ItemId(EventLobbyScreen::Item::RoomSettings));
  press(EventLobbyScreen::RemoveId());
  CHECK(h.app->LobbyUi().InRoomSettings());  // nobody the server could keep out
  party.server = true, party.players[1].slot = 2;
  show();
  press(EventLobbyScreen::RemoveId());
  CHECK(!h.app->LobbyUi().InRoomSettings() && h.ctx.FocusedId() == EventLobbyScreen::RemovePlayerId(2));
  press(EventLobbyScreen::RemovePlayerId(2));
  CHECK(h.app->DialogOpen());
  CHECK(h.Press(false, false, false, false, true).action == AppAction::None && !h.app->DialogOpen());  // on Cancel at first
  press(EventLobbyScreen::RemovePlayerId(2));
  const AppResult r = press(ui::HashId("dialog_button", 1));
  CHECK(r.action == AppAction::RemovePlayer && r.slot == 2 && r.name == "Zoe");

  press(EventLobbyScreen::RemovePlayerId(2));
  party.players[1].name = "Eddie";  // Zoe left while the question was up, and somebody else has the place
  show();
  CHECK(press(ui::HashId("dialog_button", 1)).action == AppAction::None);
  party.players.pop_back();
  show();
  CHECK(h.app->LobbyUi().InRoomSettings());  // nobody is left to remove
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

  // Two more fit, and not a third.
  join.startPressed = {6, 7, 8};
  h.Frame(join);
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), kMaxLocalPlayers);
  CHECK(h.app->ClaimedSources() == std::vector<ui::InputSource>({5, 6, 7}));
  h.Frame(Guest(6, ui::NavButton::Cancel));
  h.app->DropGuest(7);  // unplugged while something else had the screen
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 2);
  h.app->LobbyUi().SetGuestOutfit(1, "x", "worn");
  CHECK(h.app->LobbyUi().GuestOutfit(1, "x") == "worn");
  h.app->LobbyUi().SetGuestOutfit(2, "x", "worn");  // nobody is there
  CHECK(!h.app->LobbyUi().GuestOutfit(2, "x"));
  join.startPressed = {5};

  // A guest's stick changes nothing, for them or the host.
  const ui::WidgetId hostFocus = h.ctx.FocusedId();
  const CharacterChoice hostCharacter = h.app->LobbyUi().Seat(0).character;
  const CharacterChoice guestCharacter = h.app->LobbyUi().Seat(1).character;
  for (const ui::NavButton way : {ui::NavButton::Left, ui::NavButton::Right, ui::NavButton::Up, ui::NavButton::Down}) {
    h.Frame(Guest(5, way));
    CHECK(h.app->LobbyUi().Seat(1).character == guestCharacter && h.app->LobbyUi().Seat(0).character == hostCharacter);
    CHECK_EQ(h.ctx.FocusedId(), hostFocus);
  }

  // They pick in the window with everybody, in which their controller is the one that moves.
  h.Frame(Guest(5, ui::NavButton::PickUp));
  CHECK(h.app->LobbyUi().CharacterPickerOpen() && h.app->LobbyUi().PickerSeat() == 1);
  CHECK(h.app->ClaimedSources().empty());
  h.Frame();
  h.ctx.SetFocus(EventLobbyScreen::CharacterEntryId(0));
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(!h.app->LobbyUi().PickerOpen());
  CHECK_EQ(h.app->LobbyUi().Seat(1).character.index, 0);
  CHECK(h.app->LobbyUi().Seat(0).character == hostCharacter);
  CHECK_EQ(h.ctx.FocusedId(), hostFocus);
  CHECK(h.app->ClaimedSources() == std::vector<ui::InputSource>{5});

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
  h.Frame(From(3));  // host driving the menus with gamepad 2, from before the lobby
  h.app->OpenSingleEvent();
  ui::InputFrame start;
  start.startPressed = {3};
  h.Frame(start);
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 1);
  ui::InputFrame keyboard;
  keyboard.startPressed = {ui::kKeyboardSource};
  h.Frame(keyboard);
  CHECK_EQ(h.app->LobbyUi().PlayerCount(), 1);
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

SSX_TEST(ShoulderButtonsGoThroughPagesAndTabs) {
  AppHarness h;
  const auto step = [&](bool next) {
    ui::InputFrame in;
    (next ? in.navNextTab : in.navPrevTab) = true;
    h.Frame(in);
    h.Frame();
  };
  SettingsScreen& settings = h.app->SettingsUi();
  h.app->OpenSettings(SettingsPage::Games);
  h.Frame();
  h.Frame();
  step(true);
  CHECK(settings.Page() == SettingsPage::Display);
  step(false);
  step(false);  // round to the last
  CHECK(settings.Page() == SettingsPage::Launcher);
  CHECK_EQ(h.ctx.FocusedId(), settings.TabId(SettingsPage::Launcher));
  step(true);
  step(true);
  h.Press(false, false, false, false, true);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("disp_mode"));
  step(true);  // from a page's rows to the next one's
  CHECK(settings.Page() == SettingsPage::Graphics);
  CHECK_EQ(h.ctx.FocusedId(), ui::HashId("gfx_scale"));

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
  h.app->OpenDirectConnect();
  h.Frame();
  h.ctx.SetFocus(JoinScreen::UsernameId());
  h.Frame();
  h.Press(false, false, false, false, true);  // no key came with it: a controller
  CHECK(h.app->JoinUi().KeyboardOpen());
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
  CHECK(!h.app->JoinUi().KeyboardOpen());
  CHECK(h.app->InJoin());
  CHECK(h.app->GetSettings().online.username == "Z");
  h.Frame();
  CHECK_EQ(h.ctx.FocusedId(), JoinScreen::UsernameId());
  // Start is Done, whichever key it is on, and types nothing.
  h.Press(false, false, false, false, true);
  CHECK(h.app->JoinUi().KeyboardOpen());
  h.Frame();
  ui::InputFrame start;
  start.startPressed.push_back(7);
  h.Frame(start);
  CHECK(!h.app->JoinUi().KeyboardOpen() && h.app->GetSettings().online.username == "Z");
}

// A game's own layouts stay as they are: changing one makes it the player's own, which is kept while another is chosen.
SSX_TEST(ChangingALayoutMakesItCustom) {
  AppHarness h;
  GameOption layout{"controls", "Control layout", false, {{"default", "Original"}, {"pro", "Pro"}}, "default", "Controller", false, true, "", platform::PadInput::Unknown, 1};
  GameOption second = layout;
  second.key = "controls_2", second.layoutOf = 2;
  const GameOption jump{"key_jump", "Jump", false, {}, "Space", "Keyboard", true, true, "", platform::PadInput::South};
  const GameOption boost{"key_boost", "Boost", false, {}, "E", "Keyboard", true, true, "", platform::PadInput::West};
  const GameOptionList list{"ssx3", {layout, jump, boost, second}};
  h.app->SetGameOptions({list});
  h.app->OpenSettings(SettingsPage::Controls);
  h.app->SettingsUi().SelectGame("ssx3");
  GameOptionValues& values = h.app->MutableSettings().gameOptions;
  h.Frame();
  h.Frame();
  h.Press(false, false, false, true, false);  // side bar -> its tab
  h.Frame();
  const auto on = [&](std::string_view own, bool custom, int player = 1) {
    const ControlLayout now = GameLayout(values, list, player);
    return now.own == own && now.custom == custom;
  };
  CHECK(on("default", false));
  SetGameOptionText(values, "ssx3", "controls", "pro");
  h.ctx.SetFocus(SettingsScreen::PadWindowId());
  h.Frame();
  h.Press(false, false, false, false, true);
  h.Frame();
  CHECK(h.app->SettingsUi().WindowOpen());
  const auto give = [&](platform::PadInput input) {
    ui::InputFrame in;
    in.padPressed = input;
    h.Frame(in);
    h.Frame();
  };
  h.Press(false, false, false, false, true);
  ui::InputFrame esc;
  esc.keyPressed = platform::Key::Escape;
  h.Frame(esc);
  CHECK(on("pro", false));  // nothing was changed
  h.Press(false, false, false, false, true);
  give(platform::PadInput::West);
  CHECK(on("pro", true));
  CHECK(on("default", false, 2));
  CHECK(GamePadInput(values, list, jump) == platform::PadInput::West);
  CHECK(GamePadInput(values, list, boost) == platform::PadInput::South);
  CHECK(GamePadInput(values, list, jump, 2) == platform::PadInput::South);

  SetGameOptionText(values, "ssx3", "controls", "default");
  h.Frame();
  CHECK(GamePadInput(values, list, jump) == platform::PadInput::South);
  h.Press(false, false, false, false, true);  // would end the Custom one, so it is asked first
  CHECK(!h.app->SettingsUi().CapturingKey());
  SetGameOptionText(values, "ssx3", "controls", kCustomLayout);
  CHECK(on("pro", true));
  CHECK(GamePadInput(values, list, jump) == platform::PadInput::West);
  SetGameOptionText(values, "ssx3", "controls", "default");
  h.Press(false, false, false, false, true);
  CHECK(h.app->SettingsUi().CapturingKey());
  give(platform::PadInput::North);
  CHECK(on("default", true));
  CHECK(GamePadInput(values, list, jump) == platform::PadInput::North);
  CHECK(GamePadInput(values, list, boost) == platform::PadInput::West);
  CHECK(ParseSettings(SerializeSettings(h.app->GetSettings())) == h.app->GetSettings());
  SetGameOptionText(values, "ssx3", "controls", "nonsense");
  CHECK(on("default", false));
}

SSX_TEST(MouseButtonsCanBeBoundToAGame) {
  AppHarness h;
  h.app->SetGameOptions({{"ssx3", {{"key_jump", "Jump", false, {}, "Space", "Keyboard", true, true}, {"key_boost", "Boost", false, {}, "E", "Keyboard", true, true}}}});
  h.app->OpenSettings(SettingsPage::Controls);
  h.app->SettingsUi().SelectGame("ssx3");
  h.Frame();
  h.Frame();
  const auto bound = [&](std::string_view option) { return GameOptionText(h.app->GetSettings().gameOptions, "ssx3", option, ""); };
  h.ctx.SetFocus(SettingsScreen::KeyWindowId());
  h.Frame();
  h.Press(false, false, false, false, true);  // opens the window with them
  h.Frame();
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

// What ends something for everybody asks first, and Cancel has the focus.
SSX_TEST(GameMenuAsksBeforeItEndsAnEvent) {
  AppHarness h;
  h.app->OpenGameMenu("Test Game", {}, false, "", {.last = {"end", "End Event"}, .lastTitle = "End the event?", .lastAsks = "For everybody."});
  const auto ask = [&] {
    h.ctx.SetFocus(ui::HashId("game_menu", 5));
    h.MenuPress(false, false, false);
    CHECK(h.MenuPress(false, false, true) == GameMenuAction::None && h.app->DialogOpen());
    h.MenuPress(false, false, false);
  };
  h.MenuPress(false, false, false);
  ask();
  CHECK(h.MenuPress(false, false, true) == GameMenuAction::None);  // Cancel
  CHECK(!h.app->DialogOpen() && h.app->TakeCheatChanges().empty());
  ask();
  CHECK(h.MenuPress(false, false, false, true) == GameMenuAction::None && !h.app->DialogOpen());  // Back
  ask();
  h.ctx.SetFocus(ui::HashId("dialog_button", 1));
  h.MenuPress(false, false, false);
  CHECK(h.MenuPress(false, false, true) == GameMenuAction::Resume);
  const auto changes = h.app->TakeCheatChanges();
  CHECK(changes.size() == 1 && changes[0].first == "end");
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

// Settings > Launcher > Launcher style on "Last game played".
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
