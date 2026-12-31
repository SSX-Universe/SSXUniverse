#pragma once

#include "account_link.h"
#include "ssx/online/party.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ssx::app {

// Which lines of a party's chat can be reported to the official server, and what goes there with one: that needs the account of who
// said it, which the server's list of who is there has, by a list that was asked for after they came in. They are found there by
// their slot. Where the host didn't tell it, by their name, which is only what their game says of itself: then exactly one player
// here and exactly one there has to have it. An account stays with what they said once they have left.
class ChatReports {
 public:
  static constexpr size_t kMostBefore = 4;  // earlier lines of the same player that go along, as the server takes them
  struct Player {
    net::PlayerId id = net::kNobody;
    std::string name;
    bool me = false;
    int slot = -1;  // online::PartyMember::slot
  };
  struct Message {
    u32 number = 0;  // online::Party::Line::number
    std::string name, account, text;
    std::vector<std::string> before;  // the oldest first
  };
  // Every frame while in a party. `asked`: when the server was asked for `seats`, by the same clock as `now`.
  void Update(const std::vector<online::Party::Line>& chat, const std::vector<Player>& players, const std::vector<AccountLink::Seat>& seats, double asked, double now);
  void Clear() { *this = {}; }
  const std::vector<Message>& All() const { return messages_; }  // the latest last
  std::optional<Message> Find(u32 number) const;

 private:
  struct Known {
    std::string name, account;  // no account: not known yet
    double since = 0.0;
  };
  std::map<net::PlayerId, Known> known_;
  std::map<u32, std::string> accounts_;           // of each line
  std::map<u32, net::PlayerId> waiting_;          // lines of who is still here and has none yet
  std::vector<Message> messages_;
  u32 seen_ = 0;  // the latest line
};

}  // namespace ssx::app
