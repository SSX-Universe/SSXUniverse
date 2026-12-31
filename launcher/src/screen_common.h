#pragma once

// Layout and drawing shared by the launcher's screens (private to the launcher library).
#include "ssx/launcher/join_screen.h"
#include "ssx/render/button_images.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <span>
#include <string>
#include <string_view>

namespace ssx::launcher::detail {

// Virtual layout units: the screen is always 1080 units tall (divided by the UI scale).
inline constexpr float kBarWidth = 380.0f;
inline constexpr float kBarPad = 24.0f;
inline constexpr float kListTop = 64.0f;
inline constexpr float kRowHeight = 76.0f;
inline constexpr float kRowGap = 8.0f;

struct ScreenFrame {
  ui::Context& ui;
  render::Canvas& canvas;
  float s;  // pixels per virtual unit
  float W;  // virtual width
  float H;  // virtual height

  Rect R(float x, float y, float w, float h) const { return Rect(x * s, y * s, w * s, h * s); }
  // Baseline that visually centres capital letters on `centerY` (pixels).
  float CapBaseline(render::FontId font, float px, float centerY) const {
    return centerY + canvas.Fonts().CapHeight(font, px) * 0.5f;
  }
};

ScreenFrame MakeFrame(ui::Context& ui, render::Canvas& canvas);

// Somebody's connection behind their name, whose text is `px` high: its bars, none while nothing is known of it, and how long it
// is there and back (ms, below 0: not known).
struct Connection {
  int bars = 0;
  std::string ping;
  float width = 0.0f;  // with the gap before it
};
Connection ConnectionOf(render::Canvas& canvas, const ui::Theme& theme, PartyPlayer::Signal signal, int ping, float px);
void DrawConnection(render::Canvas& canvas, const ui::Theme& theme, const Connection& is, Vec2 at, float px);

// `page`: the screen holds rows or text right across it, so a style may wash its pictures out.
void DrawBackground(const ScreenFrame& f, const ui::Theme& theme, bool page = false);
// Panel down the left edge that holds the game list or the settings tabs.
void DrawSideBar(const ScreenFrame& f, const ui::Theme& theme);
// Thin divider inside the side bar at virtual y.
void DrawSideBarDivider(const ScreenFrame& f, const ui::Theme& theme, float y);

// One row of the side bar (a game, a settings tab, Back). `y` is in virtual units.
// With `image`, the image is drawn in place of the text (fitted to the row).
ui::Interaction SideBarRow(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, float y, std::string_view text,
                           bool selected, bool available = true, const render::CanvasImage* image = nullptr);

// Square icon button in the top-right corner style: `kIconSize` units, rounded.
inline constexpr float kIconSize = 56.0f;
inline constexpr float kIconMargin = 24.0f;
inline constexpr float kIconGap = 12.0f;
// Draws the button's plate and focus ring; returns the interaction so the caller can draw the
// icon (in IconColor) and act on a click.
ui::Interaction IconButtonPlate(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect, float* hot,
                                ui::InteractFlags flags = ui::InteractFlags::None);
inline Color IconColor(const ui::Theme& theme, float hot) { return theme.Ink(0.85f + 0.15f * hot); }
// An X button, as in the top-right corner of the main screen.
bool CloseButton(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& rect, ui::InteractFlags flags = ui::InteractFlags::None);

// A heading over a group of rows, with a line to the end of `width`. It takes kHeadingHeight of the list.
inline constexpr float kHeadingHeight = 62.0f;
void DrawHeading(const ScreenFrame& f, const ui::Theme& theme, float x, float y, float width, std::string_view text);

// What the buttons do on a screen, in a line of pictures and words from `x`, centred on `y` (virtual units). Those that
// don't fit in `width` go on a line under it. Accept is South and Back is East, whichever way round the player has them.
struct ButtonHint {
  render::PromptButton button = render::PromptButton::South;
  std::string word;
  render::PromptButton second = render::PromptButton::Count;  // a second one that goes with it
};
// Where the next one would go on the last line, in virtual units.
float DrawHints(const ScreenFrame& f, const ui::Theme& theme, render::ButtonImages& buttons, float x, float y, float width, Color color, std::span<const ButtonHint> hints);
// A line with a small warning sign, centred on `y` and no wider than `width`.
void DrawWarning(const ScreenFrame& f, const ui::Theme& theme, float x, float y, float width, std::string_view text);

// A picture frame: the game's picture (a portrait or course preview), whole and as large as fits, or,
// without one, a stand-in of faint stripes and the name's initial, large.
void DrawPicture(render::Canvas& c, const ui::Theme& theme, float s, Rect box, const std::string& name, const std::string& image, float initialPx);

// The text, cut short with dots at its end if it is wider than that.
std::string FitText(render::Canvas& c, render::FontId font, float px, const std::string& text, float maxWidth);

// Small dim line of text, used for notes under a settings page. Shrunk if the screen ends first.
void DrawNote(const ScreenFrame& f, const ui::Theme& theme, float x, float y, std::string_view text);

// A button that shows what is chosen and opens a list of what else there is, in virtual units. Whether it was pressed.
bool DropDownButton(const ScreenFrame& f, const ui::Theme& theme, ui::WidgetId id, const Rect& at, std::string_view label, std::string_view value, bool open);

// The list of an open one, under its button. Draw it last, with everything behind it inert
// (ui::Context::SetInteractionEnabled). Every entry of the list needs an id of its own.
struct DropDownPick {
  bool close = false;
  int entry = -1;  // -1 if it was left as it was
};
DropDownPick DropDownList(const ScreenFrame& f, const ui::Theme& theme, const Rect& button, std::span<const std::string> names, int chosen, ui::WidgetId (*entryId)(int));
// The same for a list that can be long: as many entries as there is room for from `top` down (units of the layout), over the
// button if need be, and the others by scrolling. `scroll` is the first that is shown.
DropDownPick LongDropDownList(const ScreenFrame& f, const ui::Theme& theme, const Rect& button, float top, std::span<const std::string> names, int chosen, ui::WidgetId (*entryId)(int), int& scroll);

}  // namespace ssx::launcher::detail
