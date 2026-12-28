#pragma once

#include "ssx/launcher/text_keyboard.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

// An outfit that is being made for somebody, as the app has it: the pictures they are dressed in, which can be changed for
// others, and them in it.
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
  virtual const std::string& Name() const = 0;      // whose
  virtual const std::string& GameName() const = 0;
  virtual const std::vector<Texture>& Textures() const = 0;
  virtual std::string& OutfitName() = 0;
  // Them in it, as OutfitSource::Picture has them. `row`: the texture that is looked at, or -1.
  virtual const render::CanvasImage* Picture(Vec2 screen, const Rect& area, int row) = 0;
  // What is going on, or went wrong, for a line beside them; empty for nothing.
  virtual std::string Doing() const = 0;
  // Whether the picture for the mod is being taken: then there is to be nothing on the screen but them.
  virtual bool Posing() const = 0;
  virtual void Typing(bool typing) = 0;  // letters are for the name, not for turning them
};

// Making an outfit: the pictures on the left with its name under them and Finalize outfit at the bottom, the character on
// the right. What it asks for is the launcher's to do.
class OutfitStudioScreen {
public:
  explicit OutfitStudioScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void Open();

  enum class Ask { None, Choose, Export, Reset, Finalize, Leave };
  struct Asked {
    Ask what = Ask::None;
    int row = 0;
  };
  Asked Update(ui::Context& ui, render::Canvas& canvas, StudioSource& studio);
  int Row() const { return row_; }  // the texture that was looked at last
  bool KeyboardOpen() const { return keyboard_.IsOpen(); }
  const char* AcceptName(const ui::Context& ui) const;

  static ui::WidgetId RowId(int row);
  static ui::WidgetId ExportId(int row);
  static ui::WidgetId ResetId(int row);
  static ui::WidgetId NameId();
  static ui::WidgetId FinalizeId();
  static ui::WidgetId CloseId();
  static constexpr size_t kNameMaxChars = 40;

private:
  void StopTyping(ui::Context& ui);
  ui::Theme theme_;
  int row_ = 0;
  int scroll_ = 0;  // rows
  ui::WidgetId lastFocus_ = ui::kNoWidget;
  bool focusFirst_ = true;
  ui::WidgetId editing_ = ui::kNoWidget;
  TextKeyboard keyboard_;
  bool keyboardNew_ = false;
};

}  // namespace ssx::launcher
