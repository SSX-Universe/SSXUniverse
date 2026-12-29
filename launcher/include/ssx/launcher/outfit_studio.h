#pragma once

#include "ssx/launcher/text_keyboard.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

class PaintSheet;

// An outfit that is being made for somebody, as the app has it: the pictures they are dressed in, which can be changed for
// others, and them in it. Or a board, for a type of them: then what is said here of them is that board.
class StudioSource {
public:
  struct Texture {
    std::string name;  // what of them it is
    std::string note;  // where its picture is from, or what is wrong with it
    const render::CanvasImage* picture = nullptr;
    bool changed = false;  // not the game's own
    bool wrong = false;
    bool own = false;      // the player has a file for it
  };
  virtual ~StudioSource() = default;
  virtual bool IsBoard() const = 0;
  const char* Thing() const { return IsBoard() ? "board" : HasClothes() ? "piece" : "outfit"; }
  virtual const std::string& Name() const = 0;      // whose, or the type
  virtual const std::string& GameName() const = 0;
  virtual const std::vector<Texture>& Textures() const = 0;
  virtual std::string& OutfitName() = 0;
  virtual bool HasClothes() const = 0;  // whether one piece of what they wear is painted, which is chosen first
  bool NeedsPiece() const { return HasClothes() && !HasPiece(); }
  virtual bool HasPiece() const = 0;
  // Then what is made can go into a mod that is there already: the names of those there are, after one for a new mod, and which.
  virtual const std::vector<std::string>& Mods() const = 0;
  virtual int& Into() = 0;
  // Such a piece can have a picture for the lists of clothes: the player's, or null for that of the piece it is painted over.
  virtual const render::CanvasImage* Icon() const = 0;
  virtual void CaptureIcon() = 0;  // makes it from the piece as they stand
  virtual void RemoveIcon() = 0;
  virtual bool Changed() const = 0;     // whether it is any other than what they wear anyway
  // Them in it, as OutfitSource::Picture has them. `row`: the texture that is looked at, or -1.
  // `shownAt`: where on the screen that goes, if it isn't at `area`.
  virtual const render::CanvasImage* Picture(Vec2 screen, const Rect& area, int row, const Rect* shownAt = nullptr) = 0;
  // What is going on, or went wrong, for a line beside them; empty for nothing.
  virtual std::string Doing() const = 0;
  // Whether the picture for the mod is being taken: then there is to be nothing on the screen but them.
  virtual bool Posing() const = 0;
  virtual void Typing(bool typing) = 0;  // letters are for the name, not for turning them

  // One of the pictures being painted on (PaintScreen). They have it on as it is, saved or not.
  virtual PaintSheet* Sheet() = 0;  // null while none is
  virtual int SheetRow() const = 0;
  virtual std::string SheetName() const = 0;
  virtual const render::CanvasImage* SheetPicture() = 0;  // in the brightness they have it in
  // How much wider than high all of it is as it lies on them, or 0 where it has no one shape, as on somebody's clothes.
  virtual float SheetShape() const = 0;
  virtual bool SaveSheet() = 0;     // as the player's own for that texture; false if it can't be written
  virtual void CloseSheet() = 0;    // what isn't saved is gone
  virtual std::string Problem() const = 0;  // what went wrong, or nothing
  // What moves the pen without a mouse: the left stick, the directions or the arrows, and what is held to paint.
  struct Pen {
    Vec2 move;  // each way up to 1
    bool held = false;
  };
  virtual Pen ReadPen() const = 0;
  virtual void HoldPen(bool holds) = 0;  // then the shoulder buttons are for the picture, not for them
};

// Making an outfit: the pictures on the left with its name under them and Finalize outfit at the bottom, the character on
// the right. What it asks for is the launcher's to do.
class OutfitStudioScreen {
public:
  explicit OutfitStudioScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void Open();

  enum class Ask { None, Choose, Export, Reset, Clothes, PickIcon, Finalize, Leave };
  struct Asked {
    Ask what = Ask::None;
    int row = 0;
  };
  Asked Update(ui::Context& ui, render::Canvas& canvas, StudioSource& studio);
  int Row() const { return row_; }  // the texture that was looked at last
  static constexpr int kIconRow = -1;  // stands for a piece's icon where a picture is picked for one of them
  int PictureRow() const { return onIcon_ ? kIconRow : row_; }  // what a picture that is dropped here is for
  bool KeyboardOpen() const { return keyboard_.IsOpen(); }
  const char* AcceptName(const ui::Context& ui) const;

  static ui::WidgetId RowId(int row);
  static ui::WidgetId ExportId(int row);
  static ui::WidgetId ResetId(int row);
  static ui::WidgetId ClothesId();
  static ui::WidgetId PickIconId();
  static ui::WidgetId CaptureIconId();
  static ui::WidgetId RemoveIconId();
  static ui::WidgetId NameId();
  static ui::WidgetId IntoId();
  static ui::WidgetId FinalizeId();
  static ui::WidgetId CloseId();
  static constexpr size_t kNameMaxChars = 40;

private:
  void StopTyping(ui::Context& ui);
  ui::Theme theme_;
  int row_ = 0;
  int scroll_ = 0;  // rows
  bool onIcon_ = false;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
  bool focusFirst_ = true;
  ui::WidgetId editing_ = ui::kNoWidget;
  TextKeyboard keyboard_;
  bool keyboardNew_ = false;
};

}  // namespace ssx::launcher
