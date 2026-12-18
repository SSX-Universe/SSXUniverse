#include "ssx/games/ssx3/options.h"

namespace ssx::games::ssx3 {

const std::vector<Option>& Options() {
  static const char* const kGraphics = "Graphics";
  static const char* const kStart = "Start-up";
  static const char* const kTesting = "Testing";
  // Offered (and saved) already, but nothing in the port reads them yet.
  static const char* const kPlanned = "Planned (no effect yet)";
  static const std::vector<Option> kOptions = {
      // How often a race updates, and so how many frames a second it can show. The PS2 ran at
      // 60; menus stay there. A race takes a change within a second.
      {"frame_rate", "Race frame rate (menus run at 60)", false,
       {{"60", "60 fps (original)"}, {"120", "120 fps"}, {"144", "144 fps"}, {"165", "165 fps"}, {"240", "240 fps"}}, "60", kGraphics},
      // How far out the course's slopes keep their full detail. The PS2 dropped to coarser grids
      // past 30 m, and the seams where a fine patch meets a coarse one can open small gaps;
      // the higher settings move those changes further away, where they are too small to see.
      {"terrain_detail", "Terrain detail", false,
       {{"original", "Original"}, {"high", "High"}, {"maximum", "Maximum"}}, "high", kGraphics},
      // Go straight to the front end, past the publisher and studio videos.
      {"skip_intros", "Skip intro videos", false, {}, "", kStart},
      // For measuring performance: draws as many frames as the machine can, with no new
      // movement between updates, and logs where the time goes. Needs V-Sync off.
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
