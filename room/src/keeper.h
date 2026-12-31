#pragma once

#include "ssx/online/party.h"

#include <map>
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
bool HasEvent(std::string_view playId, online::EventKind kind);  // Style::OwnEvents: whether it can be held as that game
bool IsModifier(std::string_view key);  // EventOption::modifier

// Events by the names that the server and the room program use for them.
struct EventType {
  online::EventKind kind = online::EventKind::Race;
  bool mirrored = false;
};
std::optional<EventType> EventNamed(std::string_view name);
const char* NameOf(online::EventKind kind, bool mirrored);

struct Setup;  // running.h

inline constexpr int kMostOnServer = 6;  // players in a party there, unless the server says otherwise

// Does what a host decides, for a party that no player hosts: which event is next, when it starts and when it is over.
class Keeper {
public:
  Keeper(online::Party& party, const Setup& setup, u32 chance);  // `party`: this machine's own, as its host

  void Update(double now);  // after the party's
  // What an admin says. False if there is no such thing; what they pick is next, once the race that is on is over.
  bool Pick(std::string_view courseId, std::string_view event);
  bool KeepTo(std::string_view event);  // from the next one on. False if there is no such kind of event
  void Start();  // now, with everybody who is able
  void End();    // the race, for everybody
  // Whose room it is, as the server says: their machine moves the computer riders, as many and as whom it offers.
  // `most`: players that they may set the room to have.
  void SetOwner(const platform::NetAddress& address, int most = kMostOnServer);
  // Somebody else has all that until they leave, or until it is taken back (nullopt): whom an admin gave it, or that admin.
  void TakeControl(const std::optional<platform::NetAddress>& address, int most);
  void Gone(const platform::NetAddress& address);  // whoever has it next is somebody else

  // As the player whose room it is would have it. Nothing before they said something about it.
  struct Listing {
    int most = 0;
    bool open = true;
    online::Listed listed = online::Listed::Unknown;
    bool operator==(const Listing&) const = default;
  };
  Listing HowListed() const;

  // "<course> <event> <0 or 1> <game>", as the server is told.
  std::string About() const;

private:
  void Begin(online::Party::Who who);
  void SeeWhoIsReady();
  void Set(std::string_view courseId, EventType type);
  void Hold(online::PartyEvent event);  // as a race, if its game doesn't have that kind
  void ShowKept();  // has the lobby say what kind of event comes next
  std::optional<Map> AnyMap(std::string_view notThis, std::string_view game = {});
  bool Busy() const;

  // Who that is while they are there.
  net::PlayerId Owner() const;
  net::PlayerId Keeps() const;  // the same, also while their connection is lost
  void Heed(const online::RoomWish& wish);
  bool Fits(std::string_view courseId, online::EventKind kind) const;
  std::string ChoicesOf(const std::string& playId) const;  // without modifiers, unless somebody picks for all
  void AskComputers(online::PartyEvent& event, net::PlayerId by);

  bool TakesTooLong(double clock);
  void LoseControl();
  void BeAsItWas();

  online::Party& party_;
  std::optional<platform::NetAddress> owner_, control_;
  int controlMost_ = kMostOnServer;
  double controlFrom_ = 0.0;
  bool controlSeen_ = false;  // they were in the party
  bool asItWas_ = false;      // it goes back to these once no race is on
  online::PartyRoom asBegun_;
  std::vector<Map> maps_;
  std::mt19937 chance_;
  int most_ = kMostOnServer;  // what the room can be set to
  std::map<std::string, std::string> choices_;  // by game: the owner's
  // What the room holds on every map, whichever its game has that for: as it was started, or as the owner set it.
  EventType keeps_, begun_;
  online::PartyPick won_;                       // what the last winner picked, once it is set
  double now_ = 0.0, freeSince_ = 0.0, nextWish_ = 0.0;
  std::optional<double> startsAt_, readyAt_, doneSince_;  // readyAt_: sooner, as everybody is ready
  double goesOnSince_ = 0.0;                  // by the race's clock: when somebody last got nearer to the finish
  std::map<net::PlayerId, float> nearest_;    // how near everybody has been in this race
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
