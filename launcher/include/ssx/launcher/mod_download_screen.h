#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/launcher/mod_downloads.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

// Download mods, opened from the Workshop's list of mods:
//   top     a bar with all games and each installed one
//   under   buttons for the kinds of mods, and at the right whose mods are shown, once there is more than one source
//   left    the mods with their pictures, the newest first
//   right   the one that is shown, its picture larger, where it is from, and Download
class ModDownloadScreen {
public:
  explicit ModDownloadScreen(ui::Theme theme) : theme_(theme) {}
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }
  // `gameId` is the one to start with; anything that isn't installed is all of them. `catalog` is every game there is, for names.
  void Open(const LobbyContent& installed, std::vector<std::pair<std::string, std::string>> catalog, const std::string& gameId);

  struct Asked {
    enum class What { None, Refresh, Download, Cancel, Show } what = What::None;
    ListedMod mod;
  };
  Asked TakeAsked() { return std::exchange(asked_, {}); }

  // What the player has of it already.
  enum class Have { No, Same, Other };
  static Have Has(const std::vector<WorkshopMod>& mods, const ListedMod& mod, std::string* version = nullptr);

  // False once the player leaves. `mods`: those they have.
  bool Update(ui::Context& ui, render::Canvas& canvas, ModDownloads& downloads, const std::vector<WorkshopMod>& mods);

  // Lets the canvas go of pictures that are. Before anything of them is drawn this frame.
  static void ForgetPictures(render::Canvas& canvas, ModPictures& pictures);

  static ui::WidgetId GameTabId(int game);  // 0: all
  static ui::WidgetId KindId(int which);    // 0: all, 1 + the ModKind
  static ui::WidgetId SourceId();
  static ui::WidgetId ItemId(int index);
  static ui::WidgetId ActionId();
  static ui::WidgetId RefreshId();
  static ui::WidgetId BackId();

private:
  std::vector<const ListedMod*> Items(const ModCatalog& catalog) const;
  std::string GameName(const std::string& id) const;
  void ShowGame(int game);
  void Reset() { item_ = scroll_ = 0; }
  ui::WidgetId AboveItems() const { return KindId(kind_ ? 1 + static_cast<int>(*kind_) : 0); }
  void DrawGames(const struct DownloadFrame& f);
  void DrawFilters(const struct DownloadFrame& f, const ModCatalog& catalog, int items);
  void DrawList(const struct DownloadFrame& f, const std::vector<const ListedMod*>& items, ModDownloads& downloads, const std::vector<WorkshopMod>& mods);
  void DrawDetails(const struct DownloadFrame& f, const ListedMod& mod, ModDownloads& downloads, const std::vector<WorkshopMod>& mods);
  void DrawPicture(const struct DownloadFrame& f, const Rect& at, const ListedMod& mod, ModPictures& pictures);

  ui::Theme theme_;
  std::vector<std::pair<std::string, std::string>> games_;    // installed, the id and the name
  std::vector<std::pair<std::string, std::string>> catalog_;  // all there are
  Asked asked_;
  int game_ = 0;  // 0 for all
  std::optional<ModKind> kind_;
  std::string source_;  // empty for all
  bool picksSource_ = false;
  int pickScroll_ = 0;
  Rect sourceAt_;
  int item_ = 0, scroll_ = 0;
  ui::WidgetId focusNext_ = ui::kNoWidget, lastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
