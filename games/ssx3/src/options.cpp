#include "ssx/games/ssx3/options.h"

namespace ssx::games::ssx3 {

const std::vector<Option>& Options() {
  // The same headings, in the same order, as the other games', so that everything is found in the same place.
  static const char* const kGraphics = "Graphics";
  static const char* const kEvents = "Events";
  static const char* const kDisplay = "HUD and camera";
  static const char* const kSound = "Sound";
  static const char* const kPlayer2 = "Player 2";
  static const char* const kExtras = "Extras";
  static const char* const kControls = "Controller";
  static const char* const kKeyboard = "Keyboard and mouse";
  static const std::vector<Option> kOptions = {
      // How far out the course's slopes keep their full detail. The PS2 dropped to coarser grids
      // past 30 m; the higher settings move those changes further away, where they are too small to see.
      {"terrain_detail", "Terrain detail", false,
       {{"original", "Original"}, {"high", "High"}, {"maximum", "Maximum"}}, "high", kGraphics,
       "How far away the snow keeps its fine shape. High hides the changes that show at Original; Maximum needs a faster computer."},
      // How far away scenery is drawn, and streamed in for: the PS2's distance (up to 300 m), or 2, 4 or 8 times it.
      // The last takes in whole courses. What the riders do is the same at all of them.
      {"render_distance", "Render distance", false,
       {{"original", "Original"}, {"far", "Far"}, {"very_far", "Very far"}, {"maximum", "Maximum"}}, "original", kGraphics,
       "How far away the course is drawn. Original is the PS2's distance; the others are 2, 4 and 8 times as far."},
      // Riders keep their full model at any distance. The PS2 drew simpler ones from 6 m and 10 m,
      // and some of the simplest are the wrong colour on the disc itself.
      {"rider_detail", "Rider detail", false, {{"original", "Original"}, {"high", "High"}}, "high", kGraphics,
       "High keeps riders at their best model however far away they are. Original swaps in simpler ones, as the PS2 did."},
      // Riders' shadows on boxes, rails, roofs and other things of the course; the PS2 drew them on the snow only.
      {"prop_shadows", "Rider shadows on objects", true, {}, "", kGraphics,
       "Riders' shadows also fall on boxes, rails and roofs. The PS2 showed them on the snow only."},
      // The game's letters as they are on the disc, enlarged with sharp edges, or drawn from the outlines traced from them when
      // the game was installed (games/common/port/font_letters.h).
      {"fonts", "Fonts", false, {{"original", "Original"}, {"scaled", "Scaled"}, {"vectorized", "Vectorized"}}, "vectorized", kGraphics,
       "Original shows the letters as they are on the disc. Scaled enlarges and sharpens them; Vectorized redraws them with smooth outlines."},
      // Riders in a single event race, the player included; career, two-player and other events keep theirs.
      // Read as each event is set up.
      {"race_riders", "Race riders", false,
       {{"6", "6 (original)"}, {"12", "12"}, {"32", "32"}, {"64", "64"}, {"128", "128"}}, "6", kEvents,
       "How many riders are in a single race, you included. More need a faster computer. Takes effect from the next event."},
      // How good computer riders are, in every kind of event and at once (slopestyle opponents' scores: from the next
      // event). The PS2 moves each character up or down between easy, medium and hard with the player's results, and
      // never shows it; expert is the Super AI rule of its event rules, here for every kind of event.
      // Impossible adds full abilities, endless boost, quick recovery, and riding 15% to 60% faster.
      {"racer_difficulty", "Racer difficulty", false,
       {{"original", "Follows your results (original)"}, {"easy", "Easy"}, {"medium", "Medium"}, {"hard", "Hard"}, {"expert", "Expert"},
        {"impossible", "Impossible"}},
       "original", kEvents,
       "How good the computer riders are, in every kind of event. The original follows your results. Impossible riders are also faster than you can be."},
      // The level of all their abilities, speed among them. The PS2 has 1 on Peak 1, 4 on Peak 2 and 7 on Peak 3.
      {"racer_ability", "Racer ability", false,
       {{"original", "By peak (original)"}, {"1", "1 of 11"}, {"2", "2 of 11"}, {"3", "3 of 11"}, {"4", "4 of 11"}, {"5", "5 of 11"},
        {"6", "6 of 11"}, {"7", "7 of 11"}, {"8", "8 of 11"}, {"9", "9 of 11"}, {"10", "10 of 11"}, {"11", "11 of 11"}},
       "original", kEvents,
       "The level of all the computer riders' abilities, speed among them. The original goes by the peak you are on."},
      // On the PS2, all but the best of them slow down once they are more than 500 m ahead of the player.
      {"racers_wait", "Racers wait when far ahead", true, {}, "", kEvents,
       "Computer riders who are more than 500 m ahead slow down, as in the original. The best of them never do."},
      // Computer riders drawn from all thirty characters, the hidden ones and the player's own included; the PS2 always
      // sent two of the seven lesser known riders and none of the hidden ones. Read as each race is set up.
      {"no_ai_restrictions", "Any rider can be a rival", false, {}, "", kEvents,
       "Draws your rivals from all thirty characters, the hidden ones included. Takes effect from the next race."},
      // In every race and on every course, at once: the PS2 has only what each course's makers gave it. The blizzard, the
      // wind and the storm push players, and a big hailstone knocks any rider over. Fire is only for show.
      {"weather", "Weather", false,
       {{"course", "The course's own"}, {"clear", "Clear"}, {"light_snow", "Light snow"}, {"snow", "Snow"}, {"heavy_snow", "Heavy snow"},
        {"blizzard", "Blizzard"}, {"wind", "Strong wind"}, {"rain", "Rain"}, {"thunderstorm", "Thunderstorm"}, {"hail", "Hail"},
        {"fire", "Everything on fire"}},
       "course", kEvents,
       "The weather on every course. A blizzard, strong wind or a thunderstorm pushes riders about, and big hailstones knock them over."},
      // Every course the other way round, left for right, with the steering to match. Changes at once, also in a race.
      {"mirror_mode", "Mirror mode", false, {}, "", kEvents,
       "Swaps left and right on every course, with the steering to match."},
      // The options from here on that the original has too stand in for its own option menus, which are the launcher's now.
      // Its volumes follow Settings > Audio and its screen shape Settings > Display.
      {"hud_detail", "HUD display", false, {{"none", "None"}, {"minimal", "Minimal"}, {"full", "Full"}}, "full", kDisplay,
       "How much is shown on the screen during an event."},
      {"speed_units", "Speed units", false, {{"mph", "mph"}, {"kmh", "km/h"}}, "mph", kDisplay,
       "What the speed in the HUD is shown in."},
      // The race clock, the finish and the results with thousandths; the PS2 showed whole seconds.
      {"time_milliseconds", "Times with milliseconds", false, {}, "", kDisplay,
       "Shows the race clock, the finish and the results to a thousandth of a second. The original shows whole seconds."},
      {"camera", "Camera", false, {{"near", "Near"}, {"mid", "Mid"}, {"far", "Far"}}, "mid", kDisplay,
       "Where the camera is during an event."},
      // How wide the race's cameras see, whichever there is and however fast it goes (port_field_of_view in the port).
      {"field_of_view", "Field of view", false, {}, "100", kDisplay,
       "How much of the course the camera sees during an event, as a share of the game's own. Higher makes everything look smaller and faster.", "", false, 0, {}, 70, 150},
      {"arcade_sounds", "Arcade sounds", true, {}, "", kSound,
       "Arcade-style effects and speech on top of the other sounds, as the game's own option had it."},
      {"dj_speech", "DJ speech", true, {}, "", kSound,
       "The radio DJ's talk between songs."},
      // Any song of the default playlist anywhere; the PS2 kept each to the kinds of event it was meant for. Read as
      // each song is picked.
      {"no_music_restrictions", "Any song in any event", false, {}, "", kSound,
       "Lets every song play in any kind of event. The original keeps each to some of them."},
      {"camera_2", "Camera", false, {{"near", "Near"}, {"mid", "Mid"}, {"far", "Far"}}, "mid", kPlayer2,
       "Where player 2's camera is in split screen."},
      // Go straight to the front end, past the publisher and studio videos.
      {"skip_intros", "Skip intro videos", false, {}, "", kExtras,
       "Goes straight to the front end, past the publisher's and the studio's videos. Takes effect the next time the game starts."},
      {"controls", "Control layout", false, {{"default", "Original"}, {"pro", "Pro"}}, "default", kControls,
       "Original steers with the stick and spins with the d-pad. Pro does both with either. Custom is your own, from Controller buttons below.", "", true, 1},
      {"vibration", "Vibration", true, {}, "", kControls,
       "Shakes the controller for landings, hits and falls.", "", true},
      // The keys stand for the inputs of player 1's controller, laid out as SSX Online's are.
      {"key_left", "Steer left", false, {}, "A", kKeyboard, "", "left_stick_left", false, 0, {{"pro", "Steer, or spin left"}}},
      {"key_right", "Steer right", false, {}, "D", kKeyboard, "", "left_stick_right", false, 0, {{"pro", "Steer, or spin right"}}},
      {"key_crouch", "Crouch for speed", false, {}, "W", kKeyboard, "", "left_stick_up", false, 0, {{"pro", "Crouch, or flip forward"}}},
      {"key_brake", "Brake", false, {}, "S", kKeyboard, "", "left_stick_down", false, 0, {{"pro", "Brake, or flip back"}}},
      {"key_jump", "Jump (menus: choose)", false, {}, "Space", kKeyboard, "", "south"},
      {"key_boost", "Boost, or tweak a grab", false, {}, "E", kKeyboard, "", "west"},
      {"key_handplant", "Handplant", false, {}, "Q", kKeyboard, "", "east", false, 0, {{"pro", "Circle button (menus)"}}},
      {"key_spin_left", "Spin left", false, {}, "Left", kKeyboard, "", "left", false, 0, {{"pro", "Steer or spin left (2nd)"}}},
      {"key_spin_right", "Spin right", false, {}, "Right", kKeyboard, "", "right", false, 0, {{"pro", "Steer or spin right (2nd)"}}},
      {"key_flip_forward", "Flip forward", false, {}, "Up", kKeyboard, "", "up", false, 0, {{"pro", "Crouch or flip forward (2nd)"}}},
      {"key_flip_back", "Flip back", false, {}, "Down", kKeyboard, "", "down", false, 0, {{"pro", "Brake or flip back (2nd)"}}},
      {"key_grab_1", "Grab 1, or punch left", false, {}, "I", kKeyboard, "", "left_shoulder"},
      {"key_grab_2", "Grab 2, or punch left", false, {}, "K", kKeyboard, "", "left_trigger"},
      {"key_grab_3", "Grab 3, or punch right", false, {}, "O", kKeyboard, "", "right_shoulder"},
      {"key_grab_4", "Grab 4, or punch right", false, {}, "L", kKeyboard, "", "right_trigger"},
      {"key_nose", "Nose press", false, {}, "Y", kKeyboard, "", "right_stick_up"},
      {"key_tail", "Tail press", false, {}, "H", kKeyboard, "", "right_stick_down"},
      {"key_pivot_left", "Turn a press left", false, {}, "G", kKeyboard, "", "right_stick_left"},
      {"key_pivot_right", "Turn a press right", false, {}, "J", kKeyboard, "", "right_stick_right"},
      {"key_reset", "Back on the track", false, {}, "R", kKeyboard, "", "back"},
      {"key_pause", "Pause", false, {}, "Enter", kKeyboard, "", "start"},
      {"key_back", "Back in menus", false, {}, "Backspace", kKeyboard, "", "north", false, 0, {{"pro", "Handplant (menus: back)"}}},
      {"controls_2", "Control layout", false, {{"default", "Original"}, {"pro", "Pro"}}, "default", kPlayer2,
       "Player 2's layout in split screen, with a Custom one of its own.", "", true, 2},
      {"vibration_2", "Vibration", true, {}, "", kPlayer2,
       "Shakes player 2's controller for landings, hits and falls.", "", true},
  };
  return kOptions;
}

}  // namespace ssx::games::ssx3
