#pragma once

#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <string_view>

namespace ssx::launcher {

// Letters to type with a controller, over the screen that asked for them. For names: letters, digits, space and - _ .
// For something to say: with ' , . ? and ! as well, and Send in place of Done.
class TextKeyboard {
public:
  void Open(const std::string& text, bool says = false) { open_ = focus_ = true, upper_ = text.empty(), says_ = says, sent_ = false; }
  bool IsOpen() const { return open_; }
  bool Sent() const { return sent_; }  // it was closed with Done or Start, not Back

  // Draws it and types into `text`. False once the player is done, which Back and Start are as well.
  // Draw it last, with everything behind it inert (ui::Context::SetInteractionEnabled).
  bool Update(ui::Context& ui, render::Canvas& canvas, const ui::Theme& theme, std::string_view title, std::string& text, size_t maxChars);

  static ui::WidgetId KeyId(char key);  // by the capital letter
  static ui::WidgetId ShiftId();
  static ui::WidgetId SpaceId();
  static ui::WidgetId DeleteId();
  static ui::WidgetId ClearId();
  static ui::WidgetId DoneId();

private:
  bool open_ = false;
  bool focus_ = false;  // the first letter on the next frame
  bool says_ = false, sent_ = false;
  bool upper_ = true;   // capitals; one letter long, as names begin with one
};

}  // namespace ssx::launcher
