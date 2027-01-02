#include "ssx/launcher/server_screen.h"

#include "room_row.h"
#include "screen_common.h"
#include "ssx/launcher/leaderboard_screen.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kBottom = 64.0f;
constexpr float kPageTop = 200.0f;
constexpr float kButton = 76.0f;
constexpr float kGap = 14.0f;
constexpr float kColumnGap = 40.0f;
constexpr float kPad = 24.0f;
constexpr float kTabHeight = 56.0f;
constexpr float kPartyHeight = 88.0f;  // at least; as many as there is room for share it all
constexpr float kPartyGap = 6.0f;
constexpr float kBackWidth = 260.0f;
constexpr int kLetterColumns = 8;
constexpr int kLetterRows = static_cast<int>(kCodeLetters.size()) / kLetterColumns;

const char* const kDot = "  \xC2\xB7  ";

using detail::FindGame;
using detail::FindMap;

}  // namespace

struct ServerScreen::Frame : detail::ScreenFrame {
  float x = 0.0f, width = 0.0f, bottom = 0.0f;  // the right side; it starts at kPageTop

  enum class Side { Left, Right, Centre };
  // A line of text centred on `y` (virtual units, as `at` and `room`), made smaller if it is wider than `room`.
  void Say(render::FontId font, float px, float at, float y, float room, Color colour, const std::string& text, Side side = Side::Left) const {
    px *= s;
    if (const float w = canvas.MeasureText(font, px, text); w > room * s && w > 0.0f) px *= std::max(0.0f, room * s) / w;
    const float w = side == Side::Left ? 0.0f : canvas.MeasureText(font, px, text);
    canvas.DrawTextBaseline(font, px, Vec2(at * s - (side == Side::Right ? w : side == Side::Centre ? w * 0.5f : 0.0f), CapBaseline(font, px, y * s)), colour, text);
  }
};

std::string SanitizeCode(std::string_view text) {
  std::string out;
  for (char c : text) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    if (kCodeLetters.find(c) != std::string_view::npos && out.size() < kCodeLength) out += c;
  }
  return out;
}

ui::WidgetId ServerScreen::QuickMatchId() { return ui::HashId("server_quick"); }
ui::WidgetId ServerScreen::RoomNameId() { return ui::HashId("server_room_name"); }
ui::WidgetId ServerScreen::CreateId() { return ui::HashId("server_create"); }
ui::WidgetId ServerScreen::CodeId() { return ui::HashId("server_code"); }
ui::WidgetId ServerScreen::DiscordId() { return ui::HashId("server_discord"); }
ui::WidgetId ServerScreen::DirectId() { return ui::HashId("server_direct"); }
ui::WidgetId ServerScreen::RefreshId() { return ui::HashId("server_refresh"); }
ui::WidgetId ServerScreen::EventFilterId() { return ui::HashId("server_event"); }
ui::WidgetId ServerScreen::GameFilterId() { return ui::HashId("server_game"); }
ui::WidgetId ServerScreen::FilterEntryId(int entry) { return ui::HashId("server_filter", entry); }
ui::WidgetId ServerScreen::PartyId(int index) { return ui::HashId("server_party", index); }
ui::WidgetId ServerScreen::LetterId(int letter) { return ui::HashId("server_letter", letter); }
ui::WidgetId ServerScreen::JoinCodeId() { return ui::HashId("server_code_join"); }
ui::WidgetId ServerScreen::ListedId() { return ui::HashId("server_listed"); }
ui::WidgetId ServerScreen::MostId() { return ui::HashId("server_most"); }
ui::WidgetId ServerScreen::MakeId() { return ui::HashId("server_make"); }
ui::WidgetId ServerScreen::SignInId() { return ui::HashId("server_sign_in"); }
ui::WidgetId ServerScreen::OpenSignInId() { return ui::HashId("server_sign_in_open"); }
ui::WidgetId ServerScreen::CancelSignInId() { return ui::HashId("server_sign_in_cancel"); }
ui::WidgetId ServerScreen::AccountId() { return ui::HashId("server_account"); }
ui::WidgetId ServerScreen::AccountTabId(int tab) { return ui::HashId("server_account_tab", tab); }
ui::WidgetId ServerScreen::RiderId() { return ui::HashId("server_rider"); }
ui::WidgetId ServerScreen::BoardId() { return ui::HashId("server_board"); }
ui::WidgetId ServerScreen::ShownId() { return ui::HashId("server_shown"); }
ui::WidgetId ServerScreen::RunId(int index) { return ui::HashId("server_run", index); }
ui::WidgetId ServerScreen::RenameId() { return ui::HashId("server_rename"); }
ui::WidgetId ServerScreen::NameId() { return ui::HashId("server_name"); }
ui::WidgetId ServerScreen::NameOkId() { return ui::HashId("server_name_ok"); }
ui::WidgetId ServerScreen::DataId() { return ui::HashId("server_data"); }
ui::WidgetId ServerScreen::SignOutEverywhereId() { return ui::HashId("server_sign_out_everywhere"); }
ui::WidgetId ServerScreen::SignOutId() { return ui::HashId("server_sign_out"); }
ui::WidgetId ServerScreen::DeleteAccountId() { return ui::HashId("server_delete_account"); }
ui::WidgetId ServerScreen::BackId() { return ui::HashId("server_back"); }

void ServerScreen::Open() {
  panel_ = Panel::Parties;
  filter_ = Filter::None;
  scroll_ = 0;
  code_.clear();
  focusNext_ = ui::kNoWidget;
}

void ServerScreen::AskGuestName() {
  name_.clear();
  ShowPanel(Panel::Name);
}

void ServerScreen::ShowPanel(Panel panel) {
  if (panel == Panel::Parties) focusNext_ = panel_ == Panel::Code ? CodeId() : CreateId();  // where they came from
  if (panel == Panel::Parties && panel_ == Panel::Account) focusNext_ = AccountId();
  if (panel == Panel::Code) focusNext_ = LetterId(0);
  if (panel == Panel::Create) focusNext_ = ListedId();
  if (panel == Panel::Account) focusNext_ = panel_ == Panel::Name ? RenameId() : AccountTabId(accountTab_);
  if (panel == Panel::Name) focusNext_ = NameId();
  panel_ = panel;
}

