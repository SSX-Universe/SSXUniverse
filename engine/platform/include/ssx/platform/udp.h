#pragma once

#include "ssx/core/types.h"

#include <memory>
#include <optional>
#include <span>
#include <string>

// UDP sockets, for engine/net. IPv4 only so far.
namespace ssx::platform {

struct NetAddress {
  u32 ip = 0;  // 127.0.0.1 is 0x7F000001
  u16 port = 0;
  bool operator==(const NetAddress&) const = default;
};

std::string ToString(const NetAddress& address);

// "host", "host:port", "1.2.3.4" or "1.2.3.4:port", as a player types it. Looking a name up can take seconds: not on
// the UI thread. Nothing when it is no address or the name isn't found.
std::optional<NetAddress> ResolveAddress(const std::string& text, u16 defaultPort);

// Where other machines on its network can reach this one, with the given port. Nothing when it is on none. Sends nothing.
std::optional<NetAddress> LocalNetworkAddress(u16 port);

class UdpSocket {
public:
  virtual ~UdpSocket() = default;
  virtual u16 Port() const = 0;
  // False when the system would not take it. A datagram that was taken can still get lost.
  virtual bool Send(const NetAddress& to, std::span<const u8> data) = 0;
  // Never waits. The size of the next datagram, put into `buffer`, or nothing when there is none. One too big for the
  // buffer is dropped.
  virtual std::optional<size_t> Receive(NetAddress& from, std::span<u8> buffer) = 0;
  // Until there is something to receive, but no longer than this, for a program that has nothing else to do.
  virtual void Wait(double seconds) = 0;
};

// Opens a socket on a port (0: any free one). With loopbackOnly, only this machine can reach it. Null, with the reason
// logged, when it can't. With `toEverybody` it may also send to all machines on the network at once (kEverybody).
std::unique_ptr<UdpSocket> OpenUdpSocket(u16 port, bool loopbackOnly = false, bool toEverybody = false);
inline constexpr u32 kEverybody = 0xFFFFFFFF;

}  // namespace ssx::platform
