#pragma once

#include "ssx/launcher/launcher_screen.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <vector>

namespace ssx::launcher {

// What somebody can wear, as the app has it from their game. The launcher only shows names, pictures and how full the
// outfit is; what goes with what is the game's business.
class OutfitSource {
public:
  static constexpr int kTop = -1;  // the list all others are in
  struct Row {
    int id = 0;
    std::string name;
    bool opens = false;   // a list of its own
    bool worn = false;
    bool allowed = true;  // can be put on or taken off as things are
    float takes = 0.0f;   // how much fuller the outfit would be for it, below 0 for less full
    const render::CanvasImage* picture = nullptr;
  };
  virtual ~OutfitSource() = default;
  virtual const std::string& Name() const = 0;  // whose
  virtual const std::vector<Row>& List(int id) = 0;  // good until something is pressed or another list asked for
  virtual bool Press(int id) = 0;
  virtual float Fullness() const = 0;  // 0 to 1, below 0 where there is no limit
  // Them in it, drawn for `area` (pixels) of a `screen` of that size, with the colours multiplied by their opacity. Null
  // while there is nothing to show yet.
  virtual const render::CanvasImage* Picture(Vec2 screen, const Rect& area, int openList) = 0;
  virtual bool Changing() const = 0;  // what was chosen last isn't on them yet
};

// Choosing an outfit: the lists on the left, the character on the right. Accept opens a list, or puts something on or
// takes it off; Back leads out of the list, then out of the screen.
class OutfitScreen {
public:
  explicit OutfitScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void Open();  // at the top list
  // False once it is left.
  bool Update(ui::Context& ui, render::Canvas& canvas, OutfitSource& outfits);

  static ui::WidgetId RowId(int id);
  static ui::WidgetId CloseId();

private:
  struct Opened {
    int id;
    std::string name;
  };
  ui::Theme theme_;
  std::vector<Opened> open_;  // from the top list in
  ui::WidgetId focusNext_ = ui::kNoWidget;
  bool focusFirst_ = true;
  int scroll_ = 0;  // virtual units
  ui::WidgetId lastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