ServerResult ServerScreen::Update(ui::Context& ui, render::Canvas& canvas, const ServerView& server, const LobbyContent& content, const std::string& guestName) {
  Frame f{detail::MakeFrame(ui, canvas)};
  const float s = f.s;
  ServerResult result;
  detail::DrawBackground(f, theme_, true);
  ui.SetDefaultFocus(QuickMatchId());
  using Account = ServerAccount::State;
  // Whether it can be signed in to; what it says about parties is another matter.
  const bool online = !server.offline && (server.state == ServerView::State::Online || server.state == ServerView::State::Ready);
  const bool signingIn = online && server.account.state == Account::SigningIn;
  const bool naming = online && server.account.state == Account::NeedsName, banned = online && server.account.state == Account::Banned;
  const bool guest = online && server.account.state != Account::SignedIn;
  if (server.account.state != account_ && online) {
    account_ = server.account.state;
    panel_ = Panel::Parties;
    accountTab_ = runScroll_ = 0;
    profile_.reset();
    if (naming) name_ = SanitizeUsername(server.account.suggested.empty() ? guestName : server.account.suggested), nameBefore_.clear();
    focusNext_ = signingIn ? OpenSignInId() : naming ? NameOkId() : banned ? DirectId() : guest ? SignInId() : QuickMatchId();
  }
  const bool plainGuest = online && server.account.state == Account::Guest;
  if (!online || server.account.state != Account::SignedIn) panel_ = panel_ == Panel::Account || (panel_ == Panel::Name && !plainGuest) ? Panel::Parties : panel_;
  else if (panel_ == Panel::Name && server.account.name != nameBefore_) ShowPanel(Panel::Account);  // the server took it
  const bool off = server.offline && server.state != ServerView::State::Connecting;
  if (off && !std::exchange(wasOff_, true)) off_ = false;
  if (off && !off_) panel_ = Panel::Parties, focusNext_ = DirectId();  // which says so
  off_ = off;
  if (online && std::exchange(wasOff_, false)) focusNext_ = guest ? SignInId() : QuickMatchId();
  if (focusNext_ != ui::kNoWidget) ui.SetFocus(focusNext_);
  focusNext_ = ui::kNoWidget;
  // Accept from a controller, which no key came with, gets letters to choose from; keys and the mouse type into the box.
  if (ui.InteractionEnabled() && editing_ == ui::kNoWidget && !keyboard_.IsOpen() && (ui.AcceptedByNav(NameId()) || ui.AcceptedByNav(RoomNameId())) && ui.RawInput().keyPressed == platform::Key::Unknown) {
    keyboardRoom_ = ui.AcceptedByNav(RoomNameId());
    keyboard_.Open(keyboardRoom_ ? roomName_ : name_);
    ui.AddCue(ui::Cue::Accept);
    keyboardNew_ = true;  // from the next frame, so that this press doesn't type
  }
  const bool lettered = keyboard_.IsOpen(), typing = editing_ != ui::kNoWidget || lettered;
  // Everything behind an open drop-down is inert.
  const bool enabled = ui.InteractionEnabled();
  if (panel_ != Panel::Parties || !online || guest) filter_ = Filter::None;
  const bool filtering = filter_ != Filter::None;
  if (filtering || lettered) ui.SetInteractionEnabled(false);

  const float left = std::min(440.0f, (f.W - 2 * kMargin) * 0.32f);
  const float backY = f.H - kBottom - kButton;
  f.x = kMargin + left + kColumnGap;
  f.width = f.W - kMargin - f.x;
  f.bottom = backY - 28.0f;

  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, 92 * s)), theme_.textPrimary, "ONLINE PLAY");
  canvas.FillRect(f.R(kMargin, 140, 160, 6), theme_.accent, theme_.Round(3 * s));
  DrawStatus(f, server);

  // --- What there is to do, on the left ---
  struct Choice {
    ui::WidgetId id;
    const char* name;
    const char* about;
    bool open;    // its panel is on the right
    bool locked;  // until the player signs in
  };
  const Choice choices[] = {{QuickMatchId(), "Quick Match", server.offline ? "Not right now" : guest ? "Sign in first" : server.hasParties || !online ? "Into the first party with room" : "Not open yet", false, guest || server.offline},
                            {CreateId(), "Create Party", server.offline ? "Not right now" : guest ? "Sign in first" : server.hasParties || !online ? "Your event, your rules" : "Not open yet", panel_ == Panel::Create, guest || server.offline},
                            {CodeId(), "Join by Code", server.offline ? "Not right now" : guest && !server.guests ? "Sign in first" : "A friend's party", panel_ == Panel::Code, (guest && !server.guests) || server.offline},
                            {DiscordId(), "SSX Universe Discord", "Find others to play with", false, false}};
  constexpr int kChoices = static_cast<int>(std::size(choices));
  const float choiceH = std::min(124.0f, (f.bottom - kPageTop - (kChoices - 1) * kGap) / kChoices);
  for (int i = 0; i < kChoices; ++i) {
    const Choice& c = choices[i];
    const float y = kPageTop + static_cast<float>(i) * (choiceH + kGap);
    const Rect rect = f.R(kMargin, y, left, choiceH);
    const ui::Interaction ia = ui.Interact(c.id, rect);
    const float hot = ui.Animate(c.id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    canvas.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + (c.open ? 0.07f : 0.0f) + 0.09f * hot), hot), theme_.Round(14 * s));
    canvas.FillRect(f.R(kMargin, y + 22, 6, choiceH - 44), theme_.accent.MulAlpha(c.open ? 1.0f : hot), theme_.Round(3 * s));
    if (ia.focused && ui.UsingNav()) canvas.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(14 * s));
    f.Say(theme_.fontBold, 42, kMargin + 30, y + choiceH * 0.36f, left - 50, theme_.OnRow(c.locked ? theme_.textDim : theme_.textPrimary, hot), c.name);
    f.Say(theme_.fontSemiBold, 24, kMargin + 30, y + choiceH * 0.72f, left - 50, theme_.OnRow(theme_.textDim, hot), c.about);
    if (ia.clicked) {
      if (c.id == DiscordId()) result.action = ServerAction::OpenDiscord;  // also while they sign in, or the server is off
      else if (signingIn) focusNext_ = OpenSignInId();  // that first
      else if (c.locked) panel_ = Panel::Parties, focusNext_ = naming ? NameId() : banned || server.offline ? DirectId() : SignInId();
      else if (c.id == QuickMatchId()) result.action = ServerAction::QuickMatch;
      else if (c.open) ShowPanel(Panel::Parties);
      else ShowPanel(c.id == CodeId() ? Panel::Code : Panel::Create);
    }
  }
  ui.LinkNav(QuickMatchId(), ui::NavDirection::Down, CreateId());
  ui.LinkNav(CreateId(), ui::NavDirection::Up, QuickMatchId());
  ui.LinkNav(CreateId(), ui::NavDirection::Down, CodeId());
  ui.LinkNav(CodeId(), ui::NavDirection::Up, CreateId());
  ui.LinkNav(CodeId(), ui::NavDirection::Down, DiscordId());
  ui.LinkNav(DiscordId(), ui::NavDirection::Up, CodeId());
  ui.LinkNav(DiscordId(), ui::NavDirection::Down, BackId());

  // --- The panel, on the right ---
  ui::WidgetId into = ui::kNoWidget;  // where Right leads from the left side, and Up from Back
  if (signingIn) {
    DrawSigningIn(f, server.account, result);
    into = OpenSignInId();
  } else if (banned && panel_ != Panel::Code) {
    DrawBanned(f, server.account, result);
    into = DirectId();
  } else if (naming && panel_ != Panel::Code) {
    DrawName(f, server.account, result);
    into = NameId();
  } else switch (panel_) {
    case Panel::Parties:
      if (guest) DrawSignIn(f, server.account, server.guests, result);
      else DrawParties(f, server, content, result);
      into = !online || (!guest && !server.hasParties) ? DirectId() : guest ? SignInId() : EventFilterId();
      break;
    case Panel::Code:
      DrawCode(f, result);
      into = LetterId(0);
      break;
    case Panel::Create:
      DrawCreate(f, server.account, content, result);
      into = ListedId();
      break;
    case Panel::Account:
      DrawAccount(f, server.account, content, result);
      into = AccountTabId(accountTab_);
      break;
    case Panel::Name:
      DrawName(f, server.account, result);
      into = NameId();
      break;
  }
  for (const Choice& c : choices) ui.LinkNav(c.id, ui::NavDirection::Right, into);

  // --- Who plays, bottom left ---
  if (online) {
    const Rect plate = f.R(kMargin, backY, left, kButton);
    DrawPlate(f, server.account, server.guests ? guestName : "Not signed in", server.guests, plate);
    if (ui.Interact(AccountId(), plate).clicked) {
      if (signingIn) focusNext_ = OpenSignInId();
      else if (guest) panel_ = Panel::Parties, focusNext_ = naming ? NameId() : banned ? DirectId() : SignInId();
      else ShowPanel(panel_ == Panel::Account || panel_ == Panel::Name ? Panel::Parties : Panel::Account);
    }
    ui.LinkNav(DiscordId(), ui::NavDirection::Down, AccountId());
    ui.LinkNav(AccountId(), ui::NavDirection::Up, DiscordId());
    ui.LinkNav(AccountId(), ui::NavDirection::Right, BackId());
  }

  // --- Back ---
  if (ui::Button(ui, canvas, theme_, BackId(), f.R(f.W - kMargin - kBackWidth, backY, kBackWidth, kButton), "Back", false) ||
      (ui.Input().navCancel && !typing && !filtering)) {
    if (signingIn) result.action = ServerAction::CancelSignIn;
    else if (panel_ == Panel::Name && !plainGuest) ShowPanel(Panel::Account);
    else if (panel_ != Panel::Parties) ShowPanel(Panel::Parties);  // out of the panel first
    else result.action = ServerAction::Back;
  }
  ui.LinkNav(BackId(), ui::NavDirection::Left, online ? AccountId() : DiscordId());
  ui.SetInteractionEnabled(enabled);
  if (filtering) DrawFilterList(f, content);

  if (lettered && enabled) {
    if (keyboardNew_) {
      keyboardNew_ = false;
    } else if (keyboardRoom_) {
      if (!keyboard_.Update(ui, canvas, theme_, "Room name", roomName_, kRoomNameMaxChars)) roomName_ = SanitizeRoomName(roomName_), focusNext_ = RoomNameId();
    } else if (!keyboard_.Update(ui, canvas, theme_, "Your name", name_, kUsernameMaxChars)) {
      name_ = SanitizeUsername(name_), focusNext_ = NameOkId();
    }
  }

  // What was changed on the profile, also if it was left at once.
  if (profile_ && result.action == ServerAction::None && ((profile_->waits += ui.DeltaTime()) > 0.8f || panel_ != Panel::Account)) {
    result.action = ServerAction::SetProfile;
    result.rider = profile_->rider, result.board = profile_->board, result.shown = profile_->shown;
    profile_.reset();
  }
  const bool box = panel_ == Panel::Code || panel_ == Panel::Name || panel_ == Panel::Create || naming;  // whether there is one to type into
  if ((typing || keyboard_.IsOpen()) && (result.action != ServerAction::None || !box)) StopTyping(ui);
  return result;
}

