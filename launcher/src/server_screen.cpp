#include "ssx/launcher/server_screen.h"

#include "screen_common.h"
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

const LobbyMap* FindMap(const LobbyContent& content, const std::string& courseId) {
  for (const LobbyGame& g : content.games) {
    for (const LobbyMap& m : g.maps) {
      if (!courseId.empty() && m.contentId == courseId) return &m;
    }
  }
  return nullptr;
}

const LobbyGame* FindGame(const LobbyContent& content, const std::string& id) {
  for (const LobbyGame& g : content.games) {
    if (g.id == id && !g.listedOnly) return &g;
  }
  return nullptr;
}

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
ui::WidgetId ServerScreen::CreateId() { return ui::HashId("server_create"); }
ui::WidgetId ServerScreen::CodeId() { return ui::HashId("server_code"); }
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

void ServerScreen::ShowPanel(Panel panel) {
  if (panel == Panel::Parties) focusNext_ = panel_ == Panel::Code ? CodeId() : CreateId();  // where they came from
  if (panel == Panel::Parties && panel_ == Panel::Account) focusNext_ = AccountId();
  if (panel == Panel::Code) focusNext_ = LetterId(0);
  if (panel == Panel::Create) focusNext_ = ListedId();
  if (panel == Panel::Account) focusNext_ = SignOutId();
  panel_ = panel;
}

ServerResult ServerScreen::Update(ui::Context& ui, render::Canvas& canvas, const ServerView& server, const LobbyContent& content, const std::string& guestName) {
  Frame f{detail::MakeFrame(ui, canvas)};
  const float s = f.s;
  ServerResult result;
  detail::DrawBackground(f, theme_, true);
  ui.SetDefaultFocus(QuickMatchId());
  using Account = ServerAccount::State;
  const bool online = server.state == ServerView::State::Online;
  const bool signingIn = online && server.account.state == Account::SigningIn;
  const bool guest = online && server.account.state != Account::SignedIn;
  if (server.account.state != account_ && online) {
    account_ = server.account.state;
    panel_ = Panel::Parties;
    focusNext_ = signingIn ? OpenSignInId() : guest ? SignInId() : QuickMatchId();
  }
  if (focusNext_ != ui::kNoWidget) ui.SetFocus(focusNext_);
  focusNext_ = ui::kNoWidget;
  const bool typing = editing_ != ui::kNoWidget;
  // Everything behind an open drop-down is inert.
  const bool enabled = ui.InteractionEnabled();
  if (panel_ != Panel::Parties || !online || guest) filter_ = Filter::None;
  const bool filtering = filter_ != Filter::None;
  if (filtering) ui.SetInteractionEnabled(false);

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
  const Choice choices[] = {{QuickMatchId(), "Quick Match", guest ? "Sign in first" : "Into the first party with room", false, guest},
                            {CreateId(), "Create Party", guest ? "Sign in first" : "Your event, your rules", panel_ == Panel::Create, guest},
                            {CodeId(), "Join by Code", "A friend's party", panel_ == Panel::Code, false}};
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
      if (signingIn) focusNext_ = OpenSignInId();  // that first
      else if (c.locked) panel_ = Panel::Parties, focusNext_ = SignInId();
      else if (c.id == QuickMatchId()) result.action = ServerAction::QuickMatch;
      else if (c.open) ShowPanel(Panel::Parties);
      else ShowPanel(c.id == CodeId() ? Panel::Code : Panel::Create);
    }
  }
  ui.LinkNav(QuickMatchId(), ui::NavDirection::Down, CreateId());
  ui.LinkNav(CreateId(), ui::NavDirection::Up, QuickMatchId());
  ui.LinkNav(CreateId(), ui::NavDirection::Down, CodeId());
  ui.LinkNav(CodeId(), ui::NavDirection::Up, CreateId());
  ui.LinkNav(CodeId(), ui::NavDirection::Down, BackId());

  // --- The panel, on the right ---
  ui::WidgetId into = ui::kNoWidget;  // where Right leads from the left side, and Up from Back
  if (signingIn) {
    DrawSigningIn(f, server.account, result);
    into = OpenSignInId();
  } else switch (panel_) {
    case Panel::Parties:
      if (guest) DrawSignIn(f, result);
      else DrawParties(f, server, content, result);
      into = !online ? DirectId() : guest ? SignInId() : EventFilterId();
      break;
    case Panel::Code:
      DrawCode(f, result);
      into = LetterId(0);
      break;
    case Panel::Create:
      DrawCreate(f, result);
      into = ListedId();
      break;
    case Panel::Account:
      DrawAccount(f, server.account, result);
      into = SignOutId();
      break;
  }
  for (const Choice& c : choices) ui.LinkNav(c.id, ui::NavDirection::Right, into);

  // --- Who plays, bottom left ---
  if (online) {
    const Rect plate = f.R(kMargin, backY, left, kButton);
    DrawPlate(f, server.account, guestName, plate);
    if (ui.Interact(AccountId(), plate).clicked) {
      if (signingIn) focusNext_ = OpenSignInId();
      else if (guest) panel_ = Panel::Parties, focusNext_ = SignInId();
      else ShowPanel(panel_ == Panel::Account ? Panel::Parties : Panel::Account);
    }
    ui.LinkNav(CodeId(), ui::NavDirection::Down, AccountId());
    ui.LinkNav(AccountId(), ui::NavDirection::Up, CodeId());
    ui.LinkNav(AccountId(), ui::NavDirection::Right, BackId());
  }

  // --- Back ---
  if (ui::Button(ui, canvas, theme_, BackId(), f.R(f.W - kMargin - kBackWidth, backY, kBackWidth, kButton), "Back", false) ||
      (ui.Input().navCancel && !typing && !filtering)) {
    if (signingIn) result.action = ServerAction::CancelSignIn;
    else if (panel_ != Panel::Parties) ShowPanel(Panel::Parties);  // out of the panel first
    else result.action = ServerAction::Back;
  }
  ui.LinkNav(BackId(), ui::NavDirection::Left, online ? AccountId() : CodeId());
  ui.SetInteractionEnabled(enabled);
  if (filtering) DrawFilterList(f, content);

  if (editing_ != ui::kNoWidget && (result.action != ServerAction::None || panel_ != Panel::Code)) {
    editing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
    ui.SetTextInput(false);
  }
  return result;
}

