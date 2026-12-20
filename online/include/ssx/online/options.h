#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online {

// Something a game lets players choose about the events that are played as it. The engine and the menus only show the
// names; what comes of it is the business of its style.
struct EventOption {
  struct Choice {
    std::string id, name;
    std::string about = {};  // what it does, in a line for who looks at it
  };
  std::string key, name;
  std::vector<Choice> choices;
  std::string standard;        // one of their ids
  bool forOpponents = false;   // about computer riders alone
};

// What was chosen, by the options' keys. What isn't in here, or means nothing to the game, is as the game has it.
using EventChoices = std::map<std::string, std::string>;

// As a text to send, and from one that may be anything: what makes no sense is left out.
inline constexpr size_t kLongestChoices = 400;
std::string WriteChoices(const EventChoices& choices);
EventChoices ReadChoices(std::string_view text);

}  // namespace ssx::online
