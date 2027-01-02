#include "ssx/online/options.h"

#include <algorithm>
#include <format>

namespace ssx::online {
namespace {

bool Plain(std::string_view word) {
  return !word.empty() && std::all_of(word.begin(), word.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

}  // namespace

const char* EventKindName(EventKind kind) {
  switch (kind) {
    case EventKind::Race: return "Race";
    case EventKind::Slopestyle: return "Slopestyle";
    case EventKind::Freeride: return "Freeride";
    case EventKind::Knockdown: return "Knockdown";
    case EventKind::TimeChallenge: return "Time Challenge";
    case EventKind::Count: break;
  }
  return "";
}

i64 WorthOf(EventKind kind, u32 points) {
  const Knocks k = Knocks::Of(points);
  return kind == EventKind::Knockdown ? static_cast<i64>(k.hits) - k.falls : static_cast<i64>(points);
}

std::string PointsText(EventKind kind, u32 points) {
  if (kind != EventKind::Knockdown) return std::format("{} points", points);
  const Knocks k = Knocks::Of(points);
  return std::format("{} hit{}, {} fall{}", k.hits, k.hits == 1 ? "" : "s", k.falls, k.falls == 1 ? "" : "s");
}

bool Modified(const std::vector<EventOption>& options, const EventChoices& choices) {
  return std::any_of(options.begin(), options.end(), [&](const EventOption& o) {
    const auto chosen = choices.find(o.key);
    return o.modifier && chosen != choices.end() && chosen->second != o.standard &&
           std::any_of(o.choices.begin(), o.choices.end(), [&](const EventOption::Choice& c) { return c.id == chosen->second; });
  });
}

std::vector<EventOption> EveryGamesOptions() {
  return {{.key = kCollisions, .name = "Rider collisions", .choices = {{"off", "Off", "Riders go through each other, and can't punch or shove."}, {"on", "On", "Riders bump into each other, and can punch."}}, .standard = "on"},
          {.key = kCollectables, .name = "Shared collectables", .choices = {{"off", "Off", "Everybody has their own multipliers, boosts and snowflakes to take."}, {"on", "On", "What one rider takes on the course is gone for the others."}}, .standard = "on"}};
}

static bool IsOff(const EventRules& rules, const char* key) {
  const auto chosen = rules.choices.find(key);
  return chosen != rules.choices.end() && chosen->second == "off";
}
bool RidersCollide(const EventRules& rules) { return rules.kind == EventKind::Knockdown || !IsOff(rules, kCollisions); }
bool SharesCollectables(const EventRules& rules) { return !IsOff(rules, kCollectables); }

std::string WriteChoices(const EventChoices& choices) {
  std::string text;
  for (const auto& [key, choice] : choices) {
    const std::string next = key + "=" + choice + ";";
    if (Plain(key) && Plain(choice) && text.size() + next.size() <= kLongestChoices) text += next;
  }
  return text;
}

EventChoices ReadChoices(std::string_view text) {
  EventChoices choices;
  text = text.substr(0, kLongestChoices);
  while (!text.empty()) {
    const std::string_view one = text.substr(0, text.find(';'));
    text.remove_prefix(std::min(one.size() + 1, text.size()));
    const size_t is = one.find('=');
    if (is == std::string_view::npos || !Plain(one.substr(0, is)) || !Plain(one.substr(is + 1))) continue;
    choices[std::string(one.substr(0, is))] = one.substr(is + 1);
  }
  return choices;
}

}  // namespace ssx::online
