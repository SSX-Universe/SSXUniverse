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

// Where a character is dressed as their own game does it, in place of the launcher's plain screen: a stage that is drawn like
// a small course, how it is filmed, who else is on it, and the menu over it. What there is to wear still comes from their
// Wardrobe, and them from their Standing; a game that has no such place has none of this (Content::LoadDressingRoom).
class DressingRoom {
public:
  // What the menu shows.
  struct View {
    float width = 640.0f;  // of the screen, in units of which it is 480 high; at least 640
    std::string_view name;  // of the character
    i32 list = Wardrobe::kTop;  // the one that is open
    i32 entry = Wardrobe::kTop;  // the one in it that is chosen
    std::span<const Wardrobe::Entry> entries;  // all of it
  };
  // Where on the screen something can be pressed, in the units of `width`.
  struct Spot {
    enum class Does : u8 { Entry, Previous, Next, Accept, Back };
    Does does = Does::Entry;
    i32 entry = Wardrobe::kTop;  // for Entry
    Vec2 at, size;
  };
  // Somebody on the stage. Their bones come from their Standing with Look::staged, and go to `place` on it.
  struct Person {
    std::string characterId;
    Placement place;
    LightAround light;
  };

  virtual ~DressingRoom() = default;
  // The stage (ValidCourse; it needs no ground), and how its things are now.
  virtual const Course& Stage() const = 0;
  virtual const ThingsNow& Things() const = 0;
  virtual const Person& Dressed() const = 0;
  virtual std::span<const Person> Others() const = 0;
  virtual const std::vector<Image>& Pictures() const = 0;  // for Draw
  // Whether a list shows one entry at a time, to be changed with left and right and put on as it comes up.
  virtual bool OneByOne(i32 list) const = 0;

  virtual void Step(const View& view, float seconds) = 0;
  virtual CameraView Camera() const = 0;
  // The menu, back to front, and where it can be pressed. It may go to the right of `width` no more than to its left.
  virtual void Draw(const View& view, std::vector<HudQuad>& out, std::vector<Spot>& spots) const = 0;
};

}  // namespace ssx::online
