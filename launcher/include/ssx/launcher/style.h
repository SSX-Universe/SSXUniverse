#pragma once

// Launcher styles: a look taken from an installed game. A game's importer may write one into its art folder
// (install::kArtStyleDir) from the player's own disc; the launcher reads it as plain data and names no game.
//
// style.cfg holds `key = value` lines. Unknown keys and unusable values are skipped, so a style can never stop the
// launcher. Colours are RRGGBB or RRGGBBAA:
//   name, accent, accent_text, text, text_dim, ink, bar, bar_text, bar_text_dim, page, panel, menu_bar, menu_page,
//   focus_fill, focus_text, roundness
//   gradient = <0..1> <colour>                                a stop of the background's left-to-right fade
//   picture  = <file> <colour> <x> <y> <w> <h> [right] [bottom] [front]
//   fill     = <colour> <x> <y> <w> <h> [right] [bottom] [front]
//   snow     = <file> <count> <size> <0..1> [<min seconds> <max seconds>]  (with the seconds, the flakes cross the
//              picture from left to right in that time, spinning, instead of falling)
//   font     = <file> <cap height> <baseline> <size> <width>  a sheet of letters (coverage in alpha); size and width are
//                                                             relative to the launcher's own font
//   sound    = <move|change|accept|back> <file> <gain>         a WAV file (16-bit PCM) for that press in the menus
//   music    = <file> <gain>                                  one to loop while no game is running
//   glyph    = <code> <x> <y> <w> <h> <x offset> <y offset> <advance>
#include "ssx/render/font_atlas.h"
#include "ssx/ui/context.h"
#include "ssx/ui/theme.h"

#include <string>

namespace ssx::launcher {

inline constexpr const char* kDefaultStyle = "default";

// The style's name, or empty when `dir` holds none.
std::string ReadStyleName(const std::string& dir);

// `base` with the style in `dir` applied. Letters the style's font lacks come from the base's fonts.
ui::Theme LoadStyle(const std::string& dir, const ui::Theme& base, render::FontAtlas& fonts);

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
