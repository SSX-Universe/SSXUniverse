#include "ssx/games/ssx/options.h"

namespace ssx::games::ssx {

const std::vector<Option>& Options() {
  static const char* const kQuality = "Quality of Life";
  static const char* const kEvents = "Events";
  static const char* const kDisplay = "HUD display and replays";
  static const char* const kControls = "Controller";
  static const char* const kKeyboard = "Keyboard and mouse";
  // Choices go from the least on the left to the most on the right, wherever the original's own one is.
  static const std::vector<Option> kOptions = {
      // Start at the title screen, past EA's logo and the introduction. Read as the front end starts.
      {"skip_intros", "Skip intro videos", false, {}, "", kQuality},
      // The textures of the HUD, the menus and the text at twice their brightness, as they stop at half of a screen's; the
      // original shows them that dim (port/game/graphics_record.h).
      {"bright_menus", "Double HUD and menu brightness", false, {}, "", kQuality},
      // From here to the vibration: what the game's own option menus had, which the launcher's stand in for. Its volumes
      // follow Settings > Audio and its screen shape Settings > Display.
      // Riders in a race, the player included. Read as the menus set each event up.
      {"race_riders", "Riders", false, {{"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6 (original)"}}, "6", kEvents},
      {"hud_detail", "HUD display", false, {{"low", "Low"}, {"medium", "Medium"}, {"high", "High"}}, "high", kDisplay},
      {"speed_units", "Speed units", false, {{"mph", "mph"}, {"kmh", "km/h"}}, "kmh", kDisplay},
      // Marking highlights and choosing cameras in a replay ("Advanced"), or only watching it.
      {"replay_controls", "Full replay controls", false, {}, "", kDisplay},
      {"controls", "Control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls, "", true},
      {"controls_2", "Player 2 control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls, "", true},
      {"vibration", "Vibration", true, {}, "", kControls, "", true},
      {"vibration_2", "Player 2 vibration", true, {}, "", kControls, "", true},
      // The keys stand for the inputs of player 1's controller, laid out as SSX Tricky's are (its options.cpp).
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

}  // namespace ssx::games::ssx
