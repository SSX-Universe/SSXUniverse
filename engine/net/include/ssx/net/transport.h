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

}  // namespace ssx::net