void ServerScreen::DrawStatus(const Frame& f, const ServerView& server) {
  Color light = theme_.textDim;
  std::string name, more;
  switch (server.state) {
    case ServerView::State::NotOpen: name = "Official server: not open yet"; break;
    case ServerView::State::Ready: name = "Official server: not signed in"; break;
    case ServerView::State::Connecting: name = "Official server: connecting"; break;
    case ServerView::State::Unreachable:
      name = "Official server: can't be reached";
      light = Color(0.90f, 0.32f, 0.28f, 1.0f);
      break;
    case ServerView::State::Online:
      name = "Official server: online";
      if (server.hasParties) more = std::format("{} playing", server.playersOnline);
      light = Color(0.30f, 0.80f, 0.42f, 1.0f);
      break;
  }
  if (server.wrongVersion) {
    name = "Official server: incorrect version", light = Color(0.90f, 0.32f, 0.28f, 1.0f);
    more = server.wants.empty() ? "It needs another version" : "It needs version " + server.wants;
  }
  if (server.offline && server.state != ServerView::State::Connecting) name = "Official server: offline", more.clear(), light = Color(0.90f, 0.32f, 0.28f, 1.0f);
  if (server.preview) more += std::string(more.empty() ? "" : kDot) + "a preview, made up";
  const float right = f.W - kMargin, room = f.width * 0.8f, s = f.s;
  const float w = std::min(room, f.canvas.MeasureText(theme_.fontSemiBold, 30 * s, name) / s);
  const float y = more.empty() ? 92.0f : 76.0f;
  f.Say(theme_.fontSemiBold, 30, right, y, room, theme_.textPrimary, name, Frame::Side::Right);
  f.canvas.FillRect(f.R(right - w - 34, y - 8, 16, 16), light, 8 * s);
  if (!more.empty()) f.Say(theme_.fontSemiBold, 24, right, 114, room, theme_.textDim, more, Frame::Side::Right);
}

