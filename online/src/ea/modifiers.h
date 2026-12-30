#pragma once

// The modifiers that SSX and SSX Tricky both have (Style::Options): the first two are their ports' own cheats.
#include "ssx/online/options.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ea {

struct Modifiers {
  enum class Boost { Usual, Endless, None } boost = Boost::Usual;
  bool noTopSpeed = false;
  float airGravity = 1.0f;  // times the game's, for riders in the air
  float size = 1.0f;        // times the riders' own
};

inline void AddModifiers(std::vector<online::EventOption>& options, std::string_view game) {
  const std::string as = "As " + std::string(game) + " has ";
  options.push_back({.key = "boost", .name = "Boost", .choices = {{"usual", "Usual", "Earned with tricks and used up by boosting."}, {"endless", "Never runs out", "Everybody's boost is always full."}, {"none", "None", "Nobody can boost, whatever they do."}}, .standard = "usual", .modifier = true});
  options.push_back({.key = "speed", .name = "Top speed", .choices = {{"usual", "Usual", as + "it."}, {"free", "No limit", "As fast as the slopes and boosts take you."}}, .standard = "usual", .modifier = true});
  options.push_back({.key = "jumps", .name = "Jumps", .choices = {{"usual", "Usual", as + "them."}, {"floaty", "Floaty", "Half the gravity in the air: higher, longer, and more time for tricks."}}, .standard = "usual", .modifier = true});
  options.push_back({.key = "size", .name = "Rider size", .choices = {{"tiny", "Tiny", "Everybody at half their size."}, {"small", "Small", "Everybody at three quarters of their size."}, {"usual", "Usual", "As they are."},
                                                                      {"big", "Big", "Everybody half as big again."}, {"giant", "Giant", "Everybody at two and a half times their size."}}, .standard = "usual", .modifier = true});
}

inline Modifiers ChosenModifiers(const online::EventChoices& choices) {
  const auto is = [&](const char* key, std::string_view choice) {
    const auto found = choices.find(key);
    return found != choices.end() && found->second == choice;
  };
  return {.boost = is("boost", "endless") ? Modifiers::Boost::Endless : is("boost", "none") ? Modifiers::Boost::None : Modifiers::Boost::Usual,
          .noTopSpeed = is("speed", "free"),
          .airGravity = is("jumps", "floaty") ? 0.5f : 1.0f,
          .size = is("size", "tiny") ? 0.5f : is("size", "small") ? 0.75f : is("size", "big") ? 1.5f : is("size", "giant") ? 2.5f : 1.0f};
}

}  // namespace ssx::online::ea
