#pragma once

#include "ssx/launcher/outfit_studio.h"
#include "ssx/launcher/paint_sheet.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

namespace ssx::launcher {

// Painting on one of the Outfit Studio's pictures: the tools on the left, the picture in the middle, and the character on
// the right with it on. The mouse paints right on the picture; with a controller or the keys, Accept on it takes hold of a
// pen that the stick or the arrows move, until Back.
//
// Colours are shown as they are on the character in full light. The games' files have them at half of that.
class PaintScreen {
public:
  explicit PaintScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void Open();

  enum class Ask { None, OpenImage, ExportImage, SaveImage, Leave };
  Ask Update(ui::Context& ui, render::Canvas& canvas, StudioSource& studio);
  bool HoldsPen() const { return pen_; }
  bool OnPicture(const ui::Context& ui) const { return ui.FocusedId() == PictureId(); }

  enum class Tool { Brush, Eraser, Fill, Pick, Move, Count };
  static ui::WidgetId ToolId(Tool tool);
  static ui::WidgetId PictureId();
  static ui::WidgetId OpenId();
  static ui::WidgetId SaveId();

  // The colour in a file that is `shown` on somebody, and the other way round (0 to 255).
  static constexpr u8 InFile(u32 shown) { return static_cast<u8>((shown + 1) / 2); }
  static constexpr u8 Shown(u32 inFile) { return static_cast<u8>(inFile * 2 > 255 ? 255 : inFile * 2); }

private:
  struct View;
  PaintSheet::Rgb Colour() const;
  void SetColour(const PaintSheet::Rgb& colour);
  bool ShadeRow(ui::Context& ui, render::Canvas& canvas, ui::WidgetId id, const Rect& rect, const char* label, int& value, int most, int step, int stops, Color (*at)(const PaintScreen&, float));
  void Press(PaintSheet& sheet, Vec2 at);
  void Drag(PaintSheet& sheet, Vec2 at);
  void ZoomBy(float times, Vec2 around);

  ui::Theme theme_;
  Tool tool_ = Tool::Brush;
  int width_ = 30, opacity_ = 100;          // of a hundred
  int hue_ = 0, strength_ = 85, light_ = 90;  // degrees, and of a hundred
  float zoom_ = 1.0f;
  Vec2 middle_{0.5f, 0.5f};  // of the picture, in the middle of the view
  bool focusFirst_ = true;
  bool pen_ = false, penNew_ = false, penDown_ = false;
  Vec2 penAt_{0.5f, 0.5f};  // of the picture
  Vec2 last_;               // where the stroke has got to, in the picture's pixels
  bool moving_ = false;     // the picture, with the mouse
  Vec2 grabbed_;
};

}  // namespace ssx::launcher
