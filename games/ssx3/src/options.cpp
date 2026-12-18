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
      // How far out the course's slopes keep their full detail. The PS2 dropped to coarser grids
      // past 30 m, and the seams where a fine patch meets a coarse one can open small gaps;
      // the higher settings move those changes further away, where they are too small to see.
      {"terrain_detail", "Terrain detail", false,
       {{"original", "Original"}, {"high", "High"}, {"maximum", "Maximum"}}, "high"},
      // Keep the whole mountain loaded instead of streaming it in sections, as the PS2 had
      // to; uses more memory and makes moving between areas seamless.
      {"load_entire_mountain", "Load entire mountain", false},
      // Draw frames between the game's 60 updates a second, with cameras, riders and scenery
      // moved partway between the last two updates, so the picture is as smooth as the display
      // allows. The game itself still runs at 60; the picture is one update (16 ms) behind.
      {"frame_interpolation", "Frame interpolation", false},
      // Shorten the loading when taking a lift or the transport between peaks.
      {"quick_transport", "Quick transport loading", false},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx3
