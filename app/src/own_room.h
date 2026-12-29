#pragma once

#include <span>
#include <string>

namespace ssx::app {

// A dedicated room on the player's own computer (docs/plans/dedicated-rooms.md): this program without a window, started with
// --room, as a party's host that doesn't ride. It belongs to whoever is signed in here.
struct OwnRoom {
  std::string server;        // the official one's address, without a '/' at its end
  bool thisMachine = false;  // it may be on this machine, without https (testing)
  std::string session;       // the file the account is kept in (AccountLink)
  std::string build;         // AccountLink::Setup::build
};
// `args`: --game, --most and --next, each with its value, and --private, which keeps it off the list, so that only the code leads
// there. Returns once the room is over: what the program ends with.
int RunOwnRoom(const OwnRoom& own, std::span<const std::string> args);

// What such a room of `name`'s is called.
std::string OwnRoomName(const std::string& name);

}  // namespace ssx::app
