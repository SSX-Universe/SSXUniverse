#pragma once

#include "ssx/platform/input.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Settings-style rows: a full-width row with the label on the left and the control on
// the right. Every row is focusable and works with gamepad, keyboard and mouse.
// Each function returns true when the value changed this frame.
namespace ssx::ui {

bool ToggleRow(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& row,
               std::string_view label, bool& value);

// Integer slider. Left/Right step by `step`; the mouse can drag the track.
bool SliderRow(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& row,
               std::string_view label, int& value, int minValue, int maxValue, int step, std::string_view suffix);

// Cycles through `options`. Left/Right or the arrows step; Accept steps forward (wrapping).
// A disabled row is drawn dimmed and cannot be focused.
bool OptionRow(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& row,
               std::string_view label, int& index, const std::vector<std::string>& options, bool enabled = true);

// Shows what is chosen, and is for opening a list of what else there is, which the caller draws (`open` while it is there).
// Returns true when activated.
bool DropDownRow(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& row, std::string_view label,
                 std::string_view value, bool open);

// A plain action row. Returns true when activated.
bool ButtonRow(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& row,
               std::string_view label, std::string_view hint = {});

// How good somebody's connection is, beside their name: three bars, of which `left` are left. It stands on the line `at`, sized
// for text of `px`, and is SignalWidth(px) wide. `empty` is the colour of the others.
void DrawSignal(render::Canvas& canvas, Vec2 at, float px, int left, const Color& empty, float alpha = 1.0f);
constexpr float SignalWidth(float px) { return px * 0.64f; }

// Vertical scroll bar for a list showing `visible` of `total` entries from `first`. Drag the
// thumb or click the track to move; mouse only (InteractFlags::NoFocus), since gamepads and
// keys scroll by moving focus. Draws nothing when everything fits. Returns true when `first` changed.
bool ScrollBar(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& track, int& first,
               int visible, int total);

// A standalone button with a centred label (dialogs). `primary` fills it with the accent.
bool Button(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& rect, std::string_view label,
            bool primary);

// Single-line text entry. Activating it (Accept or a click) starts editing: typed text goes
// in, Backspace deletes, and Enter, Esc, gamepad Back or a click elsewhere stops. While it
// edits, navigation is held back so typing never moves focus. `editing` is shared by the
// fields on a screen so only one edits at a time. At most `maxChars` characters, printable only.
// Returns true when the text changed this frame.
bool TextField(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& rect, std::string& text,
               std::string_view placeholder, size_t maxChars, WidgetId& editing);

// Read-only label and value. Not focusable.
void InfoRow(Context& ctx, render::Canvas& canvas, const Theme& theme, const Rect& row, std::string_view label,
             std::string_view value);

// Keyboard binding. Activating the row waits for the next key press; Esc, gamepad Back or
// clicking elsewhere cancels. `capturing` is shared by all bind rows on a screen so only
// one listens at a time. `mouse`: it takes the mouse's buttons and wheel too; then only Esc and
// gamepad Back cancel.
bool KeyBindRow(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& row,
                std::string_view label, platform::Key& key, WidgetId& capturing, bool mouse = false);

// The same for something on a controller. While it waits, nothing on a controller cancels, as all of it can be chosen:
// Esc or a click elsewhere does, and the screen may after a while. `name` is what `input` is called, and `picture` draws
// it, `pictureWidth` virtual units wide, into the rectangle it is given.
bool PadBindRow(Context& ctx, render::Canvas& canvas, const Theme& theme, WidgetId id, const Rect& row,
                std::string_view label, platform::PadInput& input, WidgetId& capturing, std::string_view name,
                float pictureWidth, const std::function<void(const Rect&)>& picture);

}  // namespace ssx::ui
