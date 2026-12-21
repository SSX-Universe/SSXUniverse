#pragma once

#include "ssx/platform/udp.h"

#include <memory>
#include <span>
#include <vector>

namespace ssx::net {

// What carries a session's packets. Packets may get lost, arrive twice or in another order; they are never joined or cut.
class Transport {
public:
  virtual ~Transport() = default;
  virtual void Send(const platform::NetAddress& to, std::span<const u8> packet) = 0;
  // The next packet that arrived, without waiting. False when there is none.
  virtual bool Receive(platform::NetAddress& from, std::vector<u8>& packet) = 0;
};

// Straight over UDP.
std::unique_ptr<Transport> MakeUdpTransport(std::unique_ptr<platform::UdpSocket> socket);

// What a connection over the internet does to packets, for test runs on one machine: each one sent is held back for
// `delay` seconds and up to `jitter` more (so they can come in another order), and `loss` of them (0 to 1) never go.
struct Trouble {
  double delay = 0.0, jitter = 0.0, loss = 0.0;
  u32 seed = 1;
};
// `inner` with that trouble on what is sent. `now` gives the time in seconds.
std::unique_ptr<Transport> MakeTroubledTransport(std::unique_ptr<Transport> inner, const Trouble& trouble, double (*now)());

}  // namespace ssx::net
