#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/launcher/text_keyboard.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::launcher {

// The player's best run on one of the online leaderboards.
struct ServerRun {
  std::string courseId, gameId, riderId;  // content ids; what isn't installed here is shown as such
  EventType type = EventType::Race;
  int place = 0, of = 0;
  double time = 0.0;  // seconds
  u32 points = 0;     // for events that go by them
  bool old = false;   // ridden before the riding changed
};

// Who plays, as far as the official server knows (docs/adr/0012-sign-in-and-profiles.md). Signing in is Discord's: the player
// approves it on Discord's own page, in the browser. The launcher never sees a password.
struct ServerAccount {
  enum class State { Guest, SigningIn, NeedsName, SignedIn, Banned };
  State state = State::Guest;
  bool busy = false;         // the server is being asked for something
  bool kept = false;         // they are signed in as far as this machine knows, whether or not the server was asked yet
  std::string problem;       // why the last thing didn't work, in a line
  std::string link;          // signing in: the page to do it on; empty until it is known
  std::string suggested;     // NeedsName: a name to begin with
  std::string name;          // as others see them
  std::string nameFrom;      // the day it can be changed again; empty: now
  std::string rider, board;  // the ones they show on their profile, by content id; empty: none
  bool shown = true;         // their runs are on the leaderboards for others
  std::string since;         // the month they joined
  std::vector<ServerRun> runs;
  std::string tag;                  // what the server's owner made them, such as "Admin"; empty for most
  StaffPowers powers;
  std::string banReason, banUntil;  // until: a day; empty for good
};

// SSX Online's official server as the app tells the launcher. There is none yet (docs/online-todo.md), so it is NotOpen
// but for --server, for tests, and --server-preview, which shows the screen with made-up parties.
struct ServerView {
  enum class State { NotOpen, Ready, Connecting, Online, Unreachable };  // Ready: there is one, but nothing was asked of it yet
  State state = State::NotOpen;
  bool preview = false;      // made up, which the screen says
  bool guests = true;        // it lets those in by a code who aren't signed in
  bool wrongVersion = false;  // it turned this build away
  std::string wants;          // the version it takes then; empty: it didn't say
  bool offline = false;       // it answers, but says that online play is switched off
  bool hasParties = false;   // it can bring players together; without it there are only accounts
  ServerAccount account;
  int playersOnline = 0;
  std::vector<ListedRoom> parties;  // in the order to show them
  bool asksDirect = false;          // to join a room on somebody's own machine: JoinDirect or DropDirect is the answer
};

enum class ServerAction { None, Back, DirectConnect, QuickMatch, CreateParty, JoinCode, JoinParty, JoinDirect, DropDirect, Refresh, SignIn, OpenSignIn, CancelSignIn, SetName, SetGuestName, SetProfile, GetData, SignOut, SignOutEverywhere, DeleteAccount, OpenDiscord };

struct ServerResult {
  ServerAction action = ServerAction::None;
  std::string code;        // JoinCode: complete
  std::string partyId;     // JoinParty
  bool listed = true;      // CreateParty: anybody may join, else only with its code
  int most = 0;            // CreateParty: players
  bool room = false;       // CreateParty: the server holds it for this player if it can, called `name`, with `gameId` and `next`
  std::string gameId;
  NextEvent next = NextEvent::Vote;
  std::string name;          // SetName, SetGuestName
  std::string rider, board;  // SetProfile
  bool shown = true;         // SetProfile
};

// Codes have no letters or digits that are easily taken for others.
inline constexpr std::string_view kCodeLetters = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
inline constexpr size_t kCodeLength = 6;
std::string SanitizeCode(std::string_view text);  // in capitals, without what no code has

// Online Play, through the official server:
//   top right   how the server is doing, and how many are playing
//   left        Quick Match, Create Party, Join by Code, and the way to our Discord server
//   right       the open parties, by kind of event and game; or the code to put in; or the new party's settings
//   bottom      who is signed in, which leads to their profile and account, and Back
// Guests can only join by code; for everything else they are asked to sign in.
class ServerScreen {
public:
  static constexpr int kFewestPlayers = kFewestRoomPlayers, kMostPlayers = kMostServerPlayers;

  explicit ServerScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  void Open();  // on the parties, with Quick Match in focus
  void AskGuestName();  // once open: what somebody who doesn't sign in is called
  // `content`: the installed games, for the names and pictures of maps. `guestName`: what guests are called.
  ServerResult Update(ui::Context& ui, render::Canvas& canvas, const ServerView& server, const LobbyContent& content,
                      const std::string& guestName = {});