void ServerScreen::DrawStatus(const Frame& f, const ServerView& server) {
  Color light = theme_.textDim;
  std::string name, more;
  switch (server.state) {
    case ServerView::State::NotOpen: name = "Official server: not open yet"; break;
    case ServerView::State::Connecting: name = "Official server: connecting"; break;
    case ServerView::State::Unreachable:
      name = "Official server: can't be reached";
      light = Color(0.90f, 0.32f, 0.28f, 1.0f);
      break;
    case ServerView::State::Online:
      name = "Official server: online";
      more = std::format("{} playing", server.playersOnline);
      light = Color(0.30f, 0.80f, 0.42f, 1.0f);
      break;
  }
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
    const Rect r = f.R(x, kPageTop, h.width, kTabHeight);
    const ui::Interaction ia = f.ui.Interact(h.id, r);
    if (drops && filter_ == h.opens) filterX_ = x, filterWidth_ = h.width;
    if (ia.clicked && drops) {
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
    } else if (ia.clicked) {
      refresh = true;
    }
    const bool open = drops && filter_ == h.opens;
    const float hot = f.ui.Animate(h.id ^ 0x3C3C3C3Cu, ia.focused || open ? 1.0f : 0.0f);
    f.canvas.FillRect(r, theme_.RowFill(theme_.Ink(0.07f + 0.08f * hot), hot), theme_.Round(10 * s));
    if ((ia.focused && f.ui.UsingNav()) || open) f.canvas.StrokeRect(r, theme_.accent, 2 * s, theme_.Round(10 * s));
    const float middle = kPageTop + kTabHeight * 0.5f - 1;
    if (drops) {
      const float labelW = f.canvas.MeasureText(theme_.fontSemiBold, 24 * s, h.label) / s;
      f.Say(theme_.fontSemiBold, 24, x + 18, middle, h.width * 0.4f, theme_.OnRow(theme_.textDim, hot), h.label);
      f.Say(theme_.fontSemiBold, 28, x + h.width - 52, middle, h.width - labelW - 86, theme_.OnRow(theme_.textPrimary, hot), h.value, Frame::Side::Right);
      const Vec2 tip((x + h.width - 28) * s, (middle + 5) * s);
      const Color line = theme_.OnRow(theme_.accent, hot);
      f.canvas.DrawLine(tip + Vec2(-8 * s, -8 * s), tip, 3 * s, line);
      f.canvas.DrawLine(tip, tip + Vec2(8 * s, -8 * s), 3 * s, line);
    } else {
      f.Say(theme_.fontSemiBold, 28, x + h.width * 0.5f, middle, h.width - 16, theme_.OnRow(theme_.textPrimary, hot), h.value, Frame::Side::Centre);
    }
    f.ui.LinkNav(h.id, ui::NavDirection::Left, i > 0 ? heads[i - 1].id : QuickMatchId());
    if (i + 1 < heads.size()) f.ui.LinkNav(h.id, ui::NavDirection::Right, heads[i + 1].id);
    f.ui.LinkNav(h.id, ui::NavDirection::Down, below);
    x += h.width + gap;
  }
  return refresh;
}