bool ServerScreen::DrawFilters(const Frame& f, const LobbyContent& content, ui::WidgetId below) {
  const float s = f.s;
  if (!gameId_.empty() && !FindGame(content, gameId_)) gameId_.clear();  // it was uninstalled
  const auto plays = std::count_if(content.games.begin(), content.games.end(), [](const LobbyGame& g) { return !g.listedOnly; });
  struct Head {
    ui::WidgetId id;
    Filter opens;
    std::string label, value;
    float width;
  };
  constexpr float kRefresh = 170.0f;
  std::vector<Head> heads = {{EventFilterId(), Filter::Event, "Event", event_ == 0 ? "All" : EventTypeName(static_cast<EventType>(event_ - 1)), 0.0f}};
  if (plays > 1) heads.push_back({GameFilterId(), Filter::Game, "Game", gameId_.empty() ? "All" : FindGame(content, gameId_)->name, 0.0f});
  const float gap = 10.0f, room = f.width - kRefresh - gap * static_cast<float>(heads.size());
  for (Head& h : heads) h.width = std::min(340.0f, room / static_cast<float>(heads.size()));
  heads.push_back({RefreshId(), Filter::None, "", "Refresh", kRefresh});

  bool refresh = false;
  float x = f.x;
  for (size_t i = 0; i < heads.size(); ++i) {
    const Head& h = heads[i];
    const bool drops = h.opens != Filter::None;
    if (!drops) x = f.x + f.width - h.width;  // at the end of the row
    if (drops) {
      if (filter_ == h.opens) filterX_ = x, filterWidth_ = h.width;
      if (detail::DropDownButton(f, theme_, h.id, Rect(x, kPageTop, h.width, kTabHeight), h.label, h.value, filter_ == h.opens)) {
        filter_ = h.opens;
        filterX_ = x, filterWidth_ = h.width;
        int chosen = event_;
        if (h.opens == Filter::Game) {
          chosen = 0;
          int entry = 0;
          for (const LobbyGame& g : content.games) {
            if (!g.listedOnly && (++entry, g.id == gameId_)) chosen = entry;
          }
        }
        focusNext_ = FilterEntryId(chosen);
      }
    } else {
      const Rect r = f.R(x, kPageTop, h.width, kTabHeight);
      const ui::Interaction ia = f.ui.Interact(h.id, r);
      refresh = refresh || ia.clicked;
      const float hot = f.ui.Animate(h.id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
      f.canvas.FillRect(r, theme_.RowFill(theme_.Ink(0.07f + 0.08f * hot), hot), theme_.Round(10 * s));
      if (ia.focused && f.ui.UsingNav()) f.canvas.StrokeRect(r, theme_.accent, 2 * s, theme_.Round(10 * s));
      f.Say(theme_.fontSemiBold, 28, x + h.width * 0.5f, kPageTop + kTabHeight * 0.5f - 1, h.width - 16, theme_.OnRow(theme_.textPrimary, hot), h.value, Frame::Side::Centre);
    }
    f.ui.LinkNav(h.id, ui::NavDirection::Left, i > 0 ? heads[i - 1].id : QuickMatchId());
    if (i + 1 < heads.size()) f.ui.LinkNav(h.id, ui::NavDirection::Right, heads[i + 1].id);
    f.ui.LinkNav(h.id, ui::NavDirection::Down, below);
    x += h.width + gap;
  }
  return refresh;
}

void ServerScreen::DrawFilterList(const Frame& f, const LobbyContent& content) {
  const bool events = filter_ == Filter::Event;
  std::vector<std::string> names = {"All"}, ids = {""};
  for (int i = 0; events && i <= static_cast<int>(EventType::Freeride); ++i) names.push_back(EventTypeName(static_cast<EventType>(i)));
  for (const LobbyGame& g : content.games) {
    if (!events && !g.listedOnly) names.push_back(g.name), ids.push_back(g.id);
  }
  const int chosen = events ? event_ : static_cast<int>(std::find(ids.begin(), ids.end(), gameId_) - ids.begin());
  const detail::DropDownPick pick = detail::DropDownList(f, theme_, Rect(filterX_, kPageTop, filterWidth_, kTabHeight), names, chosen, &FilterEntryId);
  if (pick.entry >= 0) {
    if (events) event_ = pick.entry;
    else gameId_ = ids[static_cast<size_t>(pick.entry)];
    scroll_ = 0;
  }
  if (!pick.close) return;
  focusNext_ = events ? EventFilterId() : GameFilterId();
  filter_ = Filter::None;
}

void ServerScreen::DrawParties(const Frame& f, const ServerView& server, const LobbyContent& content, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  using Side = Frame::Side;
  using State = ServerView::State;

  if (server.state != State::Online || !server.hasParties || server.offline) {
    // Nothing to list: why, and the other way to play together.
    c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
    const float centre = f.x + f.width * 0.5f, y = (kPageTop + f.bottom) * 0.5f, room = f.width - 2 * kPad;
    const bool waiting = server.state == State::Connecting, off = server.offline && !waiting, down = off || server.state == State::Unreachable, up = server.state == State::Online;
    f.Say(theme_.fontBold, 48, centre, y - 100, room, theme_.textPrimary,
          waiting ? "Connecting to the official server" : off ? "The official server is offline" : down && server.wrongVersion ? "Incorrect version" : down ? "The official server can't be reached" : up ? "No parties on the server yet" : "The official server isn't open yet", Side::Centre);
    f.Say(theme_.fontSemiBold, 28, centre, y - 40, room, theme_.textDim,
          waiting ? "This can take a few seconds." : off ? "Try again later." : down && server.wrongVersion ? "The server needs " + (server.wants.empty() ? std::string("another version") : "version " + server.wants) + " of SSX Universe." : down ? "Check your connection, or try again later." : up ? "It only has accounts so far. Open parties will be listed here." : "Once it is, everybody's open parties are listed here.", Side::Centre);
    f.Say(theme_.fontSemiBold, 28, centre, y - 4, room, theme_.textDim, "With Direct Connect you can play together by address.", Side::Centre);
    const float w = std::min(340.0f, (room - kGap) * 0.5f);
    const float x = down ? centre - w - kGap * 0.5f : centre - w * 0.5f;
    if (ui::Button(ui, c, theme_, DirectId(), f.R(x, y + 50, w, kButton), "Direct Connect", true)) result.action = ServerAction::DirectConnect;
    if (down && ui::Button(ui, c, theme_, RefreshId(), f.R(x + w + kGap, y + 50, w, kButton), "Try Again", false)) result.action = ServerAction::Refresh;
    ui.LinkNav(DirectId(), ui::NavDirection::Left, QuickMatchId());
    ui.LinkNav(DirectId(), ui::NavDirection::Down, BackId());
    ui.LinkNav(BackId(), ui::NavDirection::Up, DirectId());
    return;
  }

  std::vector<const ListedRoom*> parties;
  for (const ListedRoom& p : server.parties) {
    if ((event_ == 0 || static_cast<int>(p.type) == event_ - 1) && (gameId_.empty() || p.gameId == gameId_)) parties.push_back(&p);
  }
  const int count = static_cast<int>(parties.size());
  const float top = kPageTop + kTabHeight + 20.0f, height = f.bottom - top;
  const int visible = std::max(1, static_cast<int>((height + kPartyGap) / (kPartyHeight + kPartyGap)));
  const float rowH = (height + kPartyGap) / static_cast<float>(visible) - kPartyGap;
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(f.x, top, f.width, height).Contains(in.mousePos)) scroll_ -= static_cast<int>(std::lround(in.wheel));
  if (ui.FocusedId() != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() == PartyId(i)) scroll_ = std::clamp(scroll_, i - visible + 1, i);
    }
  }
  lastFocus_ = ui.FocusedId();
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));

  if (DrawFilters(f, content, count > 0 ? PartyId(scroll_) : BackId())) result.action = ServerAction::Refresh;
  ui.LinkNav(BackId(), ui::NavDirection::Up, count > 0 ? PartyId(std::min(scroll_ + visible, count) - 1) : EventFilterId());
  if (count == 0) {
    f.Say(theme_.fontBold, 40, f.x + f.width * 0.5f, top + height * 0.42f, f.width - 2 * kPad, theme_.textPrimary, "No open parties right now", Side::Centre);
    f.Say(theme_.fontSemiBold, 28, f.x + f.width * 0.5f, top + height * 0.42f + 54, f.width - 2 * kPad, theme_.textDim, "Create one, and others can join you.", Side::Centre);
    return;
  }

  const bool scrolls = count > visible;
  const float width = f.width - (scrolls ? 20.0f : 0.0f);
  c.PushClip(f.R(f.x - 4, top - 4, f.width + 8, height + 8));
  // One more either side of the view, for the focus to step onto.
  for (int i = std::max(0, scroll_ - 1); i <= std::min(count - 1, scroll_ + visible); ++i) {
    const ListedRoom& p = *parties[static_cast<size_t>(i)];
    const float y = top + static_cast<float>(i - scroll_) * (rowH + kPartyGap);
    const ui::WidgetId id = PartyId(i);
    if (detail::RoomRow(f, theme_, id, f.R(f.x, y, width, rowH), i >= scroll_ && i < scroll_ + visible, p, content)) result.action = ServerAction::JoinParty, result.partyId = p.id;
    ui.LinkNav(id, ui::NavDirection::Up, i == 0 ? EventFilterId() : PartyId(i - 1));
    ui.LinkNav(id, ui::NavDirection::Down, i + 1 < count ? PartyId(i + 1) : BackId());
    ui.LinkNav(id, ui::NavDirection::Left, QuickMatchId());
  }
  c.PopClip();
  if (scrolls) ui::ScrollBar(ui, c, theme_, ui::HashId("server_scroll"), f.R(f.x + f.width - 8, top, 8, height), scroll_, visible, count);
}

