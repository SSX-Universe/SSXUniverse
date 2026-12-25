#include "ssx/games/tricky/options.h"

namespace ssx::games::tricky {

const std::vector<Option>& Options() {
  static const char* const kQuality = "Quality of Life";
  static const char* const kGraphics = "Graphics";
  static const char* const kEvents = "Events";
  static const std::vector<Option> kOptions = {
      // Start at the title screen, past EA's logo and the introduction. Read as the front end starts.
      {"skip_intros", "Skip intro videos", false, {}, "", kQuality},
      // The game's letters enlarged with sharp edges (port/game/font_letters.h), or as they are on the disc.
      {"sharpen_fonts", "Sharpen fonts", true, {}, "", kGraphics},
      // Pipedream and Untracked in single races, showoffs and timed races as well, once they are unlocked.
      {"unrestrict_tracks", "Unrestrict tracks", false, {}, "", kEvents},
  };
  return kOptions;
}

}  // namespace ssx::games::tricky
