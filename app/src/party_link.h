#pragma once

#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/launcher/join_screen.h"
#include "ssx/launcher/vote_reveal.h"
#include "ssx/net/relay.h"
#include "ssx/net/room_list.h"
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
// What is set in the lobby of a room, for the room to have it so when its maker changes any of it. The computer riders go there on their own.
struct LobbyWish {
  online::PartyEvent event;
  online::PartyRoom room;
};
LobbyWish WishOf(const launcher::EventLobbyScreen& lobby);  // with a game chosen
launcher::VoteResult VoteOf(const online::Party& party);  // that its round came from

// The online party this player is in, from a press of Host or Join until it is over: opens the network, looks the address
// up without holding the launcher up, and tells the launcher's screens what they show.
class PartyLink {
public:
  static constexpr int kVersion = online::kPartyVersion;

  // loopbackOnly: only programs on this machine can take part (test runs, which then need no firewall's leave).
  explicit PartyLink(bool loopbackOnly) : loopbackOnly_(loopbackOnly) {}
  // For test runs: what an internet connection does to what is sent (--online-net).
  void SetTrouble(const net::Trouble& trouble) { trouble_ = trouble; }

  void Host(const std::string& name);
  void Join(const std::string& address, const std::string& name);
  void Leave();
  // Over the official server's relay instead, with what the server gave for it (AccountLink::Ticket).
  void GoThrough(const net::RelayTicket& relay, bool host, const std::string& code, const std::string& name);
  bool OnServer() const { return relay_ != nullptr || ticket_.has_value(); }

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
  // Whether the party this player hosts is to be found by others on this network. At any time.
  void SetListed(bool on) { listed_ = on; }
  // The public rooms on this network, while the player looks for one: call it every frame then, which is what asks for them.
  std::vector<launcher::ListedRoom> Rooms(double now);

private:
  void Fail(std::string reason);
  void LookUp(const std::string& address);
  void Answer(double now);

  bool loopbackOnly_;
  std::optional<net::Trouble> trouble_;
  std::unique_ptr<net::Transport> Transport(std::unique_ptr<platform::UdpSocket> socket) const;
  bool joining_ = false;  // not in yet
  bool goesOn_ = false;
  bool listed_ = false;
  std::unique_ptr<net::RoomAnswerer> answerer_;  // while it is listed
  double noAnswererUntil_ = 0.0;
  std::unique_ptr<net::RoomFinder> finder_;      // while the player looks
  double looked_ = 0.0;
  u16 port_ = 0;          // of this machine
  std::string name_, joinAddress_;
  std::future<std::optional<platform::NetAddress>> looksUp_;
  std::unique_ptr<online::Party> party_;
  std::string address_;  // the host's, for the others
  std::optional<net::RelayTicket> ticket_;  // until the relay's address is known
  bool hosts_ = false;                      // with that
  std::shared_ptr<net::RelayLine> relay_;
  std::string code_;
  std::optional<End> end_;
};

}  // namespace ssx::app
