#pragma once

#include "ssx/core/image.h"
#include "ssx/online/course.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/placement.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

// Choosing what a character wears. What there is, how it is sorted and what goes with what are their game's business; the
// engine and the menus only show lists of names.
namespace ssx::online {

// One character's clothes while the player chooses among them.
class Wardrobe {
public:
  struct Entry {
    i32 id = 0;
    std::string name;
    bool opens = false;     // a list of its own, not something to wear
    bool worn = false;
    bool allowed = true;    // can be put on, or taken off, as things are now
    float takes = 0.0f;     // how much fuller the outfit would be for it, of Fullness; below 0 for less full
    i32 picture = -1;       // in Pictures, or none
  };
  static constexpr i32 kTop = -1;  // the list that all others are in

  virtual ~Wardrobe() = default;
  virtual std::vector<Entry> List(i32 id) const = 0;
  // Puts something on that isn't worn, or takes it off. False if that can't be.
  virtual bool Press(i32 id) = 0;
  // How much of what can be worn together there is already, 0 to 1. Below 0 in a game without such a limit.
  virtual float Fullness() const { return -1.0f; }
  virtual const std::vector<Image>& Pictures() const = 0;
  // All that is worn, for Content::LoadCharacter: to be kept with the settings and sent to others. At most
  // kLongestOutfit printable characters without spaces; empty for what they wear to begin with.
  virtual std::string Outfit() const = 0;
};
inline constexpr size_t kLongestOutfit = 800;
// Whether a text could be an outfit; what it means is up to the game.
inline bool ValidOutfit(std::string_view text) {
  return text.size() <= kLongestOutfit && std::all_of(text.begin(), text.end(), [](char c) { return c > ' ' && c < 0x7F; });
}

// A character who stands there to be looked at while they are dressed, filmed as their game does it.
class Standing {
public:
  struct Look {
    float turn = 0.0f;  // radians, how far the player turned them
    float closer = 0.0f;  // 0 all of them, 1 as close as it gets
    float up = -1.0f;   // when close: -1 the lower end to 1 the upper one
    i32 list = Wardrobe::kTop;  // the one that is open, as some games show what is in it
  };
  struct State {
    std::vector<Placement> bones;  // of the character's figure
    std::vector<float> shapes;
    LightAround light;
    float rim = 0.0f;
    CameraView camera;  // for the whole screen, with the menu on its left
  };
  virtual ~Standing() = default;
  // Goes on from where another one of the same character was, who wore something else.
  virtual void Follow(const Standing& before) = 0;
  virtual void Step(const Look& look, float seconds) = 0;
  virtual const State& Now() const = 0;
};

}  // namespace ssx::online
