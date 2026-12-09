#include "ssx/games/ssx3/options.h"

namespace ssx::games::ssx3 {

const std::vector<Option>& Options() {
  static const std::vector<Option> kOptions = {
      // Go straight to the front end, past the publisher and studio videos.
      {"skip_intros", "Skip intro videos", false},
      // The developers' debug menu left in the game.
      {"debug_menu", "Enable debug menu", false},
      // How far away scenery is drawn. Original is the PS2's distance; the others draw
      // further without changing what the rider collides with.
      {"render_distance", "Render distance", false,
       {{"original", "Original"}, {"far", "Far"}, {"very_far", "Very far"}, {"maximum", "Maximum"}}, "original"},
      // Keep the whole mountain loaded instead of streaming it in sections, as the PS2 had
      // to; uses more memory and makes moving between areas seamless.
      {"load_entire_mountain", "Load entire mountain", false},
      // Shorten the loading when taking a lift or the transport between peaks.
      {"quick_transport", "Quick transport loading", false},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx3
