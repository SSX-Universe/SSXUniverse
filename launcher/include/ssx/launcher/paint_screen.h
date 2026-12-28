#pragma once

#include "ssx/launcher/outfit_studio.h"
#include "ssx/launcher/paint_sheet.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <vector>

namespace ssx::launcher {

// Painting on one of the Outfit Studio's pictures: the tools and the layers on the left, the picture in the middle, and the
// character on the right with it on. The colour is a button that opens the wheel and what else picks one, over the picture. The mouse paints right on the picture; with a controller or the keys, Accept on it takes hold of a
// pen that the stick or the arrows move, until Back.
class PaintScreen {
public:
  explicit PaintScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void Open();

  enum class Ask { None, OpenImage, ExportImage, SaveImage, Leave };
  Ask Update(ui::Context& ui, render::Canvas& canvas, StudioSource& studio);
  bool HoldsPen() const { return pen_; }
  bool PicksColour() const { return colours_; }
  bool OnPicture(const ui::Context& ui) const { return ui.FocusedId() == PictureId(); }

  enum class Tool { Brush, Eraser, Fill, Pick, Count };
  static ui::WidgetId ToolId(Tool tool);
  static ui::WidgetId PictureId();
  static ui::WidgetId OpenId();
  static ui::WidgetId SaveId();
  static ui::WidgetId ColourId();
  static ui::WidgetId LayerId(int index);  // from the lowest

private:
  struct View;
  PaintSheet::Rgb Colour() const;
  void SetColour(const PaintSheet::Rgb& colour);
  bool ShadeRow(ui::Context& ui, render::Canvas& canvas, ui::WidgetId id, const Rect& rect, const char* label, int& value, int most, int step, int stops, Color (*at)(const PaintScreen&, float));
  void Press(PaintSheet& sheet, Vec2 at);
  void Drag(PaintSheet& sheet, Vec2 at);
  void ZoomBy(float times, Vec2 around);
  struct Names;  // of the button that is pointed at, which has only a picture on it
  using Rows = std::vector<std::vector<ui::WidgetId>>;  // what is beside and under what, for a controller
  void DrawLayers(ui::Context& ui, render::Canvas& canvas, PaintSheet& sheet, Names& names, float top, float bottom, float k, Rows& rows);
  void DrawColours(ui::Context& ui, render::Canvas& canvas);

  ui::Theme theme_;
  Tool tool_ = Tool::Brush;
  int width_ = 30, opacity_ = 100;          // of a hundred
  int hue_ = 0, strength_ = 85, light_ = 90;  // degrees, and of a hundred
  bool shaped_ = true;  // the picture is shown as wide and as long as it is on a board (StudioSource::SheetShape)
  float stretch_ = 1.0f;  // so how much wider than high a pixel is
  float zoom_ = 1.0f;
  Vec2 middle_{0.5f, 0.5f};  // of the picture, in the middle of the view
  bool focusFirst_ = true;
  bool pen_ = false, penNew_ = false, penDown_ = false;
  Vec2 penAt_{0.5f, 0.5f};  // of the picture
  Vec2 last_;               // where the stroke has got to, in the picture's pixels
  bool colours_ = false;    // the wheel is open
  Rect coloursAt_;          // where it is, in pixels
  int layerScroll_ = 0;     // how many of the uppermost are out of sight
  int layersSeen_ = 0, activeSeen_ = -1;  // when they were last drawn
  ui::WidgetId lastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
