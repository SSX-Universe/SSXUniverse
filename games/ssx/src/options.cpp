#include "ssx/games/ssx/options.h"

namespace ssx::games::ssx {

const std::vector<Option>& Options() {
  // The same headings, in the same order, as the other games', so that everything is found in the same place.
  static const char* const kGraphics = "Graphics";
  static const char* const kEvents = "Events";
  static const char* const kDisplay = "HUD and camera";
  static const char* const kPlayer2 = "Player 2";
  static const char* const kExtras = "Extras";
  static const char* const kControls = "Controller";
  static const char* const kKeyboard = "Keyboard and mouse";
  // Choices go from the least on the left to the most on the right, wherever the original's own one is.
  static const std::vector<Option> kOptions = {
      // These three as SSX 3's (its options.cpp). Finer course patches from twice or four times as far away.
      {"terrain_detail", "Terrain detail", false,
       {{"original", "Original"}, {"high", "High"}, {"maximum", "Maximum"}}, "high", kGraphics,
       "How far away the snow keeps its fine shape. High hides the changes that show at Original; Maximum needs a faster computer."},
      // How far the course is drawn: the PS2's distance for each one (170 m to 400 m), or 2, 4 or 8 times it.
      {"render_distance", "Render distance", false,
       {{"original", "Original"}, {"far", "Far"}, {"very_far", "Very far"}, {"maximum", "Maximum"}}, "original", kGraphics,
       "How far away the course is drawn. Original is the PS2's distance; the others are 2, 4 and 8 times as far."},
      // Riders keep their full model at any distance.
      {"rider_detail", "Rider detail", false, {{"original", "Original"}, {"high", "High"}}, "high", kGraphics,
       "High keeps riders at their best model however far away they are. Original swaps in simpler ones, as the PS2 did."},
      // The game's letters as they are on the disc, enlarged with sharp edges, or drawn from the outlines traced from them when
      // the game was installed (games/common/port/font_letters.h).
      {"fonts", "Fonts", false, {{"original", "Original"}, {"scaled", "Scaled"}, {"vectorized", "Vectorized"}}, "vectorized", kGraphics,
       "Original shows the letters as they are on the disc. Scaled enlarges and sharpens them; Vectorized redraws them with smooth outlines."},
      // The options from here on that the original has too stand in for its own option menus, which are the launcher's now.
      // Its volumes follow Settings > Audio and its screen shape Settings > Display.
      // Riders in a race, the player included. Read as the menus set each event up.
      {"race_riders", "Race riders", false,
       {{"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6 (original)"}, {"12", "12"}, {"32", "32"}, {"64", "64"}, {"128", "128"}},
       "6", kEvents,
       "How many riders are in a single race, you included. With more than six the others start in rows down the hill, and the "
       "replay can't be saved. Takes effect from the next event; many riders need a fast computer."},
      // How good computer riders are, in every kind of event and at once. The game asks for semi-pro, pro or super pro
      // before a single race, goes by the round in a circuit and by the kind of event in the others.
      {"racer_difficulty", "Racer difficulty", false,
       {{"original", "By event (original)"}, {"easy", "Easy"}, {"medium", "Medium"}, {"hard", "Hard"}}, "original", kEvents,
       "How good the computer riders are, in every kind of event. By event leaves it to the game."},
      // In the original computer riders go up to 1.2 times as fast to catch up, and down to 0.76 times to be caught.
      {"racers_catch_up", "Racers catch up and wait", true, {}, "", kEvents,
       "Computer riders speed up when they are behind you and slow down when they are ahead, as in the original. Off, they keep their own pace."},
      // Races shown left for right, with the steering and the stereo sound to match.
      {"mirror_mode", "Mirror mode", false, {}, "", kEvents,
       "Swaps left and right on every course, with the steering to match."},
      {"hud_detail", "HUD display", false, {{"low", "Low"}, {"medium", "Medium"}, {"high", "High"}}, "high", kDisplay,
       "How much is shown on the screen during an event."},
      // The textures of the HUD, the menus and the text at twice their brightness, as they stop at half of a screen's; the
      // original shows them that dim (port/game/graphics_record.h).
      {"bright_menus", "Brighter HUD and menus", false, {}, "", kDisplay,
       "Shows the HUD, the menus and all text twice as bright. The original shows them quite dim."},
      {"speed_units", "Speed units", false, {{"mph", "mph"}, {"kmh", "km/h"}}, "mph", kDisplay,
       "What the speed in the HUD is shown in."},
      // How wide the race's cameras see, whichever there is and however fast it goes (port_field_of_view in the port).
      {"field_of_view", "Field of view", false, {}, "100", kDisplay,
       "How much of the course the camera sees during an event, as a share of the game's own. Higher makes everything look smaller and faster.", "", false, 0, {}, 70, 150},
      // Marking highlights and choosing cameras in a replay ("Advanced"), or only watching it.
      {"replay_controls", "Full replay controls", false, {}, "", kDisplay,
       "Lets you mark highlights and choose cameras in replays, not only watch them."},
      // Start at the title screen, past EA's logo and the introduction. Read as the front end starts.
      {"skip_intros", "Skip intro videos", false, {}, "", kExtras,
       "Goes straight to the title screen, past the logo and the introduction. Takes effect the next time the game starts."},
      {"controls", "Control layout", false, {{"default", "Original"}, {"pro", "Pro"}}, "default", kControls,
       "Original steers and spins with the stick or the d-pad. Pro steers with the stick and spins with the d-pad. Custom is your own, from Controller buttons below.", "", true, 1},
      {"vibration", "Vibration", true, {}, "", kControls,
       "Shakes the controller for landings, hits and falls.", "", true},
      // The keys stand for the inputs of player 1's controller, laid out as SSX Tricky's are (its options.cpp).
      {"key_left", "Steer, or spin left", false, {}, "A", kKeyboard, "", "left_stick_left", false, 0, {{"pro", "Steer left"}}},
      {"key_right", "Steer, or spin right", false, {}, "D", kKeyboard, "", "left_stick_right", false, 0, {{"pro", "Steer right"}}},
      {"key_crouch", "Crouch, or flip forward", false, {}, "W", kKeyboard, "", "left_stick_up", false, 0, {{"pro", "Crouch for speed"}}},
      {"key_brake", "Brake, or flip back", false, {}, "S", kKeyboard, "", "left_stick_down", false, 0, {{"pro", "Brake"}}},
      {"key_jump", "Jump (menus: choose)", false, {}, "Space", kKeyboard, "", "south"},
      {"key_boost", "Boost, or tweak a grab", false, {}, "E", kKeyboard, "", "west"},
      {"key_circle", "Look behind (menus: circle)", false, {}, "Q", kKeyboard, "", "east"},
      {"key_spin_left", "Steer or spin left (2nd)", false, {}, "Left", kKeyboard, "", "left", false, 0, {{"pro", "Spin left"}}},
      {"key_spin_right", "Steer or spin right (2nd)", false, {}, "Right", kKeyboard, "", "right", false, 0, {{"pro", "Spin right"}}},
      {"key_flip_forward", "Crouch or flip forward (2nd)", false, {}, "Up", kKeyboard, "", "up", false, 0, {{"pro", "Flip forward"}}},
      {"key_flip_back", "Brake or flip back (2nd)", false, {}, "Down", kKeyboard, "", "down", false, 0, {{"pro", "Flip back"}}},
      {"key_grab_1", "Grab 1", false, {}, "I", kKeyboard, "", "left_shoulder"},
      {"key_grab_2", "Grab 2", false, {}, "K", kKeyboard, "", "left_trigger"},
      {"key_grab_3", "Grab 3", false, {}, "O", kKeyboard, "", "right_shoulder"},
      {"key_grab_4", "Grab 4", false, {}, "L", kKeyboard, "", "right_trigger"},
      {"key_shove_left", "Shove left", false, {}, "G", kKeyboard, "", "right_stick_left"},
      {"key_shove_right", "Shove right", false, {}, "J", kKeyboard, "", "right_stick_right"},
      {"key_reset", "Back on the track", false, {}, "R", kKeyboard, "", "back"},
      {"key_pause", "Pause", false, {}, "Enter", kKeyboard, "", "start"},
      {"key_back", "Change camera (menus: back)", false, {}, "Backspace", kKeyboard, "", "north"},
      {"controls_2", "Control layout", false, {{"default", "Original"}, {"pro", "Pro"}}, "default", kPlayer2,
       "Player 2's layout in split screen, with a Custom one of its own.", "", true, 2},
      {"vibration_2", "Vibration", true, {}, "", kPlayer2,
       "Shakes player 2's controller for landings, hits and falls.", "", true},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx
