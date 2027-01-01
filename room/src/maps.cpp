#include "keeper.h"

#include "ssx/games/ssx/events.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/games/tricky/events.h"

#include <format>

namespace ssx::room {

using online::EventKind;

// As the lobby lists them (app/src/main.cpp), which the test RoomsRunThemselves holds this to.
std::vector<Map> AllMaps() {
  std::vector<Map> maps;
  for (const games::ssx::EventCourse& c : games::ssx::EventCourses()) maps.push_back({std::format("ssx/course/{}", c.code), c.showoffOnly ? EventKind::Slopestyle : EventKind::Race});
  for (const games::tricky::EventCourse& c : games::tricky::EventCourses()) maps.push_back({std::format("tricky/course/{}", c.code), c.showoffOnly ? EventKind::Slopestyle : EventKind::Race});
  for (const games::ssx3::EventCourse& c : games::ssx3::EventCourses()) {
    const std::string code = *c.code ? std::string(c.code) : std::format("PEAK{}", c.peak);
    maps.push_back({"ssx3/course/" + code, games::ssx3::ScoredByPoints(c.type) ? EventKind::Slopestyle : EventKind::Race});
  }
  maps.push_back({"ssx3/course/MOUNTAIN", EventKind::Freeride});
  return maps;
}

const std::vector<std::string>& AllGames() {
  static const std::vector<std::string> games = {"ssx", "tricky", "ssx3"};
  return games;
}

std::string StandardChoices(std::string_view playId) {
  return online::WriteChoices({{"abilities", playId == "ssx3" ? "11" : "100"}});
}

bool HasEvent(std::string_view playId, EventKind kind) { return online::EveryGameHas(kind) || (kind == EventKind::Knockdown && playId == "ssx"); }

bool IsModifier(std::string_view key) { return key != "abilities" && key != "difficulty"; }

}  // namespace ssx::room
