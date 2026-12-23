#include "ssx/games/ssx3/options.h"

namespace ssx::games::ssx3 {

const std::vector<Option>& Options() {
  static const char* const kGraphics = "Graphics";
  static const char* const kEvent = "Event";
  static const char* const kDisplay = "HUD display and camera";
  static const char* const kSound = "Sound";
  static const char* const kControls = "Controls";
  static const char* const kQuality = "Quality of Life";
  // Offered (and saved) already, but nothing in the port reads them yet.
  static const char* const kPlanned = "Planned (no effect yet)";
  static const std::vector<Option> kOptions = {
      // How far out the course's slopes keep their full detail. The PS2 dropped to coarser grids
      // past 30 m; the higher settings move those changes further away, where they are too small to see.
      {"terrain_detail", "Terrain detail", false,
       {{"original", "Original"}, {"high", "High"}, {"maximum", "Maximum"}}, "high", kGraphics},
      // How far away scenery is drawn, and streamed in for: the PS2's distance (up to 300 m), or 2, 4 or 8 times it.
      // The last takes in whole courses. What the riders do is the same at all of them.
      {"render_distance", "Render distance", false,
       {{"original", "Original"}, {"far", "Far"}, {"very_far", "Very far"}, {"maximum", "Maximum"}}, "original", kGraphics},
      // Riders keep their full model at any distance. The PS2 drew simpler ones from 6 m and 10 m,
      // and some of the simplest are the wrong colour on the disc itself.
      {"rider_detail", "Rider detail", false, {{"original", "Original"}, {"high", "High"}}, "high", kGraphics},
      // Riders in a single event race, the player included; career, two-player and other events keep theirs.
      // Read as each event is set up.
      {"race_riders", "Race riders", false,
       {{"6", "6 (original)"}, {"12", "12"}, {"32", "32"}, {"64", "64"}, {"128", "128"}}, "6", kEvent},
      // Every course the other way round, left for right, with the steering to match. Changes at once, also in a race.
      {"mirror_mode", "Mirror mode", false, {}, "", kEvent},
      // Computer riders drawn from all thirty characters, the hidden ones and the player's own included; the PS2 always
      // sent two of the seven lesser known riders and none of the hidden ones. Read as each race is set up.
      {"no_ai_restrictions", "No AI racer character restrictions", false, {}, "", kEvent},
      // From here to the control layouts: what the game's own option menus had, which the launcher's stand in for. Its
      // volumes follow Settings > Audio and its screen shape Settings > Display.
      {"hud_detail", "HUD display", false, {{"full", "Full"}, {"minimal", "Minimal"}, {"none", "None"}}, "full", kDisplay},
      {"speed_units", "Speed units", false, {{"mph", "mph"}, {"kmh", "km/h"}}, "mph", kDisplay},
      {"camera", "Camera", false, {{"near", "Near"}, {"mid", "Mid"}, {"far", "Far"}}, "mid", kDisplay},
      {"camera_2", "Player 2 camera", false, {{"near", "Near"}, {"mid", "Mid"}, {"far", "Far"}}, "mid", kDisplay},
      {"dj_speech", "DJ speech", true, {}, "", kSound},
      {"arcade_sounds", "Arcade sounds", true, {}, "", kSound},
      {"controls", "Control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls},
      {"controls_2", "Player 2 control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls},
      // The race clock, the finish and the results with thousandths; the PS2 showed whole seconds.
      {"vibration", "Vibration", true, {}, "", kControls},
      {"vibration_2", "Player 2 vibration", true, {}, "", kControls},
      {"time_milliseconds", "Show times with milliseconds", false, {}, "", kQuality},
      // Any song of the default playlist anywhere; the PS2 kept each to the kinds of event it was meant for. Read as
      // each song is picked.
      {"no_music_restrictions", "No music restrictions", false, {}, "", kQuality},
      // Go straight to the front end, past the publisher and studio videos.
      {"skip_intros", "Skip intro videos", false, {}, "", kQuality},
      // Keep the whole mountain loaded instead of streaming it in sections, as the PS2 had
      // to; uses more memory and makes moving between areas seamless.
      {"load_entire_mountain", "Load entire mountain", false, {}, "", kPlanned},
      // Shorten the loading when taking a lift or the transport between peaks.
      {"quick_transport", "Quick transport loading", false, {}, "", kPlanned},
      // The developers' debug menu left in the game.
      {"debug_menu", "Debug menu", false, {}, "", kPlanned},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx3
