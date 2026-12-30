#pragma once

#include "ssx/core/types.h"
#include "ssx/platform/input.h"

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
  std::string standard;        // one of their ids: what the lobby starts with. Choices without this option mean what they always did (old ghosts)
  bool forOpponents = false;   // about computer riders alone
  bool modifier = false;       // turns the game into another one: listed apart, and such runs aren't among the best
};

// Something about how a game looks or sounds in SSX Online that players choose for themselves (Style::LookOptions): on or off, or one of
// some choices.
struct LookOption {
  struct Choice {
    std::string id, name;
  };
  std::string key;  // lowercase letters, digits and '_', as the choices' ids
  std::string name, about;  // shown to the player
  bool standard = false;
  std::vector<Choice> choices = {};  // if there are any, it isn't on or off
  std::string standardChoice = {};
};

// Something a player does in a game with an input of the controller, for the menus where they move it to another one or give it
// a key (Style::Controls). The style only ever hears of its own input.
struct Control {
  std::string key;   // lowercase letters, digits and '_'
  std::string name;  // shown to the player
  platform::PadInput plays;
  platform::Key standard;  // of the keyboard, or a button of the mouse
  std::map<std::string, std::string> under = {};  // its name where another of the game's layouts makes it do something else (Riders::SetControlLayout)
};

// What was chosen, by the options' keys. What isn't in here, or means nothing to the game, is as the game has it.
using EventChoices = std::map<std::string, std::string>;
// Whether any of the game's modifiers is on.
bool Modified(const std::vector<EventOption>& options, const EventChoices& choices);

// The kinds of event every SSX game has, on any course: a race to the finish, tricks for points on the way down, or a freeride,
// which goes on for as long as its riders like. How a game plays one on a course of its own kind, such as a pipe, is up to its
// style.
enum class EventKind : u8 { Race, Slopestyle, Freeride, Count };
const char* EventKindName(EventKind kind);  // English, as the menus show it

// What is played: the kind of event and the game's own options.
struct EventRules {
  EventKind kind = EventKind::Race;
  EventChoices choices;
  // The course left for right. What is seen and heard of it is turned round once it is made, so all that a style has to do is
  // to take left on the controller for its rider's right.
  bool mirrored = false;
  // Where all chance in the riding comes from, for computer riders and the course's things: the same one gives the same race. Each
  // race gets another; a party's is the host's (Party::Seed).
  u32 seed = 1;
};

// As a text to send, and from one that may be anything: what makes no sense is left out.
inline constexpr size_t kLongestChoices = 400;
std::string WriteChoices(const EventChoices& choices);
EventChoices ReadChoices(std::string_view text);

}  // namespace ssx::online
