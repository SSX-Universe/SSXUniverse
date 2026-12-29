#pragma once

#include "ssx/online/party.h"

#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::room {

// A course that can be picked in a room, as the games' own lists have it.
struct Map {
  std::string id;  // PartyEvent::courseId
  online::EventKind kind = online::EventKind::Race;  // what it is listed for; one is there twice if it is for two
};
std::vector<Map> AllMaps();
const std::vector<std::string>& AllGames();  // PartyEvent::playId
// The game's options as the lobby starts with them (EventOption::standard): this program has no style to ask.
std::string StandardChoices(std::string_view playId);

// Events by the names that the server and the room program use for them.
struct EventType {
  online::EventKind kind = online::EventKind::Race;
  bool mirrored = false;
};
std::optional<EventType> EventNamed(std::string_view name);
const char* NameOf(online::EventKind kind, bool mirrored);

struct Setup;  // running.h

// Does what a host decides, for a party that no player hosts: which event is next, when it starts and when it is over.
class Keeper {
public:
  Keeper(online::Party& party, const Setup& setup, u32 chance);  // `party`: this machine's own, as its host

  void Update(double now);  // after the party's
  // What an admin says. False if there is no such thing; what they pick is next, once the race that is on is over.
  bool Pick(std::string_view courseId, std::string_view event);
  void Start();  // now, with everybody who is able
  void End();    // the race, for everybody
  // Whose room it is, as the server says: their machine moves the computer riders, as many and as whom it offers.
  void SetOwner(const platform::NetAddress& address) { owner_ = address; }

  // "<course> <event> <0 or 1> <game>", as the server is told.
  std::string About() const;

private:
  void Begin(online::Party::Who who);
  void SeeWhoIsReady();
  void Set(const Map& map, bool mirrored);
  std::optional<Map> AnyMap(std::string_view notThis);
  bool Busy() const;

  // Who that is while they are there.
  net::PlayerId Owner() const;
  void AskComputers(online::PartyEvent& event, net::PlayerId by);

  online::Party& party_;
  std::optional<platform::NetAddress> owner_;
  std::vector<Map> maps_;
  std::mt19937 chance_;
  double now_ = 0.0, freeSince_ = 0.0;
  std::optional<double> startsAt_, readyAt_, doneSince_;  // readyAt_: sooner, as everybody is ready
  // Whose "ready" was still for the last race: those who were in it, until they were seen without it. Games up to
  // 0.0.304 go on saying it for whoever leaves a race early.
  struct Before {
    net::PlayerId id = net::kNobody;
    bool ready = false;            // as they said last
    std::optional<double> without; // since when they aren't
  };
  std::vector<Before> before_;
  std::optional<online::PartyEvent> seen_;  // the event then: another one takes everybody's "ready" away for a moment
  std::optional<online::PartyEvent> later_;  // picked while a race is on
  bool picked_ = false;                      // what is set is an admin's choice: no vote on it
};

}  // namespace ssx::room
