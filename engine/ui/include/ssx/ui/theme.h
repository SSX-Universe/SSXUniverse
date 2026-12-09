#pragma once

#include "ssx/core/math.h"
#include "ssx/render/font_atlas.h"

namespace ssx::ui {

struct Theme {
  render::FontId fontRegular = render::kInvalidFont;
  render::FontId fontSemiBold = render::kInvalidFont;
  render::FontId fontBold = render::kInvalidFont;

  Color accent = Color::Hex(0x2FD4FF);
  Color accentText = Color::Hex(0x06121F);  // text drawn on top of a filled accent
  Color textPrimary = Color::Hex(0xFFFFFF);
  Color textDim = Color(0.78f, 0.84f, 0.90f, 0.70f);
};

}  // namespace ssx::ui
