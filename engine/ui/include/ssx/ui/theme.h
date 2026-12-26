#pragma once

#include "ssx/core/math.h"
#include "ssx/render/font_atlas.h"

#include <memory>
#include <string>
#include <vector>

namespace ssx::ui {

// What a style draws behind its screens. Positions are virtual units measured from the edge each piece is anchored to.
struct Backdrop {
  struct Stop {
    float at = 0.0f;  // 0 = left, 1 = right
    Color color;
  };
  struct Piece {
    std::string file;  // full path of a TGA; empty = a plain rectangle of `color`
    Color color;       // tints the picture
    Rect box;
    bool right = false;   // box.x counts from the right edge
    bool bottom = false;  // box.y counts from the bottom edge
    bool front = false;   // over the side bar's panel, not behind it
    // Reaching on to the right or the bottom edge, whatever the picture's shape, and stopping `margin` short of it.
    bool fillWidth = false, fillHeight = false;
    float margin = 0.0f;
    float tile = 0.0f;  // above 0: the picture is repeated from left to right, each this wide
    bool flip = false;  // upside down
    // With seconds, it goes up and down between box.y and this place, there and back in that time.
    float toY = 0.0f, seconds = 0.0f;
  };
  struct Snow {
    std::string file;
    int count = 0;
    float size = 0.0f;
    float alpha = 1.0f;
    // Above 0, the flakes cross the picture from left to right instead of falling, each taking between these many
    // seconds, spinning and turning edge-on as they go.
    float crossMin = 0.0f;
    float crossMax = 0.0f;
  };
  std::vector<Stop> gradient;  // empty = the launcher's own background
  std::vector<Piece> pieces;
  std::vector<Snow> snow;
};

// Colours, fonts and shapes shared by every screen. The defaults are the launcher's own look; a style (see
// ssx/launcher/style.h) replaces them.
struct Theme {
  render::FontId fontRegular = render::kInvalidFont;
  render::FontId fontSemiBold = render::kInvalidFont;
  render::FontId fontBold = render::kInvalidFont;

  Color accent = Color::Hex(0x2FD4FF);
  Color accentText = Color::Hex(0x06121F);  // text drawn on top of a filled accent
  Color textPrimary = Color::Hex(0xFFFFFF);
  Color textDim = Color(0.78f, 0.84f, 0.90f, 0.70f);
  // The main screen's words about the chosen game and the line over them, which stand right on the backdrop.
  Color mainText = Color::Hex(0xFFFFFF);
  Color mainTextDim = Color(0.78f, 0.84f, 0.90f, 0.70f);
  Color mainAccent = Color::Hex(0x2FD4FF);
  Color ink = Color::Hex(0xFFFFFF);  // plates, lines and icons, at various strengths (Ink)

  // The side bar down the left.
  Color bar = Color(0, 0, 0, 0.38f);
  Color barText = Color::Hex(0xFFFFFF);
  Color barTextDim = Color(0.78f, 0.84f, 0.90f, 0.70f);

  Color page = Color(0, 0, 0, 0);                          // washes the backdrop out behind a page of rows or text
  Color panel = Color::Hex(0x0F2236);                      // dialogs and pop-ups
  Color menuBar = Color(0.035f, 0.075f, 0.13f, 0.96f);     // the in-game menu's bar, over the game's picture
  Color menuPage = Color(0.02f, 0.05f, 0.09f, 0.55f);      // and the page beside it

  // With a colour here the focused row is filled with it (and its text turns focusText) instead of being ringed.
  Color focusFill = Color(0, 0, 0, 0);
  Color focusText = Color::Hex(0xFFFFFF);

  float roundness = 1.0f;  // 0 = square corners

  std::shared_ptr<const Backdrop> backdrop;  // null = the launcher's own

  Color Ink(float alpha) const { return ink.WithAlpha(alpha); }
  float Round(float radius) const { return radius * roundness; }
  bool FillsFocus() const { return focusFill.a > 0.0f; }
  // A row's background: `plate` at rest, filled as it is focused (hot = 1) in styles that fill.
  Color RowFill(Color plate, float hot) const { return FillsFocus() ? Color::Lerp(plate, focusFill, hot) : plate; }
  // A colour used on a row, changed to the focus text's in styles that fill.
  Color OnRow(Color color, float hot) const { return FillsFocus() ? Color::Lerp(color, focusText.WithAlpha(color.a), hot) : color; }
};

}  // namespace ssx::ui
