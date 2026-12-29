#pragma once

#include "ssx/launcher/outfit_studio.h"
#include "ssx/launcher/paint_sheet.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <vector>

namespace ssx::launcher {

// Painting on one of the Outfit Studio's pictures: the tools and the layers on the left, the picture in the middle, and the
// character on the right with it on. The colour is a button that opens the wheel and what else picks one, over the picture.
// The mouse paints right on the picture; with a controller or the keys, Accept on it takes hold of a pen that the stick or
// the arrows move, until Back. Transform moves, sizes and turns what is on a layer by a box around it, with either.
class PaintScreen {
public:
  explicit PaintScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void Open();

  enum class Ask { None, OpenImage, ExportImage, SaveImage, Leave };
  Ask Update(ui::Context& ui, render::Canvas& canvas, StudioSource& studio);
  bool HoldsPen() const { return pen_; }
  bool PicksColour() const { return colours_; }
  const char* PressDoes() const { return tool_ == Tool::Transform ? "Hold to drag" : tool_ == Tool::Pick ? "Pick" : "Paint"; }  // on the picture
  bool OnPicture(const ui::Context& ui) const { return ui.FocusedId() == PictureId(); }

  enum class Tool { Brush, Eraser, Blend, Fill, Transform, Pick };  // Pick is in what the colour opens, and only until a colour is picked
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
  void Grab(PaintSheet& sheet, Vec2 at);  // the box's part that is there
  void DragBox(PaintSheet& sheet, Vec2 at);
  void DrawBox(render::Canvas& canvas, PaintSheet& sheet, const View& view, float s) const;
  void ZoomBy(float times, Vec2 around);
  struct Names;  // of the button that is pointed at, which has only a picture on it
  using Rows = std::vector<std::vector<ui::WidgetId>>;  // what is beside and under what, for a controller
  void TransformRows(ui::Context& ui, render::Canvas& canvas, PaintSheet& sheet, Names& names, const Rect (&at)[3], float k, Rows& rows);
  void DrawLayers(ui::Context& ui, render::Canvas& canvas, PaintSheet& sheet, Names& names, float top, float bottom, float k, Rows& rows);
  void DrawColours(ui::Context& ui, render::Canvas& canvas);
  void StopPicking() { if (tool_ == Tool::Pick) tool_ = back_; }

  ui::Theme theme_;
  Tool tool_ = Tool::Brush, back_ = Tool::Brush;  // back_: the one there is again once a colour is picked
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
  // Transform's box, in the picture's pixels as they are shown: those across times stretch_.
  enum class Hold { None, Box, Edge, Turn };
  Hold hold_ = Hold::None;
  Vec2 side_;                      // which edge or corner is held: -1, 0 or 1 across and down
  Vec2 heldAt_, heldMiddle_;       // the pointer and the box's middle when it was taken
  PaintSheet::Placement held_;     // and how the layer was
  Rect seen_;                      // the part of it that is in view
  float unit_ = 1.0f;              // of those pixels, one of the screen's layout units
  int gesture_ = 0;
  bool colours_ = false;    // the wheel is open
  Rect coloursAt_;          // where it is, in pixels
  int layerScroll_ = 0;     // how many of the uppermost are out of sight
  int layersSeen_ = 0, activeSeen_ = -1;  // when they were last drawn
  ui::WidgetId lastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
