#pragma once

// Launcher styles: a folder with style.xml and the pictures, letters and sounds it names. A game's importer may write one
// into its art folder (install::kArtStyleDir) from the player's own disc, and players can make their own; the launcher
// reads either as plain data and names no game. The format is written down in docs/launcher-styles.md. What a style leaves
// out comes from the launcher's own look, and what can't be used is skipped with a warning, so that a style can never stop
// the launcher.
#include "ssx/render/font_atlas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <optional>
#include <string>

namespace ssx::launcher {

inline constexpr const char* kDefaultStyle = "default";
// The style of the game launched last (Settings::lastGame); the launcher's own while that has none.
inline constexpr const char* kLastGameStyle = "last_game";

inline constexpr const char* kStyleFile = "style.xml";
// Before the folder's name in the id of a player's own style (Settings::launcherStyle); a game's style has the game's id.
inline constexpr const char* kOwnStylePrefix = "styles/";

// The style's name (its folder's if it gives none), or empty when `dir` holds no readable style.
std::string ReadStyleName(const std::string& dir);

// What the files of `dir` were like when last changed: another number means that the style has to be read again. 0 when
// there is no style.
u64 StyleStamp(const std::string& dir);

struct LoadedStyle {
  ui::Theme theme;
  render::FontId font = render::kInvalidFont;  // its own letters, if it has any
};
// `base` with the style in `dir` applied, or nothing if its file can't be read. Letters the style's font lacks come from
// the base's fonts. `font` is that of an earlier reading, whose place the letters take.
std::optional<LoadedStyle> LoadStyle(const std::string& dir, const ui::Theme& base, render::FontAtlas& fonts,
                                     render::FontId font = render::kInvalidFont);

struct StyleSound {
  std::string file;  // its path, or empty
  float gain = 1.0f;
};
struct StyleSounds {
  StyleSound cues[static_cast<int>(ui::Cue::Count)];
  StyleSound music;
};
StyleSounds ReadStyleSounds(const std::string& dir);

}  // namespace ssx::launcher
