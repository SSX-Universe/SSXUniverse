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
// style. A knockdown is a ride to the finish that goes by who knocked down the most others and fell to them the least; SSX (2000) has
// the code of one and no menu for it, and the others follow its rules.
// A time challenge is a race without computer riders, off with a full boost meter, against each player's own best time so far or a ghost's.
enum class EventKind : u8 { Race, Slopestyle, Freeride, Knockdown, TimeChallenge, Count };
constexpr bool HasComputers(EventKind kind) { return kind != EventKind::Freeride && kind != EventKind::TimeChallenge; }  // whether computer riders can be in it
// The event whose board its runs are on: a time challenge is a race against the clock.
constexpr EventKind BoardOf(EventKind kind) { return kind == EventKind::TimeChallenge ? EventKind::Race : kind; }
// Whether runs are kept, as ghosts, replays and best runs.
constexpr bool KeepsRuns(EventKind kind) { return kind == EventKind::Race || kind == EventKind::Slopestyle || kind == EventKind::TimeChallenge; }
const char* EventKindName(EventKind kind);  // English, as the menus show it

// What a knockdown goes by: it takes the place of the points (RiderState::points and wherever those go).
struct Knocks {
  u16 hits = 0, falls = 0;  // others knocked down, and knocked down by them
  static Knocks Of(u32 points) { return {static_cast<u16>(points >> 16), static_cast<u16>(points)}; }
  u32 Points() const { return static_cast<u32>(hits) << 16 | falls; }
};
// Whether an event goes by the riders' points and not their times, and what those are worth: the more the better.
constexpr bool GoesByPoints(EventKind kind) { return kind == EventKind::Slopestyle || kind == EventKind::Knockdown; }
i64 WorthOf(EventKind kind, u32 points);
// Whether everybody's points stand when the time is up; else who hasn't finished by then is out.
constexpr bool TimeUpCounts(EventKind kind) { return kind == EventKind::Knockdown; }
std::string PointsText(EventKind kind, u32 points);  // such as "3 hits, 1 fall"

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

// What every game lets players choose about its events, on at first and only among the choices once it is off: so old runs mean what
// they always did. Off, riders go through each other and can't punch, and what there is to take on a course, such as multipliers and
// snowflakes, is there for each rider.
inline constexpr const char *kCollisions = "collisions", *kCollectables = "collectables";
std::vector<EventOption> EveryGamesOptions();
bool RidersCollide(const EventRules& rules);  // always in a knockdown, which is about nothing else
bool SharesCollectables(const EventRules& rules);

// As a text to send, and from one that may be anything: what makes no sense is left out.
inline constexpr size_t kLongestChoices = 400;
std::string WriteChoices(const EventChoices& choices);
EventChoices ReadChoices(std::string_view text);

}  // namespace ssx::online