  static ui::WidgetId QuickMatchId();
  static ui::WidgetId CreateId();
  static ui::WidgetId CodeId();
  static ui::WidgetId DiscordId();
  static ui::WidgetId DirectId();      // shown while there is no server
  static ui::WidgetId RefreshId();
  static ui::WidgetId EventFilterId();  // which parties to list: each opens a drop-down
  static ui::WidgetId GameFilterId();
  static ui::WidgetId FilterEntryId(int entry);  // of the one that is open; 0 is all of them
  static ui::WidgetId PartyId(int index);
  static ui::WidgetId LetterId(int letter);  // index into kCodeLetters
  static ui::WidgetId JoinCodeId();
  static ui::WidgetId RoomNameId();
  static ui::WidgetId ListedId();
  static ui::WidgetId MostId();
  static ui::WidgetId MakeId();
  static ui::WidgetId SignInId();
  static ui::WidgetId OpenSignInId();
  static ui::WidgetId CancelSignInId();
  static ui::WidgetId AccountId();  // the plate with the player's name
  static ui::WidgetId AccountTabId(int tab);  // Profile, Runs, Account
  static ui::WidgetId RiderId();
  static ui::WidgetId BoardId();
  static ui::WidgetId ShownId();
  static ui::WidgetId RunId(int index);
  static ui::WidgetId RenameId();
  static ui::WidgetId NameId();     // the box for a name
  static ui::WidgetId NameOkId();
  static ui::WidgetId DataId();
  static ui::WidgetId SignOutId();
  static ui::WidgetId SignOutEverywhereId();
  static ui::WidgetId DeleteAccountId();
  static ui::WidgetId BackId();

  const std::string& Code() const { return code_; }
  void SetRoomName(const std::string& name) { roomName_ = name; }  // what a new party is called at first; empty: after the player
  bool KeyboardOpen() const { return keyboard_.IsOpen(); }
  bool HasTabs() const { return panel_ == Panel::Account; }

private:
  enum class Panel { Parties, Code, Create, Account, Name };
  static constexpr int kAccountTabs = 3;
  enum class Filter { None, Event, Game };
  struct Frame;

  void ShowPanel(Panel panel);
  void DrawStatus(const Frame& f, const ServerView& server);
  void DrawParties(const Frame& f, const ServerView& server, const LobbyContent& content, ServerResult& result);
  bool DrawFilters(const Frame& f, const LobbyContent& content, ui::WidgetId below);  // whether Refresh was pressed
  void DrawFilterList(const Frame& f, const LobbyContent& content);  // the open one, over everything else
  void DrawCode(const Frame& f, ServerResult& result);
  void DrawCreate(const Frame& f, const ServerAccount& account, const LobbyContent& content, ServerResult& result);
  void DrawSignIn(const Frame& f, const ServerAccount& account, bool guests, ServerResult& result);
  void DrawSigningIn(const Frame& f, const ServerAccount& account, ServerResult& result);
  void DrawBanned(const Frame& f, const ServerAccount& account, ServerResult& result);
  void DrawName(const Frame& f, const ServerAccount& account, ServerResult& result);
  void DrawAccount(const Frame& f, const ServerAccount& account, const LobbyContent& content, ServerResult& result);
  void DrawProfile(const Frame& f, const ServerAccount& account, const LobbyContent& content, float top);
  void DrawRuns(const Frame& f, const ServerAccount& account, const LobbyContent& content, float top);
  void DrawManage(const Frame& f, const ServerAccount& account, float top, ServerResult& result);
  void StopTyping(ui::Context& ui);
  void DrawPlate(const Frame& f, const ServerAccount& account, const std::string& guestName, bool guests, const Rect& rect);
  void DrawFace(const Frame& f, const std::string& name, float x, float y, float size);

  ui::Theme theme_;
  Panel panel_ = Panel::Parties;
  ServerAccount::State account_ = ServerAccount::State::Guest;  // in the last frame
  bool off_ = false, wasOff_ = false;  // the server is offline; or was, until it is on again
  Filter filter_ = Filter::None;  // the open drop-down
  float filterX_ = 0.0f, filterWidth_ = 0.0f;  // where its button is
  int event_ = 0;         // 0 every kind, else EventType + 1
  std::string gameId_;    // empty: every game
  int scroll_ = 0;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
  // Focus for the next frame: moved at once, the press that moved it would press what gets it as well.
  ui::WidgetId focusNext_ = ui::kNoWidget;
  std::string code_;
  ui::WidgetId editing_ = ui::kNoWidget;
  int listed_ = 0;        // index of "Anybody", "With the code"
  int most_ = kUsualRoomPlayers;
  int roomGame_ = 0, roomNext_ = 1;
  std::string roomName_;
  int accountTab_ = 0;
  int runScroll_ = 0;
  std::string name_, nameBefore_;  // what is in the box, and what they were called when it was opened
  TextKeyboard keyboard_;
  bool keyboardNew_ = false;  // opened this frame
  bool keyboardRoom_ = false;  // for the party's name, else the player's
  // What was chosen for the profile, and is sent once nothing more changes for a moment.
  struct ProfileChoice {
    std::string rider, board;
    bool shown = true;
    float waits = 0.0f;
  };
  std::optional<ProfileChoice> profile_;
};

}  // namespace ssx::launcher
