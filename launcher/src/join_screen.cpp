#include "ssx/launcher/join_screen.h"

#include "room_row.h"
#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kTop = 230.0f;
constexpr float kColumn = 640.0f;  // at the right; the list has the rest
constexpr float kColumnGap = 80.0f;
constexpr float kRoom = 84.0f, kRoomGap = 6.0f;
constexpr float kField = 76.0f;
constexpr float kNameWidth = 520.0f;
constexpr float kGap = 14.0f;
constexpr int kKeyColumns = 3;

constexpr std::array<const char*, 12> kKeys = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", ":"};

}  // namespace

ui::WidgetId JoinScreen::HostId() { return ui::HashId("join_host"); }
ui::WidgetId JoinScreen::RoomId(int index) { return ui::HashId("join_room", index); }
ui::WidgetId JoinScreen::AddressId() { return ui::HashId("join_address"); }
ui::WidgetId JoinScreen::JoinId() { return ui::HashId("join_join"); }
ui::WidgetId JoinScreen::KeyId(int key) { return ui::HashId("join_key", key); }
ui::WidgetId JoinScreen::UsernameId() { return ui::HashId("join_username"); }
ui::WidgetId JoinScreen::BackId() { return ui::HashId("join_back"); }

JoinAction JoinScreen::Update(ui::Context& ui, render::Canvas& canvas, OnlineSettings& online, const PartyView& party, const std::vector<ListedRoom>& rooms, const LobbyContent& content) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  JoinAction action = JoinAction::None;
  detail::DrawBackground(f, theme_, true);

  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, 110 * s)), theme_.textPrimary,
                          "DIRECT CONNECT");
  canvas.FillRect(f.R(kMargin, 160, 160, 6), theme_.accent, theme_.Round(3 * s));

  const auto line = [&](render::FontId font, float size, float x, float y, Color colour, const std::string& text, float room = 0.0f) {  // made smaller if it is wider than that
    if (const float w = canvas.MeasureText(font, size * s, text); room > 0.0f && w > room * s) size *= room * s / w;
    canvas.DrawTextBaseline(font, size * s, Vec2(x * s, f.CapBaseline(font, size * s, y * s)), colour, text);
  };

  const Rect back = f.R(f.W - 64.0f - 260.0f, f.H - 64.0f - kField, 260.0f, kField);
  if (party.state == PartyView::State::Connecting) {
    line(theme_.fontBold, 48, kMargin, kTop + 20, theme_.textPrimary, "Connecting to " + party.address);
    line(theme_.fontSemiBold, 28, kMargin, kTop + 80, theme_.textDim, "This can take a few seconds.");
    if (!wasConnecting_) ui.SetFocus(BackId());
    wasConnecting_ = true;
    const bool pressed = ui::Button(ui, canvas, theme_, BackId(), back, "Cancel", true);
    return pressed || ui.Input().navCancel ? JoinAction::Cancel : JoinAction::None;
  }
  // Accept from a controller, which no key came with, gets letters to choose from; keys and the mouse type into the box.
  const bool enabled = ui.InteractionEnabled();
  if (enabled && editing_ == ui::kNoWidget && !keyboard_.IsOpen() && ui.AcceptedByNav(UsernameId()) && ui.RawInput().keyPressed == platform::Key::Unknown) {
    keyboard_.Open(online.username);
    ui.AddCue(ui::Cue::Accept);
    keyboardNew_ = true;  // from the next frame, so that this press doesn't type
  }
  const bool typing = keyboard_.IsOpen();
  if (typing) ui.SetInteractionEnabled(false);
  if (wasConnecting_) ui.SetFocus(JoinId());
  wasConnecting_ = false;
  ui.SetDefaultFocus(HostId());

  // --- Host, on the left ---
  line(theme_.fontBold, 48, kMargin, kTop, theme_.textPrimary, "Host a party");
  line(theme_.fontSemiBold, 28, kMargin, kTop + 56, theme_.textDim, "You choose the event. The lobby shows you your address, for the others.", f.W - 2 * kMargin - kColumn - 24.0f);
  if (ui::Button(ui, canvas, theme_, HostId(), f.R(kMargin, kTop + 92, 300, kField), "Host", true)) action = JoinAction::Host;

  // --- Rooms on this network, under it ---
  const float listTop = kTop + 270, listW = f.W - 2 * kMargin - kColumn - kColumnGap, nameY = f.H - 64.0f - kField, listH = nameY - 62.0f - listTop;
  line(theme_.fontBold, 36, kMargin, listTop - 36, theme_.textPrimary, "Public rooms on your network");
  const int count = static_cast<int>(rooms.size()), visible = std::max(1, static_cast<int>((listH + kRoomGap) / (kRoom + kRoomGap)));
  const bool scrolls = count > visible;
  if (const ui::InputFrame& in = ui.Input(); in.wheel != 0.0f && f.R(kMargin, listTop, listW, listH).Contains(in.mousePos)) scroll_ -= static_cast<int>(std::lround(in.wheel));
  if (ui.FocusedId() != lastFocus_) {
    for (int i = 0; i < count; ++i) {
      if (ui.FocusedId() == RoomId(i)) scroll_ = std::clamp(scroll_, i - visible + 1, i);
    }
  }
  scroll_ = std::clamp(scroll_, 0, std::max(0, count - visible));
  // The one in focus is gone.
  for (int i = count; i < count + 8 && lastFocus_ != ui::kNoWidget; ++i) {
    if (ui.FocusedId() == RoomId(i)) ui.SetFocus(count > 0 ? RoomId(count - 1) : HostId());
  }
  lastFocus_ = ui.FocusedId();
  if (count == 0) line(theme_.fontSemiBold, 28, kMargin, listTop + 24, theme_.textDim, "None right now. Rooms come up here by themselves.", listW);
  canvas.PushClip(f.R(kMargin - 4, listTop - 4, listW + 8, listH + 8));
  for (int i = std::max(0, scroll_ - 1); i <= std::min(count - 1, scroll_ + visible); ++i) {
    const Rect rect = f.R(kMargin, listTop + static_cast<float>(i - scroll_) * (kRoom + kRoomGap), listW - (scrolls ? 20.0f : 0.0f), kRoom);
    if (detail::RoomRow(f, theme_, RoomId(i), rect, i >= scroll_ && i < scroll_ + visible, rooms[static_cast<size_t>(i)], content)) action = JoinAction::JoinRoom, room_ = rooms[static_cast<size_t>(i)].id;
    ui.LinkNav(RoomId(i), ui::NavDirection::Up, i == 0 ? HostId() : RoomId(i - 1));
    ui.LinkNav(RoomId(i), ui::NavDirection::Down, i + 1 < count ? RoomId(i + 1) : UsernameId());
    ui.LinkNav(RoomId(i), ui::NavDirection::Right, AddressId());
  }
  canvas.PopClip();
  if (scrolls) ui::ScrollBar(ui, canvas, theme_, ui::HashId("join_room_scroll"), f.R(kMargin + listW - 8, listTop, 8, listH), scroll_, visible, count);

  // --- Join, on the right: the address, a keypad for controllers, and the button ---
  const float x = f.W - kMargin - kColumn;
  line(theme_.fontBold, 48, x, kTop, theme_.textPrimary, "Join a party");
  line(theme_.fontSemiBold, 28, x, kTop + 56, theme_.textDim, "The address the host gave you.");
  const float fieldY = kTop + 140, keysY = fieldY + kField + kGap * 2;
  const bool wasEditing = editing_ != ui::kNoWidget;
  ui::TextField(ui, canvas, theme_, AddressId(), f.R(x, fieldY, kColumn, kField), online.joinAddress, "For example 192.168.1.20", kAddressMaxChars,
                editing_);

  // --- The player's name, bottom left ---
  line(theme_.fontSemiBold, 24, kMargin, nameY - 22, theme_.textDim, "USERNAME");
  ui::TextField(ui, canvas, theme_, UsernameId(), f.R(kMargin, nameY, kNameWidth, kField), online.username, "Enter a username", kUsernameMaxChars, editing_);
  if (wasEditing && editing_ == ui::kNoWidget) online.joinAddress = SanitizeAddress(online.joinAddress), online.username = SanitizeUsername(online.username);

  const float keyW = (kColumn * 0.5f - 2 * kGap) / kKeyColumns, keyH = std::clamp((back.y / s - 24.0f - keysY - 3 * kGap) / 4, 44.0f, 64.0f);  // all above Back, also with larger menus
  for (int i = 0; i < static_cast<int>(kKeys.size()); ++i) {
    const Rect rect = f.R(x + static_cast<float>(i % kKeyColumns) * (keyW + kGap), keysY + static_cast<float>(i / kKeyColumns) * (keyH + kGap), keyW, keyH);
    if (ui::Button(ui, canvas, theme_, KeyId(i), rect, kKeys[static_cast<size_t>(i)], false) && online.joinAddress.size() < kAddressMaxChars) {
      online.joinAddress += kKeys[static_cast<size_t>(i)];
    }
  }
  const float sideX = x + kColumn * 0.5f + kGap * 2, sideW = kColumn * 0.5f - kGap * 2;
  const ui::WidgetId erase = ui::HashId("join_erase"), clear = ui::HashId("join_clear");
  if (ui::Button(ui, canvas, theme_, erase, f.R(sideX, keysY, sideW, keyH), "Delete", false) && !online.joinAddress.empty()) online.joinAddress.pop_back();
  if (ui::Button(ui, canvas, theme_, clear, f.R(sideX, keysY + keyH + kGap, sideW, keyH), "Clear", false)) online.joinAddress.clear();
  if (ui::Button(ui, canvas, theme_, JoinId(), f.R(sideX, keysY + 2 * (keyH + kGap), sideW, 2 * keyH + kGap), "Join", true)) {
    online.joinAddress = SanitizeAddress(online.joinAddress);
    if (online.joinAddress.empty()) ui.SetFocus(AddressId());
    else action = JoinAction::Join;
  }

  if (ui::Button(ui, canvas, theme_, BackId(), back, "Back", false) || (ui.Input().navCancel && !typing)) action = JoinAction::Back;

  // Straight across between the two sides, and down to Back from the ends of both.
  ui.LinkNav(HostId(), ui::NavDirection::Right, online.joinAddress.empty() ? AddressId() : JoinId());
  ui.LinkNav(HostId(), ui::NavDirection::Down, count > 0 ? RoomId(0) : UsernameId());
  ui.LinkNav(UsernameId(), ui::NavDirection::Up, count > 0 ? RoomId(std::min(scroll_ + visible, count) - 1) : HostId());
  ui.LinkNav(UsernameId(), ui::NavDirection::Right, BackId());
  ui.LinkNav(AddressId(), ui::NavDirection::Left, HostId());
  ui.LinkNav(AddressId(), ui::NavDirection::Down, KeyId(0));
  for (int row = 0; row < 4; ++row) ui.LinkNav(KeyId(row * kKeyColumns), ui::NavDirection::Left, HostId());
  for (int column = 0; column < kKeyColumns; ++column) ui.LinkNav(KeyId(9 + column), ui::NavDirection::Down, BackId());
  ui.LinkNav(JoinId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, JoinId());
  ui.LinkNav(BackId(), ui::NavDirection::Left, UsernameId());

  if (typing) {
    ui.SetInteractionEnabled(enabled);
    if (keyboardNew_) {
      keyboardNew_ = false;
    } else if (enabled && !keyboard_.Update(ui, canvas, theme_, "Username", online.username, kUsernameMaxChars)) {
      online.username = SanitizeUsername(online.username);
      ui.SetFocus(UsernameId());
    }
  }

  if (action != JoinAction::None && editing_ != ui::kNoWidget) {
    editing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
    ui.SetTextInput(false);
    online.joinAddress = SanitizeAddress(online.joinAddress);
    online.username = SanitizeUsername(online.username);
  }
  return action;
}

}  // namespace ssx::launcher
