#include "ssx/games/tricky/options.h"

namespace ssx::games::tricky {

const std::vector<Option>& Options() {
  static const char* const kQuality = "Quality of Life";
  static const char* const kGraphics = "Graphics";
  static const char* const kEvents = "Events";
  static const char* const kDisplay = "HUD display and camera";
  static const char* const kSound = "Sound";
  static const char* const kControls = "Controller";
  static const char* const kKeyboard = "Keyboard and mouse";
  // Choices go from the least on the left to the most on the right, wherever the original's own one is.
  static const std::vector<Option> kOptions = {
      // Start at the title screen, past EA's logo and the introduction. Read as the front end starts.
      {"skip_intros", "Skip intro videos", false, {}, "", kQuality},
      // The game's letters enlarged with sharp edges (port/game/font_letters.h), or as they are on the disc.
      {"sharpen_fonts", "Sharpen fonts", true, {}, "", kGraphics},
      // These three as SSX 3's (its options.cpp). Finer course patches from twice or four times as far away.
      {"terrain_detail", "Terrain detail", false,
       {{"original", "Original"}, {"high", "High"}, {"maximum", "Maximum"}}, "high", kGraphics},
      // How far the course is drawn: the PS2's distance for each one (180 m to 500 m), or 2, 4 or 8 times it.
      {"render_distance", "Render distance", false,
       {{"original", "Original"}, {"far", "Far"}, {"very_far", "Very far"}, {"maximum", "Maximum"}}, "original", kGraphics},
      // Riders keep their full model at any distance.
      {"rider_detail", "Rider detail", false, {{"original", "Original"}, {"high", "High"}}, "high", kGraphics},
      // Races shown left for right, with the steering and the stereo sound to match.
      {"mirror_mode", "Mirror mode", false, {}, "", kEvents},
      // Pipedream and Untracked in single races, showoffs and timed races as well, once they are unlocked.
      {"unrestrict_tracks", "Unrestrict tracks", false, {}, "", kEvents},
      // From here to the control layouts: what the game's own option menus had, which the launcher's stand in for. Its
      // volumes follow Settings > Audio and its screen shape Settings > Display.
      // Riders in a single race or showoff, the player included. Read as the menus set each event up.
      {"race_riders", "Riders", false, {{"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6 (original)"}}, "6", kEvents},
      // How good computer riders are, in every kind of event and at once. The game asks for easy, medium or hard before a
      // single race, goes by the heat in a circuit and by the kind of event in the others; expert riders don't ease off in
      // the lead either.
      {"racer_difficulty", "Racer difficulty", false,
       {{"original", "By event (original)"}, {"easy", "Easy"}, {"medium", "Medium"}, {"hard", "Hard"}, {"expert", "Expert"}},
       "original", kEvents},
      // In the original computer riders go up to 1.5 times as fast to catch up, and down to 0.7 times to be caught.
      {"racers_catch_up", "Racers catch up and wait", true, {}, "", kEvents},
      {"hud_detail", "HUD display", false, {{"low", "Low"}, {"medium", "Medium"}, {"high", "High"}}, "high", kDisplay},
      {"speed_units", "Speed units", false, {{"mph", "mph"}, {"kmh", "km/h"}}, "mph", kDisplay},
      {"camera", "Camera", false, {{"board", "First person"}, {"near", "Near"}, {"far", "Far"}, {"overhead", "Overhead"}},
       "near", kDisplay},
      {"camera_2", "Player 2 camera", false,
       {{"board", "First person"}, {"near", "Near"}, {"far", "Far"}, {"overhead", "Overhead"}}, "near", kDisplay},
      // Marking highlights and choosing cameras in a replay, or only watching it.
      {"replay_controls", "Full replay controls", true, {}, "", kDisplay},
      {"arcade_sounds", "Arcade sounds", true, {}, "", kSound},
      {"controls", "Control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls, "", true},
      {"controls_2", "Player 2 control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls, "", true},
      {"vibration", "Vibration", true, {}, "", kControls, "", true},
      {"vibration_2", "Player 2 vibration", true, {}, "", kControls, "", true},
      // The keys stand for the inputs of player 1's controller, laid out as SSX 3's are (its options.cpp), without what
      // SSX Tricky's button map (DATA/CONFIG/BTNMAP0.DAT) has no use for.
      {"key_left", "Steer left", false, {}, "A", kKeyboard, "left_stick_left"},
      {"key_right", "Steer right", false, {}, "D", kKeyboard, "left_stick_right"},
      {"key_crouch", "Crouch for speed", false, {}, "W", kKeyboard, "left_stick_up"},
      {"key_brake", "Brake", false, {}, "S", kKeyboard, "left_stick_down"},
      {"key_jump", "Jump (menus: choose)", false, {}, "Space", kKeyboard, "south"},
      {"key_boost", "Boost, or tweak a grab", false, {}, "E", kKeyboard, "west"},
      {"key_circle", "Circle button (menus)", false, {}, "Q", kKeyboard, "east"},
      {"key_spin_left", "Spin left", false, {}, "Left", kKeyboard, "left"},
      {"key_spin_right", "Spin right", false, {}, "Right", kKeyboard, "right"},
      {"key_flip_forward", "Flip forward", false, {}, "Up", kKeyboard, "up"},
      {"key_flip_back", "Flip back", false, {}, "Down", kKeyboard, "down"},
      {"key_grab_1", "Grab 1", false, {}, "I", kKeyboard, "left_shoulder"},
      {"key_grab_2", "Grab 2", false, {}, "K", kKeyboard, "left_trigger"},
      {"key_grab_3", "Grab 3", false, {}, "O", kKeyboard, "right_shoulder"},
      {"key_grab_4", "Grab 4", false, {}, "L", kKeyboard, "right_trigger"},
      {"key_shove_forward", "Shove forward", false, {}, "Y", kKeyboard, "right_stick_up"},
      {"key_shove_back", "Shove back", false, {}, "H", kKeyboard, "right_stick_down"},
      {"key_shove_left", "Shove left", false, {}, "G", kKeyboard, "right_stick_left"},
      {"key_shove_right", "Shove right", false, {}, "J", kKeyboard, "right_stick_right"},
      {"key_reset", "Back on the track", false, {}, "R", kKeyboard, "back"},
      {"key_pause", "Pause", false, {}, "Enter", kKeyboard, "start"},
      {"key_back", "Back in menus", false, {}, "Backspace", kKeyboard, "north"},
  };
  return kOptions;
}

}  // namespace ssx::games::tricky
