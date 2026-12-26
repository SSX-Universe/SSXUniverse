#pragma once

// Memory cards: the players' saves for each game, shown as the PlayStation 2's own browser showed a card (its icons
// turning in a grid, the chosen save's title and size), with Copy to the other card and Delete. Gamepad first.
//
// The launcher names no game and reads no save format: the app gathers the games' cards (app/src/memory_cards.cpp) and
// passes them in as data; this screen only draws them and copies or removes whole save folders.
#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/render/button_images.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <array>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace ssx::launcher {

// A save's icon as a small model: three corners to a triangle, y down, about -1 to 1, with one picture.
struct SaveIconModel {
  struct Corner {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float u = 0.0f, v = 0.0f;
    Color color;
  };
  // How much of a shape there is over time: (seconds, weight), a straight line between two.
  struct Move {
    u32 shape = 0;
    std::vector<std::array<float, 2>> keys;
  };
  std::vector<Corner> corners;
  Image texture;
  // What it moves between, a place for every corner in each, and how; empty for one that keeps its shape.
  std::vector<std::vector<std::array<float, 3>>> shapes;
  std::vector<Move> moves;
  float seconds = 0.0f;  // after which it starts again

  // Where its corners are `time` seconds in.
  std::vector<std::array<float, 3>> At(double time) const;
};

struct SavedGame {
  std::string path;   // the save's folder
  std::string folder; // its name on the card
  std::string title;  // "\n" between two lines
  u64 bytes = 0;
  i64 modifiedUnix = 0;
  std::array<Color, 4> background{};  // behind its icon: top left, top right, bottom left, bottom right
  std::shared_ptr<const SaveIconModel> icon;  // null: a plain card is drawn
  std::shared_ptr<const SaveIconModel> copyIcon, deleteIcon;  // for copying and deleting; null: the usual one
};

struct SaveCard {
  std::string name;  // "Memory Card (PS2) 1"
  std::string path;  // its folder (may not exist yet: an empty card)
  u64 freeBytes = 0;  // room left on the drive the card is kept on (the cards themselves have no limit); 0 = not shown
  std::vector<SavedGame> saves;
};

struct SaveShelf {
  std::string gameName;
  std::vector<SaveCard> cards;
};

class MemoryCardScreen {
public:
  explicit MemoryCardScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  // The player's choice of button pictures; without one the PS2 controller's marks are drawn. They have to outlive it.
  void SetButtons(render::ButtonImages* buttons) { buttons_ = buttons; }
  void Open(std::vector<SaveShelf> shelves);
  // After a copy or delete, the app reads the cards again and gives them back here; what was looked at stays.
  void SetShelves(std::vector<SaveShelf> shelves);

  enum class Result { None, Leave, Changed };
  Result Update(ui::Context& ui, render::Canvas& canvas);

  static ui::WidgetId SaveId(int index);
  static ui::WidgetId CardId(int shelf, int card);
  static ui::WidgetId CloseId();  // the X, for the mouse and fingers
  static ui::WidgetId ActionId(int action);  // 0 copy, 1 delete, 2 back; in a question 0 is the safe answer

  // Whole-folder operations, also for tests. Copy refuses to put a save onto itself.
  static bool CopySave(const SavedGame& save, const SaveCard& to);
  static bool DeleteSave(const SavedGame& save);

private:
  enum class Mode { Browse, Actions, ConfirmDelete, ConfirmCopy, Working, Message };
  // A save's icon as a picture, `angle` round and `time` seconds into its movement; angle 0 is one that stands still.
  const render::CanvasImage* IconPicture(render::Canvas& canvas, const SavedGame& save, const SaveIconModel* model, float angle, double time);
  void DrawIcon(render::Canvas& canvas, const render::CanvasImage* picture, Vec2 centre, float size, float alpha) const;
  void StartWork(const SavedGame& save, bool copying, double now);
  const SaveCard* Card() const;
  const SavedGame* Selected() const;
  void ShowCard(int shelf, int card);
  int OtherCard() const;  // the card a copy goes to, or -1

  ui::Theme theme_;
  render::ButtonImages* buttons_ = nullptr;
  std::vector<SaveShelf> shelves_;
  int shelf_ = 0, card_ = 0, selected_ = 0;
  Mode mode_ = Mode::Browse;
  bool focusNext_ = true;
  int scroll_ = 0;  // of the saves, in virtual units
  ui::WidgetId lastFocus_ = ui::kNoWidget;  // what they last scrolled to
  std::string message_;
  // What was copied or deleted last. The files are done with at once; Working only shows it.
  SavedGame acting_;
  bool copying_ = false;
  bool gone_ = false;  // it is deleted: only its name is left
  double started_ = 0.0;
  std::unordered_set<std::string> stillIcons_;  // drawn already, and kept by the canvas
};

}  // namespace ssx::launcher