void ServerScreen::DrawCode(const Frame& f, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, height = f.bottom - kPageTop;
  c.FillRect(f.R(f.x, kPageTop, f.width, height), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float x = f.x + kPad, room = f.width - 2 * kPad;
  f.Say(theme_.fontBold, 42, x, kPageTop + 42, room, theme_.textPrimary, "Join by code");
  f.Say(theme_.fontSemiBold, 26, x, kPageTop + 86, room, theme_.textDim, "The party's lobby shows its code. Give it to friends, or put in theirs.");

  // The letters, for controllers; a keyboard can type into the field.
  const float top = kPageTop + 118, unit = std::min(1.0f, (f.bottom - kPad - top) / (3 * kGap + kButton * 2 + kLetterRows * (64.0f + 8.0f)));
  const float line = kButton * unit, gap = kGap * unit;
  const ui::WidgetId field = ui::HashId("server_code_field"), erase = ui::HashId("server_code_erase"), clear = ui::HashId("server_code_clear");
  const float side = std::min(200.0f, room * 0.2f);
  const bool was = editing_ != ui::kNoWidget;
  ui::TextField(ui, c, theme_, field, f.R(x, top, room - 2 * (side + kGap), line), code_, "Code", kCodeLength, editing_);
  if (was) code_ = SanitizeCode(code_);
  if (ui::Button(ui, c, theme_, erase, f.R(x + room - 2 * side - kGap, top, side, line), "Delete", false) && !code_.empty()) code_.pop_back();
  if (ui::Button(ui, c, theme_, clear, f.R(x + room - side, top, side, line), "Clear", false)) code_.clear();

  const float lettersY = top + line + 1.5f * gap, keyGap = 8.0f * unit, keyH = 64.0f * unit;
  const float keyW = (room - (kLetterColumns - 1) * keyGap) / kLetterColumns;
  for (int i = 0; i < static_cast<int>(kCodeLetters.size()); ++i) {
    const int column = i % kLetterColumns, row = i / kLetterColumns;
    const Rect rect = f.R(x + static_cast<float>(column) * (keyW + keyGap), lettersY + static_cast<float>(row) * (keyH + keyGap), keyW, keyH);
    if (ui::Button(ui, c, theme_, LetterId(i), rect, kCodeLetters.substr(static_cast<size_t>(i), 1), false) && code_.size() < kCodeLength) {
      code_ += kCodeLetters[static_cast<size_t>(i)];
      if (code_.size() == kCodeLength) focusNext_ = JoinCodeId();
    }
    if (column == 0) ui.LinkNav(LetterId(i), ui::NavDirection::Left, CodeId());
    if (row == 0) ui.LinkNav(LetterId(i), ui::NavDirection::Up, column < kLetterColumns / 2 ? field : erase);
    if (row == kLetterRows - 1) ui.LinkNav(LetterId(i), ui::NavDirection::Down, JoinCodeId());
  }
  const float joinY = lettersY + kLetterRows * (keyH + keyGap) - keyGap + 1.5f * gap;
  if (ui::Button(ui, c, theme_, JoinCodeId(), f.R(x, joinY, std::min(340.0f, room), line), "Join", true)) {
    if (code_.size() == kCodeLength) result.action = ServerAction::JoinCode, result.code = code_;
    else focusNext_ = LetterId(0);  // not all of it yet
  }
  ui.LinkNav(field, ui::NavDirection::Left, CodeId());
  ui.LinkNav(field, ui::NavDirection::Down, LetterId(0));
  ui.LinkNav(erase, ui::NavDirection::Down, LetterId(kLetterColumns - 2));
  ui.LinkNav(clear, ui::NavDirection::Down, LetterId(kLetterColumns - 1));
  ui.LinkNav(JoinCodeId(), ui::NavDirection::Up, LetterId((kLetterRows - 1) * kLetterColumns));
  ui.LinkNav(JoinCodeId(), ui::NavDirection::Left, CodeId());
  ui.LinkNav(JoinCodeId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, JoinCodeId());
}

void ServerScreen::DrawCreate(const Frame& f, const ServerAccount& account, const LobbyContent& content, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float x = f.x + kPad, room = f.width - 2 * kPad;
  f.Say(theme_.fontBold, 42, x, kPageTop + 42, room, theme_.textPrimary, "Create a party");
  f.Say(theme_.fontSemiBold, 26, x, kPageTop + 86, room, theme_.textDim, "It goes on without you. You can pick the next map, and start and end events.");
  float y = kPageTop + 124;
  const std::string usual = account.name + "'s room";
  const float box = std::round(room * 0.62f);
  ui::InfoRow(ui, c, theme_, f.R(x, y, room, kButton), "Room name", "");
  const bool was = editing_ != ui::kNoWidget;
  ui::TextField(ui, c, theme_, RoomNameId(), f.R(x + room - box, y, box, kButton), roomName_, usual, kRoomNameMaxChars, editing_);
  if (was && editing_ == ui::kNoWidget) roomName_ = SanitizeRoomName(roomName_);
  y += kButton + kGap;
  ui::OptionRow(ui, c, theme_, ListedId(), f.R(x, y, room, kButton), "Who can join", listed_, {"Anybody", "With the code"});
  y += kButton + kGap;
  ui::SliderRow(ui, c, theme_, MostId(), f.R(x, y, room, kButton), "Most players", most_, kFewestPlayers, account.powers.control ? kMostAdminPlayers : kMostPlayers, 1, "");
  y += kButton + kGap;
  std::vector<std::string> games;
  for (const LobbyGame& g : content.games) games.push_back(g.name);
  const bool may = !games.empty();
  const ui::WidgetId game = ui::HashId("server_room_game"), next = ui::HashId("server_room_next");
  std::vector<ui::WidgetId> rows{RoomNameId(), ListedId(), MostId()};
  if (may) {
    roomGame_ = std::clamp(roomGame_, 0, static_cast<int>(games.size()) - 1);
    ui::OptionRow(ui, c, theme_, game, f.R(x, y, room, kButton), "Begins with", roomGame_, games);
    rows.push_back(game), y += kButton + kGap;
    ui::OptionRow(ui, c, theme_, next, f.R(x, y, room, kButton), "Next game and map", roomNext_, {"Vote", "Vote random", "You pick"});
    rows.push_back(next), y += kButton + kGap;
  }
  rows.push_back(MakeId());
  y += kGap;
  if (ui::Button(ui, c, theme_, MakeId(), f.R(x, y, std::min(340.0f, room), kButton), "Create", true)) {
    result.room = may;
    if (result.room) result.gameId = content.games[static_cast<size_t>(roomGame_)].id, result.next = roomNext_ == 0 ? NextEvent::Vote : roomNext_ == 1 ? NextEvent::VoteRandom : NextEvent::Host;
    result.action = ServerAction::CreateParty;
    result.listed = listed_ == 0;
    result.most = most_;
    result.name = roomName_ = SanitizeRoomName(roomName_);
  }
  for (size_t i = 1; i < rows.size(); ++i) ui.LinkNav(rows[i - 1], ui::NavDirection::Down, rows[i]), ui.LinkNav(rows[i], ui::NavDirection::Up, rows[i - 1]);
  ui.LinkNav(MakeId(), ui::NavDirection::Left, CreateId());
  ui.LinkNav(MakeId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, MakeId());
}

// Their initial on a disc.
void ServerScreen::DrawFace(const Frame& f, const std::string& name, float x, float y, float size) {
  f.canvas.FillRect(f.R(x, y, size, size), theme_.accent, size * 0.5f * f.s);
  // Whole, also when it takes more than a byte.
  size_t length = name.empty() ? 0 : 1;
  while (length > 0 && length < name.size() && (static_cast<unsigned char>(name[length]) & 0xC0) == 0x80) ++length;
  f.Say(theme_.fontBold, size * 0.62f, x + size * 0.5f, y + size * 0.5f, size, theme_.accentText, length == 0 ? "?" : name.substr(0, length), Frame::Side::Centre);
}

void ServerScreen::DrawPlate(const Frame& f, const ServerAccount& account, const std::string& guestName, bool guests, const Rect& rect) {
  const float s = f.s;
  const bool in = account.state == ServerAccount::State::SignedIn, open = panel_ == Panel::Account;
  const bool focused = f.ui.FocusedId() == AccountId();
  const float hot = f.ui.Animate(AccountId() ^ 0x51ED270Bu, focused ? 1.0f : 0.0f);
  f.canvas.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + (open ? 0.07f : 0.0f) + 0.09f * hot), hot), theme_.Round(14 * s));
  if (focused && f.ui.UsingNav()) f.canvas.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(14 * s));
  const float x = rect.x / s, y = rect.y / s, w = rect.w / s, h = rect.h / s;
  const std::string name = in ? account.name : guestName.empty() ? std::string("Guest") : guestName;
  DrawFace(f, name, x + 14, y + 14, h - 28);
  f.Say(theme_.fontSemiBold, 30, x + h, y + h * 0.34f, w - h - 18, theme_.OnRow(theme_.textPrimary, hot), name);
  f.Say(theme_.fontSemiBold, 22, x + h, y + h * 0.70f, w - h - 18, theme_.OnRow(theme_.textDim, hot), in ? (account.tag.empty() ? std::string("Profile and account") : account.tag + kDot + "Profile and account") : account.state == ServerAccount::State::NeedsName ? "No name on the server yet" : account.state == ServerAccount::State::Banned ? "Banned from the server" : guests ? "Playing as a guest" : "For invited testers");
}

