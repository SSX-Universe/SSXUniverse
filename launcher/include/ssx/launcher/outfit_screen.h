#pragma once

#include "ssx/launcher/launcher_screen.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <vector>

namespace ssx::launcher {

// What somebody can wear, as the app has it from their game. The launcher only shows names and pictures;
// what goes with what is the game's business.
class OutfitSource {
public:
  static constexpr int kTop = -1;  // the list all others are in
  static constexpr int kMods = -3;  // the list with what mods have, by itself: opened by a button of its own on a game's own screen
  static constexpr int kLeave = -2;  // instead of a row's id: the menu's own entry for being done
  struct Row {
    int id = 0;
    std::string name;
    bool opens = false;   // a list of its own
    bool worn = false;
    bool mod = false;     // over the game's own, a mod's or somebody else's: such a screen has those in lists of their own alone
    bool under = false;   // which one of the game's own that is over
    bool allowed = true;  // can be put on or taken off as things are
    std::string note = {};  // a word on it, beside the name
    const render::CanvasImage* picture = nullptr;
  };
  virtual ~OutfitSource() = default;
  virtual const std::string& Name() const = 0;  // whose
  virtual const std::vector<Row>& List(int id) = 0;  // good until something is pressed or another list asked for
  virtual bool Press(int id) = 0;
  virtual bool CanReset() const { return false; }
  virtual void Reset() {}  // to what they wear to begin with
  // Them in it, drawn for `area` (pixels) of a `screen` of that size, with the colours multiplied by their opacity. Null
  // while there is nothing to show yet. `row` is the one of `openList` that is looked at, or kTop.
  virtual const render::CanvasImage* Picture(Vec2 screen, const Rect& area, int openList, int row) = 0;
  virtual bool Chosen() const { return false; }  // where one is to be chosen and nothing more, whether it has been
  virtual bool Changing() const = 0;  // what was chosen last isn't on them yet

  // A screen that the character's own game has for this, drawn under and in place of the launcher's: the app draws the
  // picture and the menu, and says where it can be pressed.
  enum class Own { None, Coming, There };
  struct Spot {
    enum class Does { Row, Previous, Next, Accept, Back, Leave, Mods };  // Leave: the menu's own entry for being done, kLeave
    Does does = Does::Row;
    int row = 0;  // for Row, and the list that Mods opens
    Rect at;  // pixels
    bool shown = true;  // false for a row past either end of what is shown, which comes up when it is chosen
  };
  virtual Own OwnScreen() const { return Own::None; }
  // Draws its menu over the whole of `screen`, with `row` of `openList` chosen. Good until the next call.
  virtual const std::vector<Spot>& DrawOwn(render::Canvas& /*canvas*/, Vec2 /*screen*/, int /*openList*/, int /*row*/) {
    static const std::vector<Spot> none;
    return none;
  }
  // Whether that menu shows one row of a list at a time, to go through with left and right, and put on as it comes up.
  virtual bool OneByOne(int /*list*/) const { return false; }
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
  static ui::WidgetId ResetId();
  static ui::WidgetId OneId();  // the row that is shown, one by one

private:
  bool UpdateOwn(ui::Context& ui, render::Canvas& canvas, OutfitSource& outfits);
  void OpenList(const OutfitSource::Row& row);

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
  bool wasOwn_ = false;
  bool sure_ = false;  // reset was pressed once
  int focusedRow_ = OutfitSource::kTop;
  int chosenRow_ = OutfitSource::kTop;  // one by one
  int wornBefore_ = OutfitSource::kTop;  // to go back to
  size_t over_ = 0;                      // how many of open_ were open before the list that came over them; 0 for none
  int underneath_ = OutfitSource::kTop;  // and what was worn then
  int wasOn_ = OutfitSource::kTop;       // and which row had the focus
};

}  // namespace ssx::launcher
