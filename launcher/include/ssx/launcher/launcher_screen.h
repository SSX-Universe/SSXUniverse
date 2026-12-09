#pragma once

#include "ssx/launcher/game_catalog.h"
#include "ssx/render/canvas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <vector>

namespace ssx::launcher {

enum class LauncherAction { None, Quit, OpenSettings, Play, Install };

struct LauncherResult {
  LauncherAction action = LauncherAction::None;
  int entryIndex = -1;  // the selected entry for Play and Install
};

// The main launcher screen. Layout (all in a 1080-unit-high virtual space, scaled to the window):
//   left          game selection bar (text for now, icons later), SSX Online at the bottom
//   top right     settings and close buttons
//   middle right  logo of the selected entry (text placeholder)
//   bottom right  Play / Install button
class LauncherScreen {
public:
  LauncherScreen(std::vector<GameEntry> entries, ui::Theme theme);

  // Builds and draws one frame. Returns what the user asked for, if anything.
  LauncherResult Update(ui::Context& ui, render::Canvas& canvas);

  int Selected() const { return selected_; }
  void Select(int index);
  const std::vector<GameEntry>& Entries() const { return entries_; }
  std::vector<GameEntry>& MutableEntries() { return entries_; }

private:
  struct Frame;
  void DrawBackground(Frame& f);
  void DrawGameList(Frame& f);
  LauncherAction DrawTopRightButtons(Frame& f);
  void DrawLogo(Frame& f);
  LauncherAction DrawPlayButton(Frame& f);
  bool IconButton(Frame& f, ui::WidgetId id, const Rect& rect, bool gear);

  std::vector<GameEntry> entries_;
  ui::Theme theme_;
  int selected_ = 0;
};

}  // namespace ssx::launcher