void ServerScreen::DrawSignIn(const Frame& f, const ServerAccount& account, bool guests, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  using Side = Frame::Side;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float centre = f.x + f.width * 0.5f, y = (kPageTop + f.bottom) * 0.5f, room = f.width - 2 * kPad;
  f.Say(theme_.fontBold, 48, centre, y - 150, room, theme_.textPrimary, "Sign in to play with everybody", Side::Centre);
  if (!account.problem.empty()) f.Say(theme_.fontSemiBold, 28, centre, y - 212, room, theme_.accent, account.problem, Side::Centre);
  f.Say(theme_.fontSemiBold, 28, centre, y - 92, room, theme_.textDim, "For quick matches, open parties, parties of your own and the online leaderboards.", Side::Centre);

  // In Discord's own colour, so that it is clear where it leads.
  const float w = std::min(460.0f, room), h = 84.0f;
  const Rect r = f.R(centre - w * 0.5f, y - 48, w, h);
  const ui::Interaction ia = ui.Interact(SignInId(), r);
  const float hot = ui.Animate(SignInId() ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
  c.FillRect(r, Color::Lerp(Color(0.345f, 0.396f, 0.949f), Color(0.45f, 0.50f, 1.0f), hot), theme_.Round(14 * s));
  if (ia.focused && ui.UsingNav()) c.StrokeRect(f.R(centre - w * 0.5f - 5, y - 53, w + 10, h + 10), theme_.textPrimary, 2.5f * s, theme_.Round(18 * s));
  f.Say(theme_.fontBold, 36, centre, y - 48 + h * 0.5f, w - 40, Color(1, 1, 1), "Sign in with Discord", Side::Centre);
  if (ia.clicked) result.action = ServerAction::SignIn;

  f.Say(theme_.fontSemiBold, 26, centre, y + 78, room, theme_.textDim, "It opens Discord in your browser. We get your name and Discord ID, nothing else.", Side::Centre);
  f.Say(theme_.fontSemiBold, 26, centre, y + 134, room, theme_.textPrimary, guests ? "No Discord? Join a friend's party as a guest with Join by Code." : "Only for invited testers. There are no guests here.", Side::Centre);
  ui.LinkNav(SignInId(), ui::NavDirection::Left, QuickMatchId());
  ui.LinkNav(SignInId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, SignInId());
}

void ServerScreen::DrawSigningIn(const Frame& f, const ServerAccount& account, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  using Side = Frame::Side;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float centre = f.x + f.width * 0.5f, y = (kPageTop + f.bottom) * 0.5f, room = f.width - 2 * kPad;
  const bool asking = account.link.empty() && !account.busy;
  f.Say(theme_.fontBold, 48, centre, y - 130, room, theme_.textPrimary, account.busy ? "Signing you in" : asking ? "Opening Discord" : "Finish on Discord", Side::Centre);
  f.Say(theme_.fontSemiBold, 28, centre, y - 70, room, theme_.textDim, account.busy || asking ? "This can take a few seconds." : "Its page is open in your browser. Approve it there, and this goes on by itself.", Side::Centre);
  // The browser may not have opened by itself, or been closed; on a phone or tablet this is the way there.
  const float cancelW = std::min(240.0f, (room - kGap) * 0.4f), openW = std::min(460.0f, room - kGap - cancelW);
  const float left = centre - (openW + kGap + cancelW) * 0.5f, buttonY = y - 10;
  if (ui::Button(ui, c, theme_, OpenSignInId(), f.R(left, buttonY, openW, kButton), "Open the Page Again", true)) result.action = ServerAction::OpenSignIn;
  if (ui::Button(ui, c, theme_, CancelSignInId(), f.R(left + openW + kGap, buttonY, cancelW, kButton), "Cancel", false)) result.action = ServerAction::CancelSignIn;
  ui.LinkNav(OpenSignInId(), ui::NavDirection::Left, QuickMatchId());
  ui.LinkNav(OpenSignInId(), ui::NavDirection::Right, CancelSignInId());
  ui.LinkNav(OpenSignInId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(CancelSignInId(), ui::NavDirection::Left, OpenSignInId());
  ui.LinkNav(CancelSignInId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, OpenSignInId());
}

void ServerScreen::DrawBanned(const Frame& f, const ServerAccount& account, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  using Side = Frame::Side;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float centre = f.x + f.width * 0.5f, y = (kPageTop + f.bottom) * 0.5f, room = f.width - 2 * kPad;
  f.Say(theme_.fontBold, 48, centre, y - 150, room, theme_.textPrimary, account.banUntil.empty() ? "This account is banned" : "This account is banned until " + account.banUntil, Side::Centre);
  if (!account.banReason.empty()) f.Say(theme_.fontSemiBold, 28, centre, y - 92, room, theme_.textPrimary, "Why: " + account.banReason, Side::Centre);
  f.Say(theme_.fontSemiBold, 28, centre, y - 46, room, theme_.textDim, "It can't use the official server. With Direct Connect you can still play together by address.", Side::Centre);
  const float w = std::min(340.0f, (room - kGap) * 0.5f), x = centre - w - kGap * 0.5f;
  if (ui::Button(ui, c, theme_, DirectId(), f.R(x, y + 10, w, kButton), "Direct Connect", true)) result.action = ServerAction::DirectConnect;
  if (ui::Button(ui, c, theme_, SignOutId(), f.R(x + w + kGap, y + 10, w, kButton), "Sign Out", false)) result.action = ServerAction::SignOut;
  ui.LinkNav(DirectId(), ui::NavDirection::Left, QuickMatchId());
  ui.LinkNav(DirectId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, DirectId());
}

void ServerScreen::DrawName(const Frame& f, const ServerAccount& account, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  using Side = Frame::Side;
  const bool first = account.state == ServerAccount::State::NeedsName, guest = account.state == ServerAccount::State::Guest;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float centre = f.x + f.width * 0.5f, y = (kPageTop + f.bottom) * 0.5f, room = f.width - 2 * kPad;
  f.Say(theme_.fontBold, 48, centre, y - 200, room, theme_.textPrimary, guest ? "Set a username" : first ? "Choose your name" : "Change your name", Side::Centre);
  f.Say(theme_.fontSemiBold, 28, centre, y - 142, room, theme_.textDim, guest ? "Other players see it when you play together. Direct Connect has a box to change it." : "Everybody sees it, and it is yours alone. It can be changed once in 30 days.", Side::Centre);
  const float w = std::min(640.0f, room), x = centre - w * 0.5f, otherW = (w - kGap) * 0.4f;
  ui::TextField(ui, c, theme_, NameId(), f.R(x, y - 96, w, kButton), name_, "Your name", kUsernameMaxChars, editing_);
  const bool problem = !account.problem.empty() && !guest;
  f.Say(theme_.fontSemiBold, 26, centre, y + 10, room, problem ? theme_.textPrimary : theme_.textDim, account.busy ? "Asking the server" : problem ? account.problem : guest ? "Up to 16 letters or digits, also with spaces and - _ . in it" : "3 to 16 letters or digits, also with spaces and - _ . in it", Side::Centre);
  if (ui::Button(ui, c, theme_, NameOkId(), f.R(x, y + 48, w - kGap - otherW, kButton), guest ? "Use This Name" : first ? "Take This Name" : "Change", true) && !account.busy) {
    const std::string name = SanitizeUsername(name_);
    if (name.empty()) focusNext_ = NameId();
    else if (guest) result.action = ServerAction::SetGuestName, result.name = name, ShowPanel(Panel::Parties), focusNext_ = CodeId();
    else if (name == account.name) ShowPanel(Panel::Account);  // nothing to change
    else result.action = ServerAction::SetName, result.name = name;
  }
  const ui::WidgetId other = ui::HashId("server_name_other");
  if (ui::Button(ui, c, theme_, other, f.R(x + w - otherW, y + 48, otherW, kButton), first ? "Sign Out" : "Cancel", false)) {
    if (first) result.action = ServerAction::SignOut;
    else if (guest) ShowPanel(Panel::Parties), focusNext_ = CodeId();
    else ShowPanel(Panel::Account);
  }
  ui.LinkNav(NameId(), ui::NavDirection::Left, QuickMatchId());
  ui.LinkNav(NameId(), ui::NavDirection::Down, NameOkId());
  ui.LinkNav(NameOkId(), ui::NavDirection::Up, NameId());
  ui.LinkNav(NameOkId(), ui::NavDirection::Left, CodeId());
  ui.LinkNav(NameOkId(), ui::NavDirection::Right, other);
  ui.LinkNav(NameOkId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(other, ui::NavDirection::Up, NameId());
  ui.LinkNav(other, ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, NameOkId());
}

void ServerScreen::DrawAccount(const Frame& f, const ServerAccount& account, const LobbyContent& content, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float x = f.x + kPad, room = f.width - 2 * kPad;
  constexpr float kFace = 76.0f;
  DrawFace(f, account.name, x, kPageTop + 20, kFace);
  f.Say(theme_.fontBold, 42, x + kFace + 22, kPageTop + 20 + 24, room - kFace - 22, theme_.textPrimary, account.name);
  const std::string since = "Signed in with Discord" + (account.since.empty() ? std::string() : kDot + std::string("here since ") + account.since);
  f.Say(theme_.fontSemiBold, 24, x + kFace + 22, kPageTop + 20 + 60, room - kFace - 22, account.problem.empty() ? theme_.textDim : theme_.textPrimary, account.busy ? "Asking the server" : account.problem.empty() ? since : account.problem);

  if (const int step = (ui.Input().navNextTab ? 1 : 0) - (ui.Input().navPrevTab ? 1 : 0); step != 0 && ui.InteractionEnabled()) {
    accountTab_ = (accountTab_ + step + kAccountTabs) % kAccountTabs;
    ui.SetFocus(AccountTabId(accountTab_));
    ui.AddCue(ui::Cue::Move);
  }
  constexpr const char* kTabs[kAccountTabs] = {"Profile", "My runs", "Account"};
  const float tabsY = kPageTop + 20 + kFace + 16, gap = 10.0f, tabW = (room - gap * (kAccountTabs - 1)) / kAccountTabs;
  const ui::WidgetId firsts[kAccountTabs] = {RiderId(), account.runs.empty() ? BackId() : RunId(runScroll_), RenameId()};
  for (int t = 0; t < kAccountTabs; ++t) {
    const ui::WidgetId id = AccountTabId(t);
    const Rect rect = f.R(x + static_cast<float>(t) * (tabW + gap), tabsY, tabW, kTabHeight);
    const ui::Interaction ia = ui.Interact(id, rect);
    if (ia.clicked || (ia.focused && ui.UsingNav())) accountTab_ = t;  // as they get the focus, too
    const bool open = accountTab_ == t;
    const float hot = ui.Animate(id ^ 0x3C3C3C3Cu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.Ink(0.04f + (open ? 0.08f : 0.0f) + 0.06f * hot), theme_.Round(10 * s));
    if (open) c.FillRect(Rect(rect.x + 12 * s, rect.y + rect.h - 6 * s, rect.w - 24 * s, 4 * s), theme_.accent, theme_.Round(2 * s));
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    f.Say(theme_.fontSemiBold, 26, rect.Center().x / s, rect.Center().y / s - 1, tabW - 16, open || hot > 0.5f ? theme_.textPrimary : theme_.textDim, kTabs[t], Frame::Side::Centre);
    ui.LinkNav(id, ui::NavDirection::Left, t > 0 ? AccountTabId(t - 1) : AccountId());
    if (t + 1 < kAccountTabs) ui.LinkNav(id, ui::NavDirection::Right, AccountTabId(t + 1));
    ui.LinkNav(id, ui::NavDirection::Down, firsts[t]);
  }
  ui.LinkNav(BackId(), ui::NavDirection::Up, AccountTabId(accountTab_));
  const float top = tabsY + kTabHeight + 16;
  if (accountTab_ == 0) DrawProfile(f, account, content, top);
  else if (accountTab_ == 1) DrawRuns(f, account, content, top);
  else DrawManage(f, account, top, result);
}

void ServerScreen::DrawProfile(const Frame& f, const ServerAccount& account, const LobbyContent& content, float top) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float x = f.x + kPad, room = f.width - 2 * kPad;
  ProfileChoice now = profile_ ? *profile_ : ProfileChoice{account.rider, account.board, account.shown, 0.0f};
  bool changed = false;
  // One of what all games have, or none.
  const auto choose = [&](ui::WidgetId id, float y, const char* label, const char* missing, std::string& chosen, const auto& each) {
    std::vector<std::string> ids{{}}, names{"None"};
    for (const LobbyGame& g : content.games) {
      each(g, [&](const std::string& contentId, const std::string& name) {
        if (contentId.empty() || std::find(ids.begin(), ids.end(), contentId) != ids.end()) return;
        ids.push_back(contentId);
        names.push_back(name + kDot + g.name);
      });
    }
    auto at = std::find(ids.begin(), ids.end(), chosen);
    if (at == ids.end()) ids.push_back(chosen), names.emplace_back(missing), at = ids.end() - 1;
    int index = static_cast<int>(at - ids.begin());
    if (ui::OptionRow(ui, c, theme_, id, f.R(x, y, room, kButton), label, index, names)) chosen = ids[static_cast<size_t>(index)], changed = true;
  };
  float y = top;
  choose(RiderId(), y, "My rider", "One you don't have", now.rider, [](const LobbyGame& g, const auto& add) {
    for (const LobbyCharacter& who : g.characters) {
      if (!who.extra) add(who.contentId, who.name);
    }
  });
  y += kButton + kGap;
  choose(BoardId(), y, "My board", "One you don't have", now.board, [](const LobbyGame& g, const auto& add) {
    for (const LobbyBoard& b : g.boards) add(b.contentId, b.name);
  });
  y += kButton + kGap;
  changed |= ui::ToggleRow(ui, c, theme_, ShownId(), f.R(x, y, room, kButton), "Show my online runs to others", now.shown);
  if (changed) now.waits = 0.0f, profile_ = now;
  y += kButton + 32;
  f.Say(theme_.fontSemiBold, 26, x, y, room, theme_.textDim, "Others see your name, these two, the month you joined and your runs. Never your Discord.");
  ui.LinkNav(RiderId(), ui::NavDirection::Up, AccountTabId(0));
  ui.LinkNav(RiderId(), ui::NavDirection::Down, BoardId());
  ui.LinkNav(BoardId(), ui::NavDirection::Up, RiderId());
  ui.LinkNav(BoardId(), ui::NavDirection::Down, ShownId());
  ui.LinkNav(ShownId(), ui::NavDirection::Up, BoardId());
  ui.LinkNav(ShownId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, ShownId());
}

void ServerScreen::DrawRuns(const Frame& f, const ServerAccount& account, const LobbyContent& content, float top) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s, x = f.x + kPad, height = f.bottom - kPad - top;
  const int count = static_cast<int>(account.runs.size());
  if (count == 0) {
    f.Say(theme_.fontBold, 40, f.x + f.width * 0.5f, top + height * 0.38f, f.width - 2 * kPad, theme_.textPrimary, account.shown ? "No online runs yet" : "Your runs are hidden", Frame::Side::Centre);
    f.Say(theme_.fontSemiBold, 28, f.x + f.width * 0.5f, top + height * 0.38f + 54, f.width - 2 * kPad, theme_.textDim,
          account.shown ? "Your best on each online leaderboard is listed here." : "Nobody sees them, until you show them again on your profile.", Frame::Side::Centre);
    return;
  }
  constexpr float kRow = 72.0f;
  const int visible = std::max(1, static_cast<int>((height + kPartyGap) / (kRow + kPartyGap)));
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(f.x, top, f.width, height).Contains(in.mousePos)) runScroll_ -= static_cast<int>(std::lround(in.wheel));
  if (ui.FocusedId() != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() == RunId(i)) runScroll_ = std::clamp(runScroll_, i - visible + 1, i);
    }
  }
  lastFocus_ = ui.FocusedId();
  runScroll_ = std::clamp(runScroll_, 0, std::max(0, count - visible));
  const bool scrolls = count > visible;
  const float width = f.width - 2 * kPad - (scrolls ? 20.0f : 0.0f);
  c.PushClip(f.R(x - 4, top - 4, f.width - 2 * kPad + 8, height + 8));
  for (int i = std::max(0, runScroll_ - 1); i <= std::min(count - 1, runScroll_ + visible); ++i) {
    const ServerRun& r = account.runs[static_cast<size_t>(i)];
    const LobbyMap* map = FindMap(content, r.courseId, r.type);
    const LobbyGame* game = FindGame(content, r.gameId);
    const float y = top + static_cast<float>(i - runScroll_) * (kRow + kPartyGap);
    const Rect rect = f.R(x, y, width, kRow);
    const ui::WidgetId id = RunId(i);
    const ui::Interaction ia = ui.Interact(id, rect, i >= runScroll_ && i < runScroll_ + visible ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + 0.07f * hot), hot), theme_.Round(10 * s));
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    const Color strong = theme_.OnRow(theme_.textPrimary, hot), dim = theme_.OnRow(theme_.textDim, hot);
    const float placeX = x + width - 20, resultX = placeX - 200, room = resultX - 200 - x - 20;
    f.Say(theme_.fontBold, 30, x + 20, y + kRow * 0.33f, room, strong, map ? map->name : "A map you don't have");
    f.Say(theme_.fontSemiBold, 22, x + 20, y + kRow * 0.72f, room, dim, (game ? game->name : std::string("A game you don't have")) + kDot + EventTypeName(r.type) + (r.old ? kDot + std::string("Old version") : std::string()));
    f.Say(theme_.fontBold, 30, resultX, y + kRow * 0.5f, 190, strong, ByPoints(r.type) ? PointsText(r.points) : RunTimeText(r.time), Frame::Side::Right);
    f.Say(theme_.fontSemiBold, 26, placeX, y + kRow * 0.5f, 180, dim, r.place > 0 ? std::format("{} of {}", r.place, std::max(r.place, r.of)) : std::string(), Frame::Side::Right);
    ui.LinkNav(id, ui::NavDirection::Up, i == 0 ? AccountTabId(1) : RunId(i - 1));
    ui.LinkNav(id, ui::NavDirection::Down, i + 1 < count ? RunId(i + 1) : BackId());
    ui.LinkNav(id, ui::NavDirection::Left, AccountId());
  }
  c.PopClip();
  if (scrolls) ui::ScrollBar(ui, c, theme_, ui::HashId("server_run_scroll"), f.R(x + f.width - 2 * kPad - 8, top, 8, height), runScroll_, visible, count);
  ui.LinkNav(BackId(), ui::NavDirection::Up, RunId(std::min(runScroll_ + visible, count) - 1));
}

