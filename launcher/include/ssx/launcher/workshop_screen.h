#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

enum class WorkshopPage { Mods, Outfits, Boards, Characters, Music, Levels, Textures, Count };
// How many of them have a tab: Music, Levels and Textures are hidden for the time being (the owner's decision).
inline constexpr int kWorkshopPages = static_cast<int>(WorkshopPage::Characters) + 1;

// The Workshop, opened from the main menu:
//   top      a bar with its pages: the list of all mods, the Outfit Studio, the Board Studio and the characters the player made
//   under it a bar with every installed game; not over the characters, who are made of all of them
//   left     on the list, that game's mods in the order they are used in, which dragging one by its grip changes (a
//            controller picks it up there, left of the mod), with buttons over them that leave some out; in the
//            Outfit Studio the game's riders, for whom one can be made, and in the Board Studio the types of boards
//            it has. Mods are only on the list (the owner's decision)
//   right    whatever has the focus, and what can be done with it
//   bottom   on the list of all mods Download mods and Import mods, then the Mods folder and Back
class WorkshopScreen {
public:
  explicit WorkshopScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  void SetContent(LobbyContent content);  // the installed games with their riders
  const LobbyContent& Content() const { return content_; }
  // What the types of boards look like, by their content ids; kept by the app for as long as the Workshop is open. Null for none.
  void SetBoardPictures(const std::map<std::string, render::CanvasImage>* pictures) { boardPictures_ = pictures; }
  void SetMods(std::vector<WorkshopMod> mods);  // the one that is shown stays, wherever it is now
  void Show(const std::string& gameId, const std::string& modId);  // in the list of all
  void ShowCharacter(const std::string& contentId);  // of the player's own, on their page
  void SetNote(std::string note) { note_ = std::move(note); }  // in place of the line under the list, while something is done
  const std::vector<WorkshopMod>& Mods() const { return mods_; }  // in the order they are used in, a later one winning

  void Open(const std::string& gameId, WorkshopPage page = WorkshopPage::Mods);

  enum class Ask { None, Download, Import, OpenFolder, Dress, Changed, Remove, MakeCharacter, RemoveCharacter };  // MakeCharacter: `id` again, or a new one
  struct Asked {
    Ask what = Ask::None;
    std::string id;      // of the mod, or the content id of the rider or the type of board
    std::string gameId;  // of the mod
    std::string file;    // Remove: the zip; OpenFolder: a mod that is a folder, or empty for all the mods'
  };
  Asked TakeAsked() { return std::exchange(asked_, {}); }

  // False once the player leaves.
  bool Update(ui::Context& ui, render::Canvas& canvas);

  static constexpr const char* kPictures = "workshop-mods";  // what the canvas keeps mods' pictures under, as a folder

  static ui::WidgetId TabId(WorkshopPage page);
  static ui::WidgetId ItemId(int index);
  static ui::WidgetId GripId(int index);  // what a mod of the list is dragged by
  static ui::WidgetId GameTabId(int game);
  static ui::WidgetId FilterId(int which);  // over them: 0 for all, 1 + the ModKind, and after those On and Off
  static ui::WidgetId DownloadId();  // on the list of all mods
  static ui::WidgetId ImportId();    // beside it
  static ui::WidgetId BackId();
  WorkshopPage Page() const { return page_; }
  std::string GameId() const;
  ui::WidgetId FocusItem() const { return ItemId(item_); }  // the one that is shown
  bool Carrying() const { return !carried_.empty(); }  // a mod is being moved to another place in the list
  bool Dragging() const { return Carrying() && byPointer_; }
  bool OnGrip(const ui::Context& ui) const;
  bool OnMod(const ui::Context& ui) const;  // whether there is one to pick up
  // What pressing the thing with the focus does, for the hints under the page.
  const char* AcceptName(const ui::Context& ui) const;

private:
  struct Item {
    int mod = -1;                             // index into mods_, or
    int place = 0;                            // of a mod: which it is of its game's, those left out counted too
    const LobbyCharacter* rider = nullptr;    // one of the game's, or
    const LobbyBoard* board = nullptr;        // a type of its boards, or
    bool fresh = false;                       // a character that isn't there yet; the others are a `rider`
    const std::string& Name() const { return fresh ? kNew : rider ? rider->name : board->name; }
    const std::string& ContentId() const { return fresh ? kNone : rider ? rider->contentId : board->contentId; }
    static inline const std::string kNew = "New character", kNone;
  };
  std::vector<Item> Items() const;
  void Relate() { relations_ = relating_.Of(mods_); }  // after any change to the list
  bool PassesFilter(const WorkshopMod& mod) const;
  void SetFilter(std::optional<ModKind> kind, std::optional<bool> on);
  bool HasFilters() const;
  void DrawFilters(const struct WorkshopFrame& f);
  void ShowPage(WorkshopPage page);
  void Toggle(int mod);
  void MoveTo(const std::vector<Item>& items, int from, int to);
  int Carry(const struct WorkshopFrame& f, const std::vector<Item>& items, float rowHeight, int visible);
  void PickUp(const std::vector<Item>& items, int index, bool byPointer);
  void PutDown(const std::vector<Item>& items, bool keep);
  ui::WidgetId AboveItems() const;
  bool HasGames() const { return !content_.games.empty() && page_ != WorkshopPage::Characters; }  // whether their bar is there
  ui::Interaction BarTab(const struct WorkshopFrame& f, ui::WidgetId id, int index, int count, float top, float height, float px, const std::string& name, bool shown);
  void DrawTabs(const struct WorkshopFrame& f);
  void DrawGames(const struct WorkshopFrame& f);
  void DrawList(const struct WorkshopFrame& f, const std::vector<Item>& items);
  void DrawGrid(const struct WorkshopFrame& f, const std::vector<Item>& items);
  void DrawDetails(const struct WorkshopFrame& f, const std::vector<Item>& items);
  void DrawPicture(const struct WorkshopFrame& f, const Rect& at, const Item& item, bool small);
  bool DrawSwitch(const struct WorkshopFrame& f, float right, float middle, bool on, int index, ui::WidgetId slide, float hot);
  void Scroll(const struct WorkshopFrame& f, int lines, int visible, int columns, int count);

  ui::Theme theme_;
  LobbyContent content_;
  std::vector<WorkshopMod> mods_;
  ModRelating relating_;
  std::vector<ModRelations> relations_;  // of each of them
  const std::map<std::string, render::CanvasImage>* boardPictures_ = nullptr;
  Asked asked_;
  std::string note_;
  WorkshopPage page_ = WorkshopPage::Mods;
  int game_ = 0;
  int item_ = 0;
  int scroll_ = 0;  // lines
  std::optional<ModKind> kind_;     // of the list only mods of this kind, or
  std::optional<bool> on_;          // only those that are on, or off
  std::vector<std::string> kept_;   // switched since then: they stay, so that a wrong press can be put right
  bool sure_ = false;      // Remove was pressed once
  std::string carried_;        // the mod that is being moved, empty for none
  bool byPointer_ = false;     // dragged, not carried with a controller
  bool fromRow_ = false;       // where the focus goes back to: its row, or its grip
  int carriedFrom_ = 0;        // where in the list it was
  float grabbed_ = 0.0f;       // how far below its top it was taken hold of
  float heldTop_ = 0.0f;       // where that has it now
  float edge_ = 0.0f;          // towards the next line that a drag past the end of the list brings into view
  ui::WidgetId focusNext_ = ui::kNoWidget;
  ui::WidgetId lastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
