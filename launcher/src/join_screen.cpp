#include "ssx/launcher/join_screen.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <array>

namespace ssx::launcher {
namespace {

// Virtual layout units.
constexpr float kMargin = 80.0f;
constexpr float kTop = 300.0f;
constexpr float kColumn = 640.0f;
constexpr float kColumnGap = 120.0f;
constexpr float kField = 76.0f;
constexpr float kGap = 14.0f;
constexpr int kKeyColumns = 3;

constexpr std::array<const char*, 12> kKeys = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", ":"};

}  // namespace

ui::WidgetId JoinScreen::HostId() { return ui::HashId("join_host"); }
ui::WidgetId JoinScreen::AddressId() { return ui::HashId("join_address"); }
ui::WidgetId JoinScreen::JoinId() { return ui::HashId("join_join"); }
ui::WidgetId JoinScreen::KeyId(int key) { return ui::HashId("join_key", key); }
ui::WidgetId JoinScreen::BackId() { return ui::HashId("join_back"); }

JoinAction JoinScreen::Update(ui::Context& ui, render::Canvas& canvas, OnlineSettings& online, const PartyView& party) {
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  JoinAction action = JoinAction::None;
  detail::DrawBackground(f, theme_, true);

  const float titlePx = 80 * s;
  canvas.DrawTextBaseline(theme_.fontBold, titlePx, Vec2(kMargin * s, f.CapBaseline(theme_.fontBold, titlePx, 110 * s)), theme_.textPrimary,
                          "DIRECT CONNECT");
  canvas.FillRect(f.R(kMargin, 160, 160, 6), theme_.accent, theme_.Round(3 * s));

  const auto line = [&](render::FontId font, float size, float x, float y, Color colour, const std::string& text) {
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
  if (wasConnecting_) ui.SetFocus(JoinId());
  wasConnecting_ = false;
  ui.SetDefaultFocus(HostId());

  // --- Host, on the left ---
  line(theme_.fontBold, 48, kMargin, kTop, theme_.textPrimary, "Host a party");
  line(theme_.fontSemiBold, 28, kMargin, kTop + 56, theme_.textDim, "You choose the event. The others join by your address,");
  line(theme_.fontSemiBold, 28, kMargin, kTop + 92, theme_.textDim, "which the lobby shows you.");
  if (ui::Button(ui, canvas, theme_, HostId(), f.R(kMargin, kTop + 140, 300, kField), "Host", true)) action = JoinAction::Host;

  // --- Join, on the right: the address, a keypad for controllers, and the button ---
  const float x = kMargin + kColumn + kColumnGap;
  line(theme_.fontBold, 48, x, kTop, theme_.textPrimary, "Join a party");
  line(theme_.fontSemiBold, 28, x, kTop + 56, theme_.textDim, "The address the host gave you.");
  const float fieldY = kTop + 140, keysY = fieldY + kField + kGap * 2;
  const bool wasEditing = editing_ != ui::kNoWidget;
  ui::TextField(ui, canvas, theme_, AddressId(), f.R(x, fieldY, kColumn, kField), online.joinAddress, "For example 192.168.1.20", kAddressMaxChars,
                editing_);
  if (wasEditing && editing_ == ui::kNoWidget) online.joinAddress = SanitizeAddress(online.joinAddress);

  const float keyW = (kColumn * 0.5f - 2 * kGap) / kKeyColumns, keyH = 64.0f;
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

  if (ui::Button(ui, canvas, theme_, BackId(), back, "Back", false) || ui.Input().navCancel) action = JoinAction::Back;

  // Straight across between the two sides, and down to Back from the ends of both.
  ui.LinkNav(HostId(), ui::NavDirection::Right, online.joinAddress.empty() ? AddressId() : JoinId());
  ui.LinkNav(HostId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(AddressId(), ui::NavDirection::Left, HostId());
  ui.LinkNav(AddressId(), ui::NavDirection::Down, KeyId(0));
  for (int row = 0; row < 4; ++row) ui.LinkNav(KeyId(row * kKeyColumns), ui::NavDirection::Left, HostId());
  for (int column = 0; column < kKeyColumns; ++column) ui.LinkNav(KeyId(9 + column), ui::NavDirection::Down, BackId());
  ui.LinkNav(JoinId(), ui::NavDirection::Down, BackId());
  ui.LinkNav(BackId(), ui::NavDirection::Up, JoinId());
  ui.LinkNav(BackId(), ui::NavDirection::Left, HostId());

  if (action != JoinAction::None && editing_ != ui::kNoWidget) {
    editing_ = ui::kNoWidget;
    ui.SetKeyCapture(false);
    ui.SetTextInput(false);
    online.joinAddress = SanitizeAddress(online.joinAddress);
  }
  return action;
}

}  // namespace ssx::launcher