void ServerScreen::DrawFilterList(const Frame& f, const LobbyContent& content) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  const bool events = filter_ == Filter::Event;
  std::vector<std::string> names = {"All"}, ids = {""};
  for (int i = 0; events && i < static_cast<int>(EventType::Count); ++i) names.push_back(EventTypeName(static_cast<EventType>(i)));
  for (const LobbyGame& g : content.games) {
    if (!events && !g.listedOnly) names.push_back(g.name), ids.push_back(g.id);
  }
  const int count = static_cast<int>(names.size());
  constexpr float kInset = 8.0f, kEntryGap = 4.0f;
  const float x = filterX_, y = kPageTop + kTabHeight + 6.0f, width = filterWidth_;
  const float entryH = std::min(56.0f, (f.H - 24.0f - y - 2 * kInset) / static_cast<float>(count) - kEntryGap);
  const float height = static_cast<float>(count) * (entryH + kEntryGap) - kEntryGap + 2 * kInset;
  const Rect box = f.R(x, y, width, height);
  c.FillRect(f.R(x - 6, y - 2, width + 12, height + 14), Color(0, 0, 0, 0.35f), theme_.Round(16 * s));  // shadow
  c.FillRect(box, theme_.panel.WithAlpha(1.0f), theme_.Round(12 * s));
  c.StrokeRect(box, theme_.Ink(0.16f), 1.5f * s, theme_.Round(12 * s));

  bool close = ui.Input().navCancel || (ui.Input().mousePressed && !box.Contains(ui.Input().mousePos));
  for (int i = 0; i < count; ++i) {
    const Rect r = f.R(x + kInset, y + kInset + static_cast<float>(i) * (entryH + kEntryGap), width - 2 * kInset, entryH);
    const ui::WidgetId id = FilterEntryId(i);
    const ui::Interaction ia = ui.Interact(id, r);
    const bool chosen = events ? i == event_ : ids[static_cast<size_t>(i)] == gameId_;
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(r, theme_.RowFill(theme_.Ink(0.03f + 0.10f * hot), hot), theme_.Round(8 * s));
    if (chosen) c.FillRect(Rect(r.x, r.y + 12 * s, 5 * s, r.h - 24 * s), theme_.accent, 2.5f * s);
    if (ia.focused && ui.UsingNav()) c.StrokeRect(r, theme_.accent, 2 * s, theme_.Round(8 * s));
    f.Say(theme_.fontSemiBold, 28, r.x / s + 20, r.Center().y / s - 1, r.w / s - 32, theme_.OnRow(chosen || hot > 0.5f ? theme_.textPrimary : theme_.textDim, hot), names[static_cast<size_t>(i)]);
    ui.LinkNav(id, ui::NavDirection::Up, i > 0 ? FilterEntryId(i - 1) : id);
    ui.LinkNav(id, ui::NavDirection::Down, i + 1 < count ? FilterEntryId(i + 1) : id);
    if (!ia.clicked) continue;
    if (events) event_ = i;
    else gameId_ = ids[static_cast<size_t>(i)];
    scroll_ = 0;
    close = true;
  }
  if (!close) return;
  focusNext_ = events ? EventFilterId() : GameFilterId();
  filter_ = Filter::None;
}

