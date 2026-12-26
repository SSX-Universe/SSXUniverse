#include "ssx/games/ssx/options.h"

namespace ssx::games::ssx {

const std::vector<Option>& Options() {
  static const char* const kQuality = "Quality of Life";
  static const std::vector<Option> kOptions = {
      // Start at the title screen, past EA's logo and the introduction. Read as the front end starts.
      {"skip_intros", "Skip intro videos", false, {}, "", kQuality},
      // The menus and the text as bright as SSX Tricky's text, or at half of a screen's brightness as the original has them
      // (port/game/graphics_record.h).
      {"bright_menus", "Brighter menus and text", false, {}, "", kQuality},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx
