#pragma once

#include "ssx/core/json.h"
#include "ssx/launcher/leaderboard_screen.h"
#include "ssx/launcher/server_screen.h"
#include "ssx/net/relay.h"
#include "ssx/platform/http.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::app {

// The player's account on SSX Online's official server (docs/adr/0012-sign-in-and-profiles.md): signing in through Discord's own
// page in the browser, their name and their profile. It works on a thread of its own and is asked for what to show every frame.
// The server is contacted only once the player presses Sign in, opens Online Play (who isn't signed in: only whether it is on), or,
// after having signed in earlier, looks at the leaderboards or has runs sent there.
class AccountLink {
public:
  struct Setup {
    std::string server;         // its address, without a '/' at its end
    bool thisMachine = false;   // it may be on this machine, without https, and so may the page to sign in on (testing)
    std::string keepIn;         // the file that the session is kept in, protected; empty: only until the program ends
    std::string dataFolder;     // where the file with the player's data goes
    bool guests = true;         // it lets those in by a party's code who aren't signed in
    std::string build;          // the key that a testers' server knows this build by; empty: none
    int version = 0;            // of what parties send: only the same play together
    double patience = 300.0;    // seconds to sign in within
    std::function<bool(const platform::HttpAsk&, const platform::HttpRules&, platform::HttpAnswer&, std::string&)> talk = platform::HttpTalk;
  };
  // Something to tell the player.
  struct Said {
    std::string title;
    std::vector<std::string> lines;
    std::string folder;  // to show them; empty: none
    std::string copy = {};  // what they may want to hand on, to copy
  };

  explicit AccountLink(Setup setup);
  ~AccountLink();
  AccountLink(const AccountLink&) = delete;
  AccountLink& operator=(const AccountLink&) = delete;

  void Look();        // the player opened Online Play
  void KeepLooking();  // every frame while they look at it: a server that is off or can't be reached is asked again now and then
  void Do(const launcher::ServerResult& what);
  // The open parties, while the player looks at them: call it every frame then. Nothing is asked for a guest.
  void ListParties();
  // A way into a party on the server, once, after Do has asked for one.
  struct Ticket {
    net::RelayTicket relay;
    bool host = false;
    std::string party;               // its name on the server; empty for a guest who isn't signed in
    std::string token, code;         // for who hosts
    bool listed = false;             // or joined from the list
    int most = 0;
    bool mine = false;               // a room that no player hosts, and this player's own
    bool rides = false;              // there this player's machine moves the computer riders: not in one on somebody's own machine
    bool direct = false;             // on somebody's own machine: nothing goes through the server's relay
    std::string title;               // what such a room is called, where it doesn't know itself
  };
  std::optional<Ticket> TakeTicket();
  // What the list says of the party this player hosts.
  struct About {
    bool listed = false, open = false, raceOn = false, modifiers = false;
    std::string gameId, courseId;
    std::string event;  // as EventName has it
    std::string name;   // of the room, by its host; the server decides whether others see it
    int most = 0, computers = 0;
    int ping = -1;  // ms from its host to the relay; -1 if it isn't known
    bool operator==(const About&) const = default;
  };
  static std::string EventName(launcher::EventType type);
  void Tell(const Ticket& party, const About& about);  // every frame: it is sent when it changes
  // Puts somebody out of the party this player hosts, for good. The relay says when they are gone.
  void Remove(const Ticket& party, int slot, const std::string& name);
  // Who is in it by the server's word, with what they are there: call it every frame while in one. Empty until it is known.
  struct Seat {
    int slot = 0;
    std::string name, tag;
    std::string account;  // only to report what they write (ReportChat); never shown
    bool operator==(const Seat&) const = default;
  };
  std::vector<Seat> Seats(const Ticket& party);
  double SeatsAge() const;  // seconds since the server was asked for those
  // For those with powers (ServerAccount::powers) and for whose room it is; the server checks that. "remove" or "hide" somebody, or
  // "close" the party.
  void Staff(const Ticket& party, const std::string& what, int slot, const std::string& name);
  // To a room that no player hosts: "pick" with a map, "start" or "end". By admins also who has control of it, as its owner has at
  // first: "take", "give" to whom is in a slot, or "release".
  void Order(const Ticket& party, const std::string& what, const std::string& courseId, launcher::EventType event, int slot = 0);
  // What players of a party there wear from mods (OutfitSharing::Server), for those who are signed in. The latest question counts.
  void SendLook(const Ticket& party, const std::string& what, std::vector<u8> packed);  // nothing packed: takes it away
  std::optional<std::string> TakeLookSent();  // once: empty if the server has it, else why not ("no_server", or its own word)
  void GetLook(const Ticket& party, u8 slot);
  std::optional<std::vector<u8>> TakeLook();  // once: as it came; empty if there is none
  // Which there are, by slot, with their hashes: the server takes some off again. No answer if it can't be asked.
  using Looks = std::vector<std::pair<u8, std::string>>;
  void ListLooks(const Ticket& party);
  std::optional<Looks> TakeLooks();  // once
  // Has the server's owner look at what `name` painted: `what` and `packed` as they came. The player is told how it went.
  void Report(const Ticket& party, const std::string& what, std::vector<u8> packed, const std::string& name);
  // Likewise what somebody wrote in the lobby, with what they had written before that. Only to who is signed in.
  void ReportChat(const Ticket& party, const std::string& whose, const std::string& text, const std::vector<std::string>& before, const std::string& name);
  launcher::ServerView View() const;
  std::optional<Said> TakeSaid();
  // The leaderboard the player looks at: call it every frame then. Without a session nothing is asked. The runs have no names of
  // their riders, only the ids.
  launcher::OnlineBoards LookAt(const launcher::BoardAsk& ask);
  bool SignedIn() const;  // with a name and not banned, as far as this machine knows
  // Sends a ghost for the leaderboards. Only when CanSend: one at a time, and a while after the server had no time for one.
  bool CanSend() const;
  void Send(std::string name, std::vector<u8> ghost);
  struct Sent {
    std::string name;
    bool taken = false;  // else the server turned it down for good
  };
  std::optional<Sent> TakeSent();
  // Gets the ghost of a run on a leaderboard (LeaderboardRun::onServer), to race it. One at a time: a new one replaces the last.
  // It is a stranger's file, as it came.
  void Fetch(const std::string& run);
  struct Fetched {
    std::string run;
    std::vector<u8> ghost;
    std::string problem;  // why there is none, for the player
  };
  std::optional<Fetched> TakeFetched();
  // Takes one of this player's runs off the leaderboards: by LeaderboardRun::onServer, or else by what it is, which also finds one that
  // still waits for its check. One that isn't there counts as done.
  void Delete(const launcher::LeaderboardRun& run);
  struct Deleted {
    launcher::LeaderboardRun run;
    std::string problem;  // why it is still there, for the player
  };
  std::optional<Deleted> TakeDeleted();
  std::string TakeLink();  // a page to open in the browser now; empty: none

private:
  struct Shared;
  void LookNow(bool opened);
  std::shared_ptr<Shared> shared_;  // the thread has it too: it may outlive this while the server keeps it waiting
};

// The page to sign in on, for a server that says where that is. Empty unless it is Discord's own, or, with `thisMachine`,
// one on this machine.
std::string SignInLink(std::string_view authorize, std::string_view client, std::string_view state, std::string_view verifier, int port, bool thisMachine);

// The session kept in `file` for `server`, to go on with; empty if there is none.
std::string KeptSession(const std::string& file, const std::string& server);
// The server's "relay": a way into a party.
std::optional<net::RelayTicket> ReadRelayTicket(const JsonValue* from, bool withAddress = true);
// Why the server refused something, for the player, from its own word for it.
const char* ExplainServer(const std::string& word);

// What the browser brought back, from what stands behind the '?'. Nothing if it isn't an answer to `state`.
struct SignInAnswer {
  std::string code;  // empty: the player, or Discord, said no
};
std::optional<SignInAnswer> ReadSignInAnswer(std::string_view query, std::string_view state);

}  // namespace ssx::app
