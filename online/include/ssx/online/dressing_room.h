#pragma once

#include "ssx/core/image.h"
#include "ssx/online/course.h"
#include "ssx/online/figure.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/hud.h"
#include "ssx/online/outfit.h"
#include "ssx/online/placement.h"
#include "ssx/online/things.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online {

// Where a character is dressed as their own game does it, in place of the launcher's plain screen: the menu, and them on a
// stage that is drawn like a small course, with how it is filmed. Without a stage they stand in the menu
// itself, as their Standing films them. What there is to wear still comes from their Wardrobe, and them from their Standing;
// a game that has no such place has none of this (Content::LoadDressingRoom).
class DressingRoom {
public:
  // What the menu shows.
  struct View {
    float width = 640.0f;  // of the screen, in units of which it is 480 high; at least 640
    std::string_view name;  // of the character
    i32 list = Wardrobe::kTop;  // the one that is open
    i32 entry = Wardrobe::kTop;  // the one in it that is chosen
    std::span<const Wardrobe::Entry> entries;  // all of it
    std::string_view outfit;  // what they wear, as their Wardrobe has it
    bool mods = false;  // whether there is anything from mods (Wardrobe::kMods), which has a list of its own then: `entries` never has it
    std::string_view mod;  // what of it they wear, by name
    std::string_view board;  // Wardrobe::Board
    float abilities = 1.0f;  // how much of what they can become they have in the event that is chosen (Style::Abilities)
    bool changing = false;  // whether what was put on last isn't seen on them yet
  };
  static constexpr i32 kLeave = -2;  // as View::entry: the menu's own entry for being done, if it has one (Spot::Does::Leave)
  // Where on the screen something can be pressed, in the units of `width`.
  struct Spot {
    // Mods: opens a list that comes over this one, `entry` (Wardrobe::kMods, or one of the game's); the button in the west does as
    // well, wherever there is this. What is in it, or in the lists that it leads to, is put on as it comes up.
    enum class Does : u8 { Entry, Previous, Next, Accept, Back, Leave, Mods };
    Does does = Does::Entry;
    i32 entry = Wardrobe::kTop;  // for Entry and Mods
    Vec2 at, size;
    bool shown = true;  // false for an entry past either end of what the menu shows: it goes on to there if that is chosen
  };
  // Who is dressed, on the stage. Their bones come from their Standing with Look::staged, and go to `place` on it.
  struct Person {
    Placement place;
    LightAround light;
  };

  virtual ~DressingRoom() = default;
  // The stage (ValidCourse; it needs no ground), or null without one.
  virtual const Course* Stage() const { return nullptr; }
  // With one: how its things are now, where they stand on it, and how it is filmed.
  virtual ThingsNow Things() const { return {}; }
  virtual Person Dressed() const { return {}; }
  virtual CameraView Camera() const { return {}; }
  // Without: what is drawn on a lower layer than this (HudQuad::layer) is behind them.
  virtual i32 Layer() const { return 0; }
  virtual const std::vector<Image>& Pictures() const = 0;  // for Draw
  // Whether a list shows one entry at a time, to be changed with left and right and put on as it comes up.
  virtual bool OneByOne(i32 list) const = 0;
  // Where the menu ends and the mouse turns them, as a part of the screen's width.
  virtual float MenuEnds() const { return 0.0f; }

  virtual void Step(const View& view, float seconds) = 0;
  // The menu, back to front, and where it can be pressed. It may go to the right of `width` no more than to its left.
  virtual void Draw(const View& view, std::vector<HudQuad>& out, std::vector<Spot>& spots) const = 0;
};

}  // namespace ssx::online
