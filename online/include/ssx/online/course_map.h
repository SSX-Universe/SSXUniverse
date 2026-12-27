#pragma once

#include "ssx/core/image.h"
#include "ssx/core/types.h"
#include "ssx/online/hud.h"

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ssx::online {

// The map that a course's own game has of it, on which a player picks where to go in a freeride: for a course that is a whole
// mountain. It belongs to the course (CourseDetails::LoadMap), so whoever rides there has it, whichever game's riding it is.
// Like a race display it reads its pictures from the player's install and lays them out, and the engine only draws them.
//
// What is picked is this machine's player's own business: the app puts them there with Riders::SetOff, and everybody else sees
// them come and go as they see any rider who is put back.
class CourseMap {
public:
  struct Page {
    std::string key, label;  // the row in the menu that opens it; UTF-8
  };
  struct Place {
    Vec3 at, direction;  // where to set off, and which way
  };

  virtual ~CourseMap() = default;
  // Whose it is: only the sounds of the same game's race know the numbers of TakeSounds.
  virtual const char* GameId() const = 0;
  virtual std::vector<Page> Pages() const = 0;
  virtual const std::vector<Image>& Pictures() const = 0;
  // As Hud::SetLook.
  virtual void SetLook(std::span<const std::string> chosen) { (void)chosen; }

  // Comes up for a player who is at `at`. False if there is no such page.
  virtual bool Open(std::string_view page, Vec3 at) = 0;
  // The page to pick from at the end of the course, which can't be left without a choice.
  virtual bool OpenAtTheEnd(Vec3 at) = 0;
  virtual void Close() = 0;
  virtual bool Up() const = 0;
  virtual void Press(HudKey key) = 0;  // for the next step
  virtual void Step() = 0;             // a 60th of a second
  // The place that was picked, once; it is no longer up then.
  virtual std::optional<Place> TakePlace() = 0;
  virtual void TakeSounds(std::vector<i32>& out) { (void)out; }
  // Adds what is to be drawn on a screen that is 480 high and `width` wide, what comes first furthest back.
  virtual void Draw(float width, std::vector<HudQuad>& out) const = 0;
};

}  // namespace ssx::online
