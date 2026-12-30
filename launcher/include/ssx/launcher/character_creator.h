#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/launcher/text_keyboard.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <vector>

namespace ssx::launcher {

// A character that is being put together from pieces of the games' riders, as the app has it (docs/plans/character-creator.md).
class CreatorSource {
public:
  // One of the riders that they are made of: the first is whose body they have, the others give a piece.
  struct Piece {
    std::string name;     // what of them it is
    std::string riderId;  // LobbyCharacter::contentId; empty for the body's own
  };
  struct Measure {
    std::string name;
    int percent = 100, least = 100, most = 100;
  };
  virtual ~CreatorSource() = default;
  virtual std::string& CharacterName() = 0;
  virtual const std::vector<Piece>& Pieces() const = 0;
  virtual void SetPiece(int piece, const std::string& riderId) = 0;  // empty for the body's own, which the first can't be
  virtual const std::vector<Measure>& Measures() const = 0;
  virtual void SetMeasure(int measure, int percent) = 0;
  virtual bool Changed() const = 0;  // since it was saved
  // Them, as OutfitSource::Picture has them.
  virtual const render::CanvasImage* Picture(Vec2 screen, const Rect& area) = 0;
  virtual std::string Doing() const = 0;  // what is going on, or went wrong; empty for nothing
  virtual void Typing(bool typing) = 0;   // letters are for the name, not for turning them
};

// Making a character: whose pieces they have and how they are built on the left, with their name under it, and them on the right. A
// piece opens a list of every game's riders in the same place, where whoever is pressed is put on them at once.
class CharacterCreatorScreen {
public:
  explicit CharacterCreatorScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void Open();

  enum class Ask { None, Dress, Paint, Save, Leave };  // Dress: what the rider of a piece wears; Paint: a texture of that
  struct Asked {
    Ask what = Ask::None;
    int piece = 0;
  };
  Asked Update(ui::Context& ui, render::Canvas& canvas, CreatorSource& creator, const LobbyContent& content);
  int Piece() const { return piece_; }  // that was looked at last
  bool KeyboardOpen() const { return keyboard_.IsOpen(); }

  static ui::WidgetId TabId(int tab);  // 0 the pieces, 1 the build
  static ui::WidgetId PieceId(int piece);
  static ui::WidgetId DressId(int piece);
  static ui::WidgetId PaintId(int piece);
  static ui::WidgetId MeasureId(int measure);
  static ui::WidgetId GameId(int game);
  static ui::WidgetId RiderId(int index);  // in the list that is open: 0 is the body's own where there is that
  static ui::WidgetId DoneId();
  static ui::WidgetId NameId();
  static ui::WidgetId SaveId();
  static ui::WidgetId CloseId();
  static constexpr size_t kNameMaxChars = 24;

private:
  struct Frame;
  void StopTyping(ui::Context& ui);
  void OpenRiders(int piece, const CreatorSource& creator, const LobbyContent& content);
  void CloseRiders();
  void DrawRiders(const Frame& f, CreatorSource& creator, const LobbyContent& content);
  void DrawPieces(const Frame& f, CreatorSource& creator, const LobbyContent& content, Asked& asked);
  void DrawMeasures(const Frame& f, CreatorSource& creator);
  void DrawRow(const Frame& f, float y, float width, float hot, bool chosen, const std::string& image, const std::string& name, const std::string& note);

  ui::Theme theme_;
  int tab_ = 0;
  int piece_ = 0;
  bool picking_ = false;  // a rider for piece_
  int game_ = 0;          // of the riders that are listed
  int scroll_ = 0;        // of them, in rows
  ui::WidgetId focusNext_ = ui::kNoWidget, lastFocus_ = ui::kNoWidget;
  ui::WidgetId editing_ = ui::kNoWidget;
  TextKeyboard keyboard_;
  bool keyboardNew_ = false;
};

}  // namespace ssx::launcher
