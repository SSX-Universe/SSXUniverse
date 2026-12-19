#include "ssx/games/ssx3/options.h"

namespace ssx::games::ssx3 {

const std::vector<Option>& Options() {
  static const char* const kGraphics = "Graphics";
  static const char* const kStart = "Start-up";
  static const char* const kTesting = "Testing";
  // Offered (and saved) already, but nothing in the port reads them yet.
  static const char* const kPlanned = "Planned (no effect yet)";
  static const std::vector<Option> kOptions = {
      // How far out the course's slopes keep their full detail. The PS2 dropped to coarser grids
      // past 30 m; the higher settings move those changes further away, where they are too small to see.
      {"terrain_detail", "Terrain detail", false,
       {{"original", "Original"}, {"high", "High"}, {"maximum", "Maximum"}}, "high", kGraphics},
      // Riders keep their full model at any distance. The PS2 drew simpler ones from 6 m and 10 m,
      // and some of the simplest are the wrong colour on the disc itself.
      {"rider_detail", "Rider detail", false, {{"original", "Original"}, {"high", "High"}}, "high", kGraphics},
      // Go straight to the front end, past the publisher and studio videos.
      {"skip_intros", "Skip intro videos", false, {}, "", kStart},
      // For measuring performance: draws as many frames as the machine can, with no new
      // movement between updates, and logs where the time goes. Needs VSync off and
      // Frame rate on Match display.
      {"uncapped", "Uncapped drawing (benchmark)", false, {}, "", kTesting},
      // How far away scenery is drawn. Original is the PS2's distance; the others draw
      // further without changing what the rider collides with.
      {"render_distance", "Render distance", false,
       {{"original", "Original"}, {"far", "Far"}, {"very_far", "Very far"}, {"maximum", "Maximum"}}, "original", kPlanned},
      // Keep the whole mountain loaded instead of streaming it in sections, as the PS2 had
      // to; uses more memory and makes moving between areas seamless.
      {"load_entire_mountain", "Load entire mountain", false, {}, "", kPlanned},
      // Shorten the loading when taking a lift or the transport between peaks.
      {"quick_transport", "Quick transport loading", false, {}, "", kPlanned},
      // The developers' debug menu left in the game.
      {"debug_menu", "Debug menu", false, {}, "", kPlanned},
      // Any song in any event, without the game's own rules about which may play where.
      {"no_music_restrictions", "No music restrictions", false, {}, "", kPlanned},
      // Computer riders picked from every character, without the game's rules about who may race.
      {"no_ai_restrictions", "No AI racer character restrictions", false, {}, "", kPlanned},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx3
