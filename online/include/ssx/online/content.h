#pragma once

#include "ssx/online/course.h"

#include <string>
#include <string_view>

namespace ssx::online {

// What a game brings to SSX Online from the player's own install: for now its courses; riders and outfits later. One
// implementation per game, in games/<title>/online/. The engine and the app only ever see this.
class Content {
public:
  virtual ~Content() = default;

  // The game's id, which starts all of its content ids.
  virtual const char* GameId() const = 0;

  // Reads a course by its id. False (with `error`) if the game has no such course or its files can't be read. Slow;
  // safe to call from any thread, one call at a time.
  virtual bool LoadCourse(std::string_view id, Course& out, std::string* error) const = 0;
};

// The game a content id belongs to ("ssx3/course/ARA1" -> "ssx3"); empty if it isn't one.
std::string_view ContentGame(std::string_view id);

}  // namespace ssx::online
