#pragma once

#include "ssx/core/image.h"
#include "ssx/online/course.h"
#include "ssx/online/course_effects.h"
#include "ssx/online/figure.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/placement.h"

#include <algorithm>
#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Choosing what a character wears. What there is, how it is sorted and what goes with what are their game's business; the
// engine and the menus only show lists of names.
namespace ssx::online {

// What of somebody can be chosen apart from the rest, for a character who is made from pieces (made_character.h).
enum class Region : u8 { Head, Top, Hands, Legs, Feet, Count };
inline constexpr size_t kRegions = static_cast<size_t>(Region::Count);

// One character's clothes while the player chooses among them.
class Wardrobe {
public:
  struct Entry {
    i32 id = 0;
    std::string name;
    bool opens = false;     // a list of its own, not something to wear
    bool worn = false;
    bool allowed = true;    // can be put on, or taken off, as things are now
    i32 picture = -1;       // in Pictures, or none
    bool mod = false;       // over the game's own, a mod's or somebody else's: a menu that has a list of those by itself leaves it out
    bool under = false;     // which one of the game's own that is over
    std::string note = {};  // a word on it to stand beside the name, such as what type of board it is
  };
  static constexpr i32 kTop = -1;  // the list that all others are in
  static constexpr i32 kMods = -3;  // what mods have for them, by itself, after an entry for none of it; empty without mods

  // What of them will be seen. The rest of what they wear stays as it is and isn't listed.
  struct Shown {
    std::array<bool, kRegions> regions{};
    bool board = false;
  };

  virtual ~Wardrobe() = default;
  virtual void ShowOnly(const Shown& /*shown*/) {}  // before anything is listed
  virtual std::vector<Entry> List(i32 id) const = 0;
  // Puts something on that isn't worn, or takes it off. False if that can't be.
  virtual bool Press(i32 id) = 0;
  // What they stand on, by name, where a list of it doesn't say; empty in a game without boards of their own.
  virtual std::string Board() const { return {}; }
  virtual const std::vector<Image>& Pictures() const = 0;
  // All that is worn, for Content::LoadCharacter: to be kept with the settings and sent to others. At most
  // kLongestOutfit printable characters without spaces; empty for what they wear to begin with.
  virtual std::string Outfit() const = 0;
  // For Content::OpenClothes and LoadPainted: these clothes, with the main one of those that ShowOnly has listed to be painted. Empty in a
  // game where they are painted as a whole.
  virtual std::string Painting() const { return {}; }
  // Puts on what a mod has for them (ModOutfit::id). False if it isn't there.
  virtual bool WearMod(std::string_view /*id*/) { return false; }
};
inline constexpr size_t kLongestOutfit = 800;
// In the text of clothes, after them and before the number of the piece that is to be painted (Content::OpenClothes).
inline constexpr char kPaintedMark = '*';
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
    i32 entry = Wardrobe::kTop;  // the one in it that the player is looking at; kTop for none
    // Not being dressed but waiting with others (WaitingRoom): then State::bones are where one of Ways has them in their
    // own game's room, or without one (-1) their feet are at 0 and they face along x, for whoever asks to put them in
    // their place. State::camera says nothing then.
    bool waits = false;
    i32 way = -1;
    // In their game's own place for it (DressingRoom). On a stage State::bones are from the middle of their place there;
    // without one State::camera sees them where they belong in its menu.
    bool staged = false;
  };
  // What they can do in their own game's waiting room, what suits them best first: sit there, lean on that.
  struct Way {
    Vec3 low, high;  // the room it takes, from WaitingRoom::origin
    bool outside = false;  // it goes on all around the room, where nobody else is: only the same way of the same rider is in its way
  };
  struct State {
    std::vector<Placement> bones;  // of the character's figure
    std::vector<float> shapes;
    LightAround light;
    float rim = 0.0f;
    Vec3 head;  // the middle of it
    CameraView camera;  // for the whole screen, with the menu on its left
    std::shared_ptr<const RiderSpray> spray;  // what burns or smokes on them, by the numbers of Pictures; only puffs; may be null
  };
  virtual ~Standing() = default;
  // Goes on from where another one of the same character was, who wore something else.
  virtual void Follow(const Standing& before) = 0;
  virtual void Step(const Look& look, float seconds) = 0;
  virtual const State& Now() const = 0;
  // The figure to draw for this where their game has a finer one than they ride with, or null: State::bones and shapes are
  // that one's then.
  virtual std::shared_ptr<const Figure> Finer() const { return nullptr; }
  virtual std::span<const Way> Ways() const { return {}; }
  virtual const std::vector<Image>& Pictures() const = 0;  // for State::spray
};

}  // namespace ssx::online