void ServerScreen::DrawManage(const Frame& f, const ServerAccount& account, float top, ServerResult& result) {
  ui::Context& ui = f.ui;
  const float x = f.x + kPad, room = f.width - 2 * kPad;
  struct Row {
    ui::WidgetId id;
    const char* label;
    std::string hint;
    ServerAction action;
  };
  const Row rows[] = {
      {RenameId(), "Change my name", account.nameFrom.empty() ? "Once in 30 days" : "Again from " + account.nameFrom, ServerAction::None},
      {DataId(), "Get my data", "All the server has about you, as a file", ServerAction::GetData},
      {SignOutId(), "Sign out", "On this computer", ServerAction::SignOut},
      {SignOutEverywhereId(), "Sign out everywhere", "Every computer and phone", ServerAction::SignOutEverywhere},
      {DeleteAccountId(), "Delete my account", "Asks first", ServerAction::DeleteAccount},
  };
  constexpr int kRows = static_cast<int>(std::size(rows));
  const float noteY = f.bottom - 34, rowH = std::min(kButton, (noteY - 28 - top - kGap * (kRows - 1)) / kRows);
  float y = top;
  for (int i = 0; i < kRows; ++i, y += rowH + kGap) {
    const Row& r = rows[i];
    if (ui::ButtonRow(ui, f.canvas, theme_, r.id, f.R(x, y, room, rowH), r.label, r.hint) && !account.busy) {
      if (r.action != ServerAction::None) result.action = r.action;
      else if (account.nameFrom.empty()) ShowPanel(Panel::Name), name_ = nameBefore_ = account.name;
    }
    ui.LinkNav(r.id, ui::NavDirection::Left, AccountId());
    ui.LinkNav(r.id, ui::NavDirection::Up, i > 0 ? rows[i - 1].id : AccountTabId(2));
    ui.LinkNav(r.id, ui::NavDirection::Down, i + 1 < kRows ? rows[i + 1].id : BackId());
  }
  f.Say(theme_.fontSemiBold, 24, x, noteY, room, theme_.textDim, "The server keeps your Discord ID, your name, your profile and your online runs. Deleting removes them all.");
  ui.LinkNav(BackId(), ui::NavDirection::Up, DeleteAccountId());
}

void ServerScreen::StopTyping(ui::Context& ui) {
  keyboard_ = {};
  if (editing_ == ui::kNoWidget) return;
  editing_ = ui::kNoWidget;
  ui.SetKeyCapture(false);
  ui.SetTextInput(false);
}

}  // namespace ssx::launcher
