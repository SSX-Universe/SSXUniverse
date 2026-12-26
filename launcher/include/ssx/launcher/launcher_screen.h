#pragma once

#include "ssx/launcher/game_catalog.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>
#include <utility>
#include <vector>

namespace ssx::launcher {

enum class LauncherAction { None, Quit, OpenSettings, OpenDiscord, OpenMemoryCards, Play, Install };

// The project's Discord server.
inline constexpr const char* kDiscordLink = "https://discord.gg/vxpH7uenwR";

struct LauncherResult {
  LauncherAction action = LauncherAction::None;
  int entryIndex = -1;  // the selected entry for Play and Install
};

// The main launcher screen. Layout (all in a 1080-unit-high virtual space, scaled to the window):
//   left          game selection bar (text for now, icons later), SSX Online at the bottom
//   top right     Discord, memory cards, settings and close buttons
//   middle right  logo of the selected entry (text placeholder)
//   bottom right  Play / Install button
class LauncherScreen {
public:
  LauncherScreen(std::vector<GameEntry> entries, ui::Theme theme);
  void SetTheme(const ui::Theme& theme) { theme_ = theme; }

  // Builds and draws one frame. Returns what the user asked for, if anything.
  LauncherResult Update(ui::Context& ui, render::Canvas& canvas);

  int Selected() const { return selected_; }
  // The entry the player is on: the one the mouse rests on, else the selected one.
  int LookedAt() const { return hovered_ >= 0 && hovered_ < static_cast<int>(entries_.size()) ? hovered_ : selected_; }
  void Select(int index);
  const std::vector<GameEntry>& Entries() const { return entries_; }
  std::vector<GameEntry>& MutableEntries() { return entries_; }

  // Whether games whose work hasn't begun (GameEntry::started) are listed. They start listed.
  void SetShowUnstarted(bool show);
  bool ShowsUnstarted() const { return showUnstarted_; }

  static ui::WidgetId RowId(int index) { return ui::HashId("row", index); }
  static ui::WidgetId PlayId() { return ui::HashId("play"); }
  // Where Play or Install was last pressed, the button or the game's own row, for the focus to go back to.
  ui::WidgetId PressedId() const { return pressedRow_ ? RowId(selected_) : PlayId(); }
  // What Accept does to the selected entry ("Play"), or empty if there is nothing to do with it now.
  std::string AcceptName() const;
  // Where the list ends, in virtual units.
  float ListBottom() const { return listBottom_; }

private:
  struct Frame;
  void DrawBackground(Frame& f);
  bool DrawGameList(Frame& f);  // whether the selected game's row was pressed with keys or a controller
  void LinkButtons(Frame& f);
  LauncherAction DrawTopRightButtons(Frame& f);
  void DrawLogo(Frame& f);
  void DrawNotice(Frame& f);
  LauncherAction DrawPlayButton(Frame& f);
  bool DiscordButton(Frame& f, ui::WidgetId id, const Rect& rect);
  bool MemoryCardButton(Frame& f, ui::WidgetId id, const Rect& rect);
  bool IconButton(Frame& f, ui::WidgetId id, const Rect& rect, bool gear);

  std::vector<GameEntry> entries_;
  ui::Theme theme_;
  int selected_ = 0;
  int hovered_ = -1;  // the row under the mouse, or -1
  std::vector<std::pair<size_t, GameEntry>> hidden_;  // the entries left out, with their places in the full list
  bool showUnstarted_ = true;
  bool pressedRow_ = false;
  float listBottom_ = 0.0f;
  bool refocus_ = false;  // the rows moved: put the focus back on the selected one
};

}  // namespace ssx::launcher