void ServerScreen::DrawParties(const Frame& f, const ServerView& server, const LobbyContent& content, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  using Side = Frame::Side;
  using State = ServerView::State;

  if (server.state != State::Online) {
    // Nothing to list: why, and the other way to play together.
    c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
    const float centre = f.x + f.width * 0.5f, y = (kPageTop + f.bottom) * 0.5f, room = f.width - 2 * kPad;
    const bool waiting = server.state == State::Connecting, down = server.state == State::Unreachable;
    f.Say(theme_.fontBold, 48, centre, y - 100, room, theme_.textPrimary,
          waiting ? "Connecting to the official server" : down ? "The official server can't be reached" : "The official server isn't open yet", Side::Centre);
    f.Say(theme_.fontSemiBold, 28, centre, y - 40, room, theme_.textDim,
          waiting ? "This can take a few seconds." : down ? "Check your connection, or try again later." : "Once it is, everybody's open parties are listed here.", Side::Centre);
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

  std::vector<const ServerParty*> parties;
  for (const ServerParty& p : server.parties) {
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
    const ServerParty& p = *parties[static_cast<size_t>(i)];
    const LobbyMap* map = FindMap(content, p.courseId);
    const LobbyGame* game = FindGame(content, p.gameId);
    const bool full = p.players >= p.most, open = map && game && !full;
    const float y = top + static_cast<float>(i - scroll_) * (rowH + kPartyGap), middle = y + rowH * 0.5f;
    const Rect rect = f.R(f.x, y, width, rowH);
    const ui::WidgetId id = PartyId(i);
    const bool inView = i >= scroll_ && i < scroll_ + visible;
    const ui::Interaction ia = ui.Interact(id, rect, inView ? ui::InteractFlags::None : ui::InteractFlags::NavOnly);
    if (ia.clicked && open) result.action = ServerAction::JoinParty, result.partyId = p.id;
    const float hot = ui.Animate(id ^ 0x51ED270Bu, ia.focused ? 1.0f : 0.0f);
    c.FillRect(rect, theme_.RowFill(theme_.Ink(0.05f + 0.07f * hot), hot), theme_.Round(10 * s));
    if (ia.focused && ui.UsingNav()) c.StrokeRect(rect, theme_.accent, 2 * s, theme_.Round(10 * s));
    const Color strong = theme_.OnRow(open ? theme_.textPrimary : theme_.textDim, hot), dim = theme_.OnRow(theme_.textDim, hot);

    // The map's picture, whole, whatever shape its game's pictures have.
    const float boxH = rowH - 16, boxW = boxH * 1.5f;
    if (const render::CanvasImage* picture = !map || map->image.empty() ? nullptr : c.LoadImageFile(map->image); picture && picture->height > 0 && picture->width > 0) {
      const float shape = static_cast<float>(picture->width) / static_cast<float>(picture->height);
      const float w = std::min(boxW, boxH * shape), h = w / shape;
      c.DrawImage(*picture, f.R(f.x + 12 + (boxW - w) * 0.5f, middle - h * 0.5f, w, h));
    }
    const float right = f.x + width - 22, pingX = right, playersX = right - 120, stateX = playersX - 100;
    const float textX = f.x + boxW + 34, room = stateX - 170 - textX;
    f.Say(theme_.fontBold, 32, textX, y + rowH * 0.33f, room, strong, map ? map->name : "A map you don't have");
    f.Say(theme_.fontSemiBold, 24, textX, y + rowH * 0.70f, room, dim, (game ? game->name : std::string("A game you don't have")) + kDot + EventTypeName(p.type) + kDot + p.host);
    f.Say(theme_.fontSemiBold, 24, stateX, middle, 160, dim, full ? "Full" : p.raceOn ? "In an event" : "In the lobby", Side::Right);
    f.Say(theme_.fontBold, 32, playersX, middle, 90, strong, std::format("{}/{}", p.players, p.most), Side::Right);
    if (p.ping >= 0) f.Say(theme_.fontSemiBold, 24, pingX, middle, 110, dim, std::format("{} ms", p.ping), Side::Right);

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

void ServerScreen::DrawCreate(const Frame& f, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float x = f.x + kPad, room = f.width - 2 * kPad;
  f.Say(theme_.fontBold, 42, x, kPageTop + 42, room, theme_.textPrimary, "Create a party");
  f.Say(theme_.fontSemiBold, 26, x, kPageTop + 86, room, theme_.textDim, "You choose the game, the map and the event in its lobby.");
  float y = kPageTop + 124;
  ui::OptionRow(ui, c, theme_, ListedId(), f.R(x, y, room, kButton), "Who can join", listed_, {"Anybody", "With the code"});
  y += kButton + kGap;
  std::vector<std::string> counts;
  for (int i = kFewestPlayers; i <= kMostPlayers; ++i) counts.push_back(std::to_string(i));
  int most = most_ - kFewestPlayers;
  ui::OptionRow(ui, c, theme_, MostId(), f.R(x, y, room, kButton), "Most players", most, counts);
  most_ = most + kFewestPlayers;
  y += kButton + 2 * kGap;
  if (ui::Button(ui, c, theme_, MakeId(), f.R(x, y, std::min(340.0f, room), kButton), "Create", true)) {
    result.action = ServerAction::CreateParty;
    result.listed = listed_ == 0;
    result.most = most_;
  }
  ui.LinkNav(ListedId(), ui::NavDirection::Down, MostId());
  ui.LinkNav(MostId(), ui::NavDirection::Up, ListedId());
  ui.LinkNav(MostId(), ui::NavDirection::Down, MakeId());
  ui.LinkNav(MakeId(), ui::NavDirection::Up, MostId());
  ui.LinkNav(MakeId(), ui::NavDirection::Left, CreateId());
  ui.LinkNav(MakeId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, MakeId());
}

// Their initial on a disc; the picture they have on Discord goes there once a server hands it out.
void ServerScreen::DrawFace(const Frame& f, const std::string& name, float x, float y, float size) {
  f.canvas.FillRect(f.R(x, y, size, size), theme_.accent, size * 0.5f * f.s);
  // Whole, also when it takes more than a byte.
  size_t length = name.empty() ? 0 : 1;
  while (length > 0 && length < name.size() && (static_cast<unsigned char>(name[length]) & 0xC0) == 0x80) ++length;
  f.Say(theme_.fontBold, size * 0.62f, x + size * 0.5f, y + size * 0.5f, size, theme_.accentText, length == 0 ? "?" : name.substr(0, length), Frame::Side::Centre);
}

void ServerScreen::DrawPlate(const Frame& f, const ServerAccount& account, const std::string& guestName, const Rect& rect) {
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
  f.Say(theme_.fontSemiBold, 22, x + h, y + h * 0.70f, w - h - 18, theme_.OnRow(theme_.textDim, hot), in ? "Signed in with Discord" : "Playing as a guest");
}

void ServerScreen::DrawSignIn(const Frame& f, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  using Side = Frame::Side;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float centre = f.x + f.width * 0.5f, y = (kPageTop + f.bottom) * 0.5f, room = f.width - 2 * kPad;
  f.Say(theme_.fontBold, 48, centre, y - 150, room, theme_.textPrimary, "Sign in to play with everybody", Side::Centre);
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

  f.Say(theme_.fontSemiBold, 26, centre, y + 78, room, theme_.textDim, "It opens Discord in your browser. We get your name, picture and Discord ID, nothing else.", Side::Centre);
  f.Say(theme_.fontSemiBold, 26, centre, y + 134, room, theme_.textPrimary, "No Discord? Join a friend's party as a guest with Join by Code.", Side::Centre);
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
  const float x = f.x + kPad, room = f.width - 2 * kPad, centre = f.x + f.width * 0.5f;
  f.Say(theme_.fontBold, 48, centre, kPageTop + 58, room, theme_.textPrimary, "Finish on Discord", Side::Centre);
  f.Say(theme_.fontSemiBold, 28, centre, kPageTop + 112, room, theme_.textDim, "Approve it in your browser, and this goes on by itself.", Side::Centre);

  // Or on another device, for those who sit away from a keyboard.
  const float top = kPageTop + 160, cancelY = f.bottom - kPad - kButton;
  const float height = std::max(0.0f, cancelY - 28 - top), code = std::min(260.0f, height - 2 * kPad);
  c.FillRect(f.R(x, top, room, height), theme_.Ink(0.05f), theme_.Round(12 * s));
  if (code > 60.0f) {
    // The place of a QR code of the address with the code in it, which comes with the server.
    const float qx = x + kPad, qy = top + (height - code) * 0.5f, eye = code * 0.24f, edge = code * 0.07f;
    c.FillRect(f.R(qx, qy, code, code), Color(1, 1, 1), 8 * s);
    const Color ink(0.08f, 0.10f, 0.14f);
    const Vec2 eyes[] = {{edge, edge}, {code - edge - eye, edge}, {edge, code - edge - eye}};
    for (const Vec2& e : eyes) {
      c.StrokeRect(f.R(qx + e.x, qy + e.y, eye, eye), ink, eye * 0.15f * s, 0);
      c.FillRect(f.R(qx + e.x + eye * 0.3f, qy + e.y + eye * 0.3f, eye * 0.4f, eye * 0.4f), ink);
    }
    f.Say(theme_.fontSemiBold, 22, qx + code * 0.5f, qy + code * 0.5f, code - 2 * edge, ink, "QR code", Side::Centre);
    const float tx = qx + code + 40, tw = x + room - kPad - tx, middle = top + height * 0.5f;
    f.Say(theme_.fontBold, 36, tx, middle - 92, tw, theme_.textPrimary, "Or use another device");
    f.Say(theme_.fontSemiBold, 28, tx, middle - 38, tw, theme_.textDim, "Scan this, or go to " + account.linkAddress);
    f.Say(theme_.fontSemiBold, 28, tx, middle + 2, tw, theme_.textDim, "and put in this code:");
    f.Say(theme_.fontBold, 72, tx, middle + 70, tw, theme_.accent, account.code);
  }
  // The browser may not have opened by itself, or been closed; on a phone or tablet this is the way there.
  const float cancelW = std::min(240.0f, (room - kGap) * 0.4f), openW = std::min(400.0f, room - kGap - cancelW);
  const float left = centre - (openW + kGap + cancelW) * 0.5f;
  if (ui::Button(ui, c, theme_, OpenSignInId(), f.R(left, cancelY, openW, kButton), "Open in Browser", true)) result.action = ServerAction::OpenSignIn;
  if (ui::Button(ui, c, theme_, CancelSignInId(), f.R(left + openW + kGap, cancelY, cancelW, kButton), "Cancel", false)) result.action = ServerAction::CancelSignIn;
  ui.LinkNav(OpenSignInId(), ui::NavDirection::Left, QuickMatchId());
  ui.LinkNav(OpenSignInId(), ui::NavDirection::Right, CancelSignInId());
  ui.LinkNav(OpenSignInId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(CancelSignInId(), ui::NavDirection::Left, OpenSignInId());
  ui.LinkNav(CancelSignInId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, OpenSignInId());
}

void ServerScreen::DrawAccount(const Frame& f, const ServerAccount& account, ServerResult& result) {
  ui::Context& ui = f.ui;
  render::Canvas& c = f.canvas;
  const float s = f.s;
  c.FillRect(f.R(f.x, kPageTop, f.width, f.bottom - kPageTop), theme_.Ink(0.05f), theme_.Round(14 * s));
  const float x = f.x + kPad, room = f.width - 2 * kPad;
  DrawFace(f, account.name, x, kPageTop + kPad, 96);
  f.Say(theme_.fontBold, 48, x + 120, kPageTop + kPad + 32, room - 120, theme_.textPrimary, account.name);
  f.Say(theme_.fontSemiBold, 26, x + 120, kPageTop + kPad + 76, room - 120, theme_.textDim, "Signed in with Discord. Your name and picture come from there.");
  float y = kPageTop + kPad + 96 + 32;
  if (ui::ButtonRow(ui, c, theme_, SignOutId(), f.R(x, y, room, kButton), "Sign out", "On this computer")) result.action = ServerAction::SignOut;
  y += kButton + kGap;
  if (ui::ButtonRow(ui, c, theme_, DeleteAccountId(), f.R(x, y, room, kButton), "Delete my account", "Asks first")) result.action = ServerAction::DeleteAccount;
  y += kButton + 40;
  f.Say(theme_.fontSemiBold, 26, x, y, room, theme_.textDim, "The server keeps your Discord ID, name, picture and online runs. Deleting removes them.");
  ui.LinkNav(SignOutId(), ui::NavDirection::Left, AccountId());
  ui.LinkNav(DeleteAccountId(), ui::NavDirection::Left, AccountId());
  ui.LinkNav(DeleteAccountId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, DeleteAccountId());
}

}  // namespace ssx::launcher
