#pragma once

#include "ssx/online/course.h"
#include "ssx/online/figure.h"
#include "ssx/online/outfit.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::online {

// What a game brings to SSX Online from the player's own install: its courses, its riders and
// what they wear. One implementation per game, in online/src/<title>/. The engine and the app only ever see this.
class Content {
public:
  virtual ~Content() = default;

  // The game's id, which starts all of its content ids.
  virtual const char* GameId() const = 0;

  // Reads a course by its id. False (with `error`) if the game has no such course or its files can't be read. Slow;
  // safe to call from any thread, one call at a time.
  virtual bool LoadCourse(std::string_view id, Course& out, std::string* error) const = 0;
  // The same for a rider. An empty id gives the one the game has for who picks none.
  // `outfit` is from a Wardrobe, maybe somebody else's: what isn't known here is left out of it.
  virtual bool LoadCharacter(std::string_view id, std::string_view outfit, Character& out, std::string* error) const = 0;
  // The clothes there are for somebody, with `outfit` on. Null (with `error`) for who has none to choose from.
  virtual std::unique_ptr<Wardrobe> OpenWardrobe(std::string_view id, std::string_view outfit, std::string* error) const = 0;
  // Has a character that this read stand there, to be looked at. Null if that can't be. Slow, as LoadCharacter is, and
  // like it can be called on a thread of its own.
  virtual std::unique_ptr<Standing> Stand(const Character& character, std::string* error) const = 0;
};

// The game a content id belongs to ("ssx3/course/ARA1" -> "ssx3"); empty if it isn't one.
std::string_view ContentGame(std::string_view id);

}  // namespace ssx::online
