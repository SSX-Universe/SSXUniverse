#pragma once

// The choice of letters that every game's race display offers (Style::LookOptions), the same as the games themselves have:
// drawn from the outlines traced when the game was installed (vector_font.h), enlarged and sharpened, or as on the disc.
#include "ssx/online/options.h"

#include <algorithm>
#include <span>
#include <string>

namespace ssx::online::ea {

enum class Fonts { Original, Scaled, Vectorized };

inline online::LookOption FontsOption() {
  return {.key = "fonts", .name = "Fonts", .about = "Original shows the letters of its race display as they are on the disc. Scaled enlarges and sharpens them; Vectorized redraws them with smooth outlines.",
          .choices = {{"original", "Original"}, {"scaled", "Scaled"}, {"vectorized", "Vectorized"}}, .standardChoice = "vectorized"};
}

inline Fonts ChosenFonts(std::span<const std::string> look) {
  if (std::ranges::find(look, "fonts=original") != look.end()) return Fonts::Original;
  return std::ranges::find(look, "fonts=scaled") != look.end() ? Fonts::Scaled : Fonts::Vectorized;
}

}  // namespace ssx::online::ea
