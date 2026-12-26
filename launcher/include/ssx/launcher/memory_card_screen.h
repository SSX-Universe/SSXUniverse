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
  std::vector<Corner> corners;
  Image texture;
};

struct SavedGame {
  std::string path;   // the save's folder
  std::string folder; // its name on the card
  std::string title;  // "\n" between two lines
  u64 bytes = 0;
  i64 modifiedUnix = 0;
  std::array<Color, 4> background{};  // behind its icon: top left, top right, bottom left, bottom right
  std::shared_ptr<const SaveIconModel> icon;  // null: a plain card is drawn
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
  static ui::WidgetId ActionId(int action);  // 0 copy, 1 delete, 2 back; in a question 0 is the safe answer

  // Whole-folder operations, also for tests. Copy refuses to put a save onto itself.
  static bool CopySave(const SavedGame& save, const SaveCard& to);
  static bool DeleteSave(const SavedGame& save);

private:
  enum class Mode { Browse, Actions, ConfirmDelete, ConfirmCopy, Message };
  void DrawIcon(render::Canvas& canvas, const SavedGame& save, Vec2 centre, float size, float angle, float alpha);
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
  std::unordered_set<std::string> stillIcons_;  // drawn already, and kept by the canvas
};

}  // namespace ssx::launcher
