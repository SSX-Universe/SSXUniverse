#pragma once

#include "fonts.h"
#include "ssx/core/math.h"
#include "ssx/games/common/ea_font.h"
#include "ssx/online/hud.h"

#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ea {

// For the games whose race displays use EA's fonts (*.SFN) and texts (*.LOC) as they are: SSX (2000) and SSX Tricky.

// One of the game's fonts (cFont), with the choice of its letters that the ports have: drawn from their outlines
// (vector_font.h), enlarged and sharpened, or as they are on the disc. The three sheets are added to `pictures`, which it
// refers to by number; everything is in the same places of each.
class Letters {
public:
  struct Extent {
    int width = 0, height = 0;
  };

  Letters(const std::string& path, float scaleX, float scaleY, std::vector<Image>& pictures);
  bool Good() const { return !glyphs_.empty(); }
  i32 Picture() const { return picture_; }  // what is drawn refers to this one
  i32 Picture(Fonts fonts) const { return picture_ + 2 - static_cast<i32>(fonts); }
  float Height() const { return height_; }  // MaxCharHeight

  Extent Measure(std::u16string_view text, float scale) const;  // textExtent
  float Width(std::u16string_view text, float scale) const { return static_cast<float>(Measure(text, scale).width); }
  bool Has(std::u16string_view text) const;  // every letter of it
  // One line, without a shadow and with the game's (textShadowed).
  void Line(std::u16string_view text, Vec2 at, float scale, Color colour, std::vector<online::HudQuad>& out, i32 layer = 0) const;
  void Draw(std::u16string_view text, Vec2 at, float scale, Color colour, std::vector<online::HudQuad>& out) const;

private:
  static constexpr int kLarger = 4;
  std::map<u32, games::common::EaGlyph> glyphs_;
  float scaleX_, scaleY_, height_ = 0.0f;
  Vec2 size_;
  i32 picture_;
};

inline constexpr size_t kLongestText = 240;  // of LanguageText
// A text of the game's (DATA/LANG/*.LOC) by its number, empty for one that isn't in there.
std::u16string LanguageText(std::span<const u8> file, u32 id);
// UTF-8 as such a text, without what no font of theirs could have.
std::u16string Wide(std::string_view text);
// And the other way round, without spaces at its end.
std::string Narrow(std::u16string_view text);
// How hard a course is by the word that the games' texts have for it (CourseFacts::level).
int LevelOf(std::string_view difficulty);

}  // namespace ssx::online::ea
