#pragma once

#include "ssx/online/course.h"
#include "ssx/online/figure.h"
#include "ssx/online/hud.h"

#include <memory>

#include <string>
#include <string_view>

namespace ssx::online {

// What a game brings to SSX Online from the player's own install: its courses and its riders, with
// what they wear to begin with; other outfits later. One
// implementation per game, in games/<title>/online/. The engine and the app only ever see this.
class Content {
public:
  virtual ~Content() = default;

  // The game's id, which starts all of its content ids.
  virtual const char* GameId() const = 0;

  // Reads a course by its id. False (with `error`) if the game has no such course or its files can't be read. Slow;
  // safe to call from any thread, one call at a time.
  virtual bool LoadCourse(std::string_view id, Course& out, std::string* error) const = 0;
  // The same for a rider. An empty id gives the one the game has for who picks none.
  virtual bool LoadCharacter(std::string_view id, Character& out, std::string* error) const = 0;
  // What its races show over the picture. Null (with `error`) if it can't be read; races then show something plain.
  virtual std::unique_ptr<Hud> LoadHud(std::string* error) const = 0;
};

// The game a content id belongs to ("ssx3/course/ARA1" -> "ssx3"); empty if it isn't one.
std::string_view ContentGame(std::string_view id);

}  // namespace ssx::online
