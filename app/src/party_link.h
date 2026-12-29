#pragma once

#include "ssx/launcher/join_screen.h"
#include "ssx/net/transport.h"
#include "ssx/online/party.h"

#include <future>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ssx::app {

// What somebody would play next, as the party and the launcher have it.
launcher::PartyPick PickOf(const online::PartyPick& p);
online::PartyPick PickOf(const launcher::PartyPick& p);

// The online party this player is in, from a press of Host or Join until it is over: opens the network, looks the address
// up without holding the launcher up, and tells the launcher's screens what they show.
class PartyLink {
public:
  // loopbackOnly: only programs on this machine can take part (test runs, which then need no firewall's leave).
  explicit PartyLink(bool loopbackOnly) : loopbackOnly_(loopbackOnly) {}
  // For test runs: what an internet connection does to what is sent (--online-net).
  void SetTrouble(const net::Trouble& trouble) { trouble_ = trouble; }

  void Host(const std::string& name);
  void Join(const std::string& address, const std::string& name);
  void Leave();

  // Every frame, before anything asks about the party.
  void Update(double now);
  // Null without one, and until the address is known.
  online::Party* Get() { return party_.get(); }
  // Why there is none any more, once: for the player.
  struct End {
    std::string title, reason;
  };
  std::optional<End> TakeEnd();
  // What to tell the player while it lasts, each once: a title and a line.
  std::vector<std::pair<std::string, std::string>> TakeNews();
  // Whether to go on without the host (Party::SetGoesOn). At any time.
  void SetGoesOn(bool on) { goesOn_ = on; }
  launcher::PartyView View() const;

private:
  void Fail(std::string reason);

  bool loopbackOnly_;
  std::optional<net::Trouble> trouble_;
  std::unique_ptr<net::Transport> Transport(std::unique_ptr<platform::UdpSocket> socket) const;
  bool joining_ = false;  // not in yet
  bool goesOn_ = false;
  u16 port_ = 0;          // of this machine
  std::string name_, joinAddress_;
  std::future<std::optional<platform::NetAddress>> looksUp_;
  std::unique_ptr<online::Party> party_;
  std::string address_;  // the host's, for the others
  std::optional<End> end_;
};

}  // namespace ssx::app
