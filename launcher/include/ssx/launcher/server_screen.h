#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::launcher {

// A party the official server lists: anybody can join it.
struct ServerParty {
  std::string id;            // the server's name for it
  std::string host;          // the player's name
  std::string gameId;        // the game it is played as
  std::string courseId;      // content id; one that isn't installed here is shown as such
  EventType type = EventType::Race;
  int players = 0, most = 0;
  bool raceOn = false;       // who joins now waits for the next one
  int ping = -1;             // ms; -1 if it isn't known
};

// Who plays, as far as the official server knows. Signing in is Discord's: the player approves it on Discord's own page,
// in the browser here or, by a short code, on another device such as a phone. The launcher never sees a password.
struct ServerAccount {
  enum class State { Guest, SigningIn, SignedIn };
  State state = State::Guest;
  std::string name;  // signed in: as others see them
  std::string code;  // signing in: to put in at linkAddress on another device
  std::string linkAddress;  // short, as it is shown
  std::string link;         // the same place with the code in it, for the browser here; https only
};

// SSX Online's official server as the app tells the launcher. There is none yet (docs/online-todo.md), so it is NotOpen
// but for --server-preview, which shows the screen with made-up parties.
struct ServerView {
  enum class State { NotOpen, Connecting, Online, Unreachable };
  State state = State::NotOpen;
  bool preview = false;      // made up, which the screen says
  ServerAccount account;
  int playersOnline = 0;
  std::vector<ServerParty> parties;  // in the order to show them
};

enum class ServerAction { None, Back, DirectConnect, QuickMatch, CreateParty, JoinCode, JoinParty, Refresh, SignIn, OpenSignIn, CancelSignIn, SignOut, DeleteAccount };

struct ServerResult {
  ServerAction action = ServerAction::None;
  std::string code;        // JoinCode: complete
  std::string partyId;     // JoinParty
  bool listed = true;      // CreateParty: anybody may join, else only with its code
  int most = 0;            // CreateParty: players
};

// Codes have no letters or digits that are easily taken for others.
inline constexpr std::string_view kCodeLetters = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
inline constexpr size_t kCodeLength = 6;
std::string SanitizeCode(std::string_view text);  // in capitals, without what no code has

// Online Play, through the official server:
//   top right   how the server is doing, and how many are playing
//   left        Quick Match, Create Party, Join by Code
//   right       the open parties, by kind of event and game; or the code to put in; or the new party's settings
//   bottom      who is signed in, and Back
// Guests can only join by code; for everything else they are asked to sign in.
class ServerScreen {
public:
  static constexpr int kFewestPlayers = kFewestRoomPlayers, kMostPlayers = kMostRoomPlayers;

  explicit ServerScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  void Open();  // on the parties, with Quick Match in focus
  // `content`: the installed games, for the names and pictures of maps. `guestName`: what guests are called.
  ServerResult Update(ui::Context& ui, render::Canvas& canvas, const ServerView& server, const LobbyContent& content,
                      const std::string& guestName = {});

  static ui::WidgetId QuickMatchId();
  static ui::WidgetId CreateId();
  static ui::WidgetId CodeId();
  static ui::WidgetId DirectId();      // shown while there is no server
  static ui::WidgetId RefreshId();
  static ui::WidgetId EventFilterId();  // which parties to list: each opens a drop-down
  static ui::WidgetId GameFilterId();
  static ui::WidgetId FilterEntryId(int entry);  // of the one that is open; 0 is all of them
  static ui::WidgetId PartyId(int index);
  static ui::WidgetId LetterId(int letter);  // index into kCodeLetters
  static ui::WidgetId JoinCodeId();
  static ui::WidgetId ListedId();
  static ui::WidgetId MostId();
  static ui::WidgetId MakeId();
  static ui::WidgetId SignInId();
  static ui::WidgetId OpenSignInId();
  static ui::WidgetId CancelSignInId();
  static ui::WidgetId AccountId();  // the plate with the player's name
  static ui::WidgetId SignOutId();
  static ui::WidgetId DeleteAccountId();
  static ui::WidgetId BackId();

  const std::string& Code() const { return code_; }

private:
  enum class Panel { Parties, Code, Create, Account };
  enum class Filter { None, Event, Game };
  struct Frame;

  void ShowPanel(Panel panel);
  void DrawStatus(const Frame& f, const ServerView& server);
  void DrawParties(const Frame& f, const ServerView& server, const LobbyContent& content, ServerResult& result);
  bool DrawFilters(const Frame& f, const LobbyContent& content, ui::WidgetId below);  // whether Refresh was pressed
  void DrawFilterList(const Frame& f, const LobbyContent& content);  // the open one, over everything else
  void DrawCode(const Frame& f, ServerResult& result);
  void DrawCreate(const Frame& f, ServerResult& result);
  void DrawSignIn(const Frame& f, ServerResult& result);
  void DrawSigningIn(const Frame& f, const ServerAccount& account, ServerResult& result);
  void DrawAccount(const Frame& f, const ServerAccount& account, ServerResult& result);
  void DrawPlate(const Frame& f, const ServerAccount& account, const std::string& guestName, const Rect& rect);
  void DrawFace(const Frame& f, const std::string& name, float x, float y, float size);

  ui::Theme theme_;
  Panel panel_ = Panel::Parties;
  ServerAccount::State account_ = ServerAccount::State::Guest;  // in the last frame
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
};

}  // namespace ssx::launcher
