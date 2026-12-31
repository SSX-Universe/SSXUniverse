#include "ssx/launcher/text_keyboard.h"

#include "screen_common.h"
#include "ssx/ui/widgets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ssx::launcher {
namespace {

constexpr int kColumns = 10;
// And Shift at the end of the last.
constexpr std::array<std::string_view, 4> kNameRows = {"1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_."}, kSayRows = {"1234567890", "QWERTYUIOP", "ASDFGHJKL'", "ZXCVBNM,."};

// Virtual layout units.
constexpr float kPad = 48.0f;
constexpr float kKeyWidth = 92.0f;
constexpr float kKeyHeight = 72.0f;
constexpr float kGap = 10.0f;
constexpr float kFieldHeight = 76.0f;

bool IsLetter(char c) { return c >= 'A' && c <= 'Z'; }

size_t Characters(const std::string& text) {
  return static_cast<size_t>(std::count_if(text.begin(), text.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

void EraseLast(std::string& text) {
  while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();
  if (!text.empty()) text.pop_back();
}

}  // namespace

ui::WidgetId TextKeyboard::KeyId(char key) { return ui::HashId("keyboard_key", key); }
ui::WidgetId TextKeyboard::ShiftId() { return ui::HashId("keyboard_shift"); }
ui::WidgetId TextKeyboard::SpaceId() { return ui::HashId("keyboard_space"); }
ui::WidgetId TextKeyboard::DeleteId() { return ui::HashId("keyboard_delete"); }
ui::WidgetId TextKeyboard::ClearId() { return ui::HashId("keyboard_clear"); }
ui::WidgetId TextKeyboard::DoneId() { return ui::HashId("keyboard_done"); }

bool TextKeyboard::Update(ui::Context& ui, render::Canvas& canvas, const ui::Theme& theme, std::string_view title, std::string& text, size_t maxChars) {
  if (!open_) return false;
  const std::array<std::string_view, 4>& kRows = says_ ? kSayRows : kNameRows;
  const detail::ScreenFrame f = detail::MakeFrame(ui, canvas);
  const float s = f.s;
  if (focus_) ui.SetFocus(KeyId('Q'));
  focus_ = false;
  ui.SetDefaultFocus(KeyId('Q'));

  constexpr float kKeysWidth = kColumns * (kKeyWidth + kGap) - kGap;
  constexpr float kWidth = kKeysWidth + 2 * kPad, kHeight = kPad + 60 + kFieldHeight + 24 + 5 * (kKeyHeight + kGap) - kGap + kPad;
  const float x = (f.W - kWidth) * 0.5f, y = std::max(16.0f, (f.H - kHeight) * 0.5f);
  canvas.FillRect(Rect(0, 0, f.W * s, f.H * s), Color(0, 0, 0, 0.6f));
  canvas.FillRect(f.R(x, y, kWidth, kHeight), theme.panel, theme.Round(18 * s));
  canvas.StrokeRect(f.R(x, y, kWidth, kHeight), theme.Ink(0.10f), 1.5f * s, theme.Round(18 * s));

  const float left = x + kPad;
  float top = y + kPad;
  const float titlePx = 40 * s;
  canvas.DrawTextBaseline(theme.fontBold, titlePx, Vec2(left * s, f.CapBaseline(theme.fontBold, titlePx, (top + 16) * s)), theme.textPrimary, title);
  top += 60;
  const Rect field = f.R(left, top, kKeysWidth, kFieldHeight);
  canvas.FillRect(field, theme.Ink(0.08f), theme.Round(12 * s));
  canvas.StrokeRect(field, theme.accent, 2.5f * s, theme.Round(12 * s));
  float px = 38 * s;
  if (const float w = canvas.MeasureText(theme.fontSemiBold, px, text), room = field.w - 56 * s; w > room) px *= room / w;
  canvas.DrawTextBaseline(theme.fontSemiBold, px, Vec2(field.x + 22 * s, f.CapBaseline(theme.fontSemiBold, px, field.Center().y)), theme.textPrimary, text);
  if (std::fmod(ui.Time(), 1.0) < 0.6) {
    const float w = canvas.MeasureText(theme.fontSemiBold, px, text), h = canvas.Fonts().CapHeight(theme.fontSemiBold, px) + 14 * s;
    canvas.FillRect(Rect(field.x + 25 * s + w, field.Center().y - h * 0.5f, 3 * s, h), theme.accent);
  }
  top += kFieldHeight + 24;

  const auto type = [&](char c) {
    if (Characters(text) < maxChars) text += c;
    upper_ = false;
  };
  const auto at = [&](int column, int row, int width) {
    return f.R(left + static_cast<float>(column) * (kKeyWidth + kGap), top + static_cast<float>(row) * (kKeyHeight + kGap),
               static_cast<float>(width) * (kKeyWidth + kGap) - kGap, kKeyHeight);
  };
  struct Wide {
    ui::WidgetId id;
    int column, width;
    const char* name;
  };
  std::vector<Wide> wide = {{SpaceId(), 0, says_ ? 2 : 4, "Space"}, {DeleteId(), 4, 2, "Delete"}, {ClearId(), 6, 2, "Clear"}, {DoneId(), 8, 2, says_ ? "Send" : "Done"}};
  if (says_) wide.insert(wide.begin() + 1, {{KeyId('?'), 2, 1, "?"}, {KeyId('!'), 3, 1, "!"}});
  const auto keyAt = [&](int row, int column) {
    const std::string_view keys = kRows[static_cast<size_t>(row)];
    return column < static_cast<int>(keys.size()) ? KeyId(keys[static_cast<size_t>(column)]) : ShiftId();
  };

  const int kLast = static_cast<int>(kRows.size()) - 1;
  for (int row = 0; row <= kLast; ++row) {
    for (int column = 0; column < kColumns; ++column) {
      const ui::WidgetId id = keyAt(row, column);
      if (id == ShiftId()) {
        if (ui::Button(ui, canvas, theme, id, at(column, row, 1), upper_ ? "abc" : "ABC", false)) upper_ = !upper_;
      } else {
        const char key = kRows[static_cast<size_t>(row)][static_cast<size_t>(column)];
        const char shown = IsLetter(key) && !upper_ ? static_cast<char>(key - 'A' + 'a') : key;
        if (ui::Button(ui, canvas, theme, id, at(column, row, 1), std::string(1, shown), false)) type(shown);
      }
      if (column == 0) ui.LinkWrap(id, ui::NavDirection::Left, keyAt(row, kColumns - 1));
      if (column == kColumns - 1) ui.LinkWrap(id, ui::NavDirection::Right, keyAt(row, 0));
      const Wide& under = *std::find_if(wide.begin(), wide.end(), [&](const Wide& w) { return column < w.column + w.width; });
      if (row == kLast) ui.LinkNav(id, ui::NavDirection::Down, under.id);
      if (row == 0) ui.LinkWrap(id, ui::NavDirection::Up, under.id);
    }
  }
  const bool erase = ui.Input().navPrevTab;
  if (ui.Input().navNextTab) upper_ = !upper_;
  sent_ = !ui.Input().startPressed.empty();  // Start presses Done from anywhere
  bool done = ui.Input().navCancel || sent_;
  for (size_t i = 0; i < wide.size(); ++i) {
    const Wide& w = wide[i];
    const bool pressed = ui::Button(ui, canvas, theme, w.id, at(w.column, kLast + 1, w.width), w.name, w.id == DoneId());
    ui.LinkNav(w.id, ui::NavDirection::Up, keyAt(kLast, w.column + (w.width - 1) / 2));
    ui.LinkWrap(w.id, ui::NavDirection::Down, keyAt(0, w.column + (w.width - 1) / 2));
    if (i > 0) ui.LinkNav(w.id, ui::NavDirection::Left, wide[i - 1].id);
    else ui.LinkWrap(w.id, ui::NavDirection::Left, DoneId());
    if (i + 1 < wide.size()) ui.LinkNav(w.id, ui::NavDirection::Right, wide[i + 1].id);
    else ui.LinkWrap(w.id, ui::NavDirection::Right, SpaceId());
    if (!pressed) continue;
    if (w.id == SpaceId()) {
      type(' ');
      upper_ = !says_;  // the next word's first letter
    } else if (w.id == DeleteId()) {
      EraseLast(text);
    } else if (w.id == ClearId()) {
      text.clear();
      upper_ = true;
    } else if (w.id == DoneId()) {
      done = sent_ = true;
    } else {
      type(w.name[0]);
    }
  }
  if (erase) EraseLast(text);
  if (done) open_ = false;
  return open_;
}

}  // namespace ssx::launcher
