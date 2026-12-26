#include "ssx/games/ssx3/options.h"

namespace ssx::games::ssx3 {

const std::vector<Option>& Options() {
  static const char* const kGraphics = "Graphics";
  static const char* const kEvent = "Event";
  static const char* const kDisplay = "HUD display and camera";
  static const char* const kSound = "Sound";
  static const char* const kControls = "Controller";
  static const char* const kKeyboard = "Keyboard and mouse";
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
      // Riders' shadows on boxes, rails, roofs and other things of the course; the PS2 drew them on the snow only.
      {"prop_shadows", "Rider shadows on objects", true, {}, "", kGraphics},
      // The game's letters enlarged with sharp edges (port/game/font_letters.h), or as they are on the disc.
      {"sharpen_fonts", "Sharpen fonts", true, {}, "", kGraphics},
      // Riders in a single event race, the player included; career, two-player and other events keep theirs.
      // Read as each event is set up.
      {"race_riders", "Race riders", false,
       {{"6", "6 (original)"}, {"12", "12"}, {"32", "32"}, {"64", "64"}, {"128", "128"}}, "6", kEvent},
      // Every course the other way round, left for right, with the steering to match. Changes at once, also in a race.
      {"mirror_mode", "Mirror mode", false, {}, "", kEvent},
      // In every race and on every course, at once: the PS2 has only what each course's makers gave it. The blizzard, the
      // wind and the storm push players, and a big hailstone knocks any rider over. Fire is only for show.
      {"weather", "Weather", false,
       {{"course", "The course's own"}, {"clear", "Clear"}, {"light_snow", "Light snow"}, {"snow", "Snow"}, {"heavy_snow", "Heavy snow"},
        {"blizzard", "Blizzard"}, {"wind", "Strong wind"}, {"rain", "Rain"}, {"thunderstorm", "Thunderstorm"}, {"hail", "Hail"},
        {"fire", "Everything on fire"}},
       "course", kEvent},
      // Computer riders drawn from all thirty characters, the hidden ones and the player's own included; the PS2 always
      // sent two of the seven lesser known riders and none of the hidden ones. Read as each race is set up.
      {"no_ai_restrictions", "No AI racer character restrictions", false, {}, "", kEvent},
      // How good computer riders are, in every kind of event and at once (slopestyle opponents' scores: from the next
      // event). The PS2 moves each character up or down between easy, medium and hard with the player's results, and
      // never shows it; expert is the Super AI rule of its event rules, here for every kind of event.
      // Impossible adds full abilities, endless boost, quick recovery, and riding 15% to 60% faster.
      {"racer_difficulty", "Racer difficulty", false,
       {{"original", "Follows your results (original)"}, {"easy", "Easy"}, {"medium", "Medium"}, {"hard", "Hard"}, {"expert", "Expert"},
        {"impossible", "Impossible"}},
       "original", kEvent},
      // The level of all their abilities, speed among them. The PS2 has 1 on Peak 1, 4 on Peak 2 and 7 on Peak 3.
      {"racer_ability", "Racer ability", false,
       {{"original", "By peak (original)"}, {"1", "1 of 11"}, {"2", "2 of 11"}, {"3", "3 of 11"}, {"4", "4 of 11"}, {"5", "5 of 11"},
        {"6", "6 of 11"}, {"7", "7 of 11"}, {"8", "8 of 11"}, {"9", "9 of 11"}, {"10", "10 of 11"}, {"11", "11 of 11"}},
       "original", kEvent},
      // On the PS2, all but the best of them slow down once they are more than 500 m ahead of the player.
      {"racers_wait", "Racers far ahead wait for you", true, {}, "", kEvent},
      // From here to the control layouts: what the game's own option menus had, which the launcher's stand in for. Its
      // volumes follow Settings > Audio and its screen shape Settings > Display.
      {"hud_detail", "HUD display", false, {{"none", "None"}, {"minimal", "Minimal"}, {"full", "Full"}}, "full", kDisplay},
      {"speed_units", "Speed units", false, {{"mph", "mph"}, {"kmh", "km/h"}}, "mph", kDisplay},
      {"camera", "Camera", false, {{"near", "Near"}, {"mid", "Mid"}, {"far", "Far"}}, "mid", kDisplay},
      {"camera_2", "Player 2 camera", false, {{"near", "Near"}, {"mid", "Mid"}, {"far", "Far"}}, "mid", kDisplay},
      {"dj_speech", "DJ speech", true, {}, "", kSound},
      {"arcade_sounds", "Arcade sounds", true, {}, "", kSound},
      {"controls", "Control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls, "", true},
      {"controls_2", "Player 2 control layout", false, {{"default", "Default"}, {"pro", "Pro"}}, "default", kControls, "", true},
      {"vibration", "Vibration", true, {}, "", kControls, "", true},
      {"vibration_2", "Player 2 vibration", true, {}, "", kControls, "", true},
      // The keys stand for the inputs of player 1's controller, laid out as SSX Online's are.
      {"key_left", "Steer left", false, {}, "A", kKeyboard, "left_stick_left"},
      {"key_right", "Steer right", false, {}, "D", kKeyboard, "left_stick_right"},
      {"key_crouch", "Crouch for speed", false, {}, "W", kKeyboard, "left_stick_up"},
      {"key_brake", "Brake", false, {}, "S", kKeyboard, "left_stick_down"},
      {"key_jump", "Jump (menus: choose)", false, {}, "Space", kKeyboard, "south"},
      {"key_boost", "Boost, or tweak a grab", false, {}, "E", kKeyboard, "west"},
      {"key_handplant", "Handplant", false, {}, "Q", kKeyboard, "east"},
      {"key_spin_left", "Spin left", false, {}, "Left", kKeyboard, "left"},
      {"key_spin_right", "Spin right", false, {}, "Right", kKeyboard, "right"},
      {"key_flip_forward", "Flip forward", false, {}, "Up", kKeyboard, "up"},
      {"key_flip_back", "Flip back", false, {}, "Down", kKeyboard, "down"},
      {"key_grab_1", "Grab 1, or punch left", false, {}, "I", kKeyboard, "left_shoulder"},
      {"key_grab_2", "Grab 2, or punch left", false, {}, "K", kKeyboard, "left_trigger"},
      {"key_grab_3", "Grab 3, or punch right", false, {}, "O", kKeyboard, "right_shoulder"},
      {"key_grab_4", "Grab 4, or punch right", false, {}, "L", kKeyboard, "right_trigger"},
      {"key_nose", "Nose press", false, {}, "Y", kKeyboard, "right_stick_up"},
      {"key_tail", "Tail press", false, {}, "H", kKeyboard, "right_stick_down"},
      {"key_pivot_left", "Turn a press left", false, {}, "G", kKeyboard, "right_stick_left"},
      {"key_pivot_right", "Turn a press right", false, {}, "J", kKeyboard, "right_stick_right"},
      {"key_reset", "Back on the track", false, {}, "R", kKeyboard, "back"},
      {"key_pause", "Pause", false, {}, "Enter", kKeyboard, "start"},
      {"key_back", "Back in menus", false, {}, "Backspace", kKeyboard, "north"},
      // The race clock, the finish and the results with thousandths; the PS2 showed whole seconds.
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
