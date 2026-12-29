#include "ssx/platform/udp.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <format>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#ifndef SIO_UDP_CONNRESET  // not in every SDK's headers
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
using SocketHandle = SOCKET;
using SocketLength = int;
#else  // not tried yet: only Windows is built so far
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
using SocketLength = socklen_t;
constexpr SocketHandle INVALID_SOCKET = -1;
#endif

namespace ssx::platform {
namespace {

#if defined(_WIN32)
bool StartSockets() {
  // Counted by the system and undone as the process ends.
  static const bool started = [] {
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
  }();
  return started;
}
int LastError() { return WSAGetLastError(); }
void Close(SocketHandle s) { closesocket(s); }
#else
bool StartSockets() { return true; }
int LastError() { return errno; }
void Close(SocketHandle s) { close(s); }
#endif

sockaddr_in ToSystem(const NetAddress& address) {
  sockaddr_in out{};
  out.sin_family = AF_INET;
  out.sin_port = htons(address.port);
  out.sin_addr.s_addr = htonl(address.ip);
  return out;
}

NetAddress FromSystem(const sockaddr_in& address) {
  return {ntohl(address.sin_addr.s_addr), ntohs(address.sin_port)};
}

class SystemUdpSocket final : public UdpSocket {
public:
  SystemUdpSocket(SocketHandle handle, u16 port) : handle_(handle), port_(port) {}
  ~SystemUdpSocket() override { Close(handle_); }

  u16 Port() const override { return port_; }

  bool Send(const NetAddress& to, std::span<const u8> data) override {
    const sockaddr_in address = ToSystem(to);
    const auto sent = sendto(handle_, reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), 0,
                             reinterpret_cast<const sockaddr*>(&address), sizeof(address));
    return sent == static_cast<decltype(sent)>(data.size());
  }

  std::optional<size_t> Receive(NetAddress& from, std::span<u8> buffer) override {
    for (;;) {
      sockaddr_in address{};
      SocketLength length = sizeof(address);
#if defined(_WIN32)
      const int got = recvfrom(handle_, reinterpret_cast<char*>(buffer.data()), static_cast<int>(buffer.size()), 0,
                               reinterpret_cast<sockaddr*>(&address), &length);
      if (got < 0) {
        if (LastError() == WSAEMSGSIZE) continue;  // too big for the buffer: gone
        return std::nullopt;
      }
#else
      const auto got = recvfrom(handle_, buffer.data(), buffer.size(), MSG_TRUNC, reinterpret_cast<sockaddr*>(&address), &length);
      if (got < 0) return std::nullopt;
      if (static_cast<size_t>(got) > buffer.size()) continue;
#endif
      from = FromSystem(address);
      return static_cast<size_t>(got);
    }
  }

  void Wait(double seconds) override {
    const int ms = std::max(static_cast<int>(seconds * 1000.0), 0);
#if defined(_WIN32)
    WSAPOLLFD on{handle_, POLLRDNORM, 0};
    (void)WSAPoll(&on, 1, ms);
#else
    pollfd on{handle_, POLLIN, 0};
    (void)poll(&on, 1, ms);
#endif
  }

private:
  SocketHandle handle_;
  u16 port_;
};

}  // namespace

std::string ToString(const NetAddress& a) {
  return std::format("{}.{}.{}.{}:{}", a.ip >> 24, (a.ip >> 16) & 255, (a.ip >> 8) & 255, a.ip & 255, a.port);
}

std::optional<NetAddress> ResolveAddress(const std::string& text, u16 defaultPort) {
  const size_t first = text.find_first_not_of(" \t");
  if (first == std::string::npos) return std::nullopt;
  std::string host = text.substr(first, text.find_last_not_of(" \t") - first + 1);
  u16 port = defaultPort;
  if (const size_t colon = host.rfind(':'); colon != std::string::npos) {
    const char* end = host.data() + host.size();
    const auto [at, error] = std::from_chars(host.data() + colon + 1, end, port);
    if (error != std::errc() || at != end || port == 0) return std::nullopt;
    host.resize(colon);
  }
  if (host.empty() || !StartSockets()) return std::nullopt;
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_DGRAM;
  addrinfo* found = nullptr;
  if (getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found) return std::nullopt;
  NetAddress address = FromSystem(*reinterpret_cast<const sockaddr_in*>(found->ai_addr));
  freeaddrinfo(found);
  address.port = port;
  return address;
}

std::optional<NetAddress> LocalNetworkAddress(u16 port) {
  if (!StartSockets()) return std::nullopt;
  const SocketHandle handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (handle == INVALID_SOCKET) return std::nullopt;
  // Naming who to talk to makes the system pick the way out, which says this end's address; a datagram is never sent.
  const sockaddr_in away = ToSystem({0xC0000201u, 9});  // 192.0.2.1: kept for documentation, nobody's
  sockaddr_in here{};
  SocketLength length = sizeof(here);
  const bool found = connect(handle, reinterpret_cast<const sockaddr*>(&away), sizeof(away)) == 0 &&
                     getsockname(handle, reinterpret_cast<sockaddr*>(&here), &length) == 0;
  Close(handle);
  const NetAddress address{FromSystem(here).ip, port};
  return found && address.ip != 0 ? std::optional(address) : std::nullopt;
}

std::unique_ptr<UdpSocket> OpenUdpSocket(u16 port, bool loopbackOnly, bool toEverybody) {
  if (!StartSockets()) {
    log::Error("The network could not be started");
    return nullptr;
  }
  const SocketHandle handle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (handle == INVALID_SOCKET) {
    log::Error("No UDP socket (error {})", LastError());
    return nullptr;
  }
  auto fail = [&](const char* what) {
    log::Error("UDP port {}: {} (error {})", port, what, LastError());
    Close(handle);
    return nullptr;
  };
#if defined(_WIN32)
  // Without this a datagram sent to somebody who has left makes the next receive fail.
  BOOL report = FALSE;
  DWORD returned = 0;
  WSAIoctl(handle, SIO_UDP_CONNRESET, &report, sizeof(report), nullptr, 0, &returned, nullptr, nullptr);
  // Nobody else may take the port while it is in use.
  BOOL exclusive = TRUE;
  setsockopt(handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
  u_long nonBlocking = 1;
  if (ioctlsocket(handle, FIONBIO, &nonBlocking) != 0) return fail("can't be read without waiting");
#else
  if (fcntl(handle, F_SETFL, fcntl(handle, F_GETFL, 0) | O_NONBLOCK) != 0) return fail("can't be read without waiting");
#endif
  if (const int on = 1; toEverybody) setsockopt(handle, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&on), sizeof(on));
  sockaddr_in address = ToSystem({loopbackOnly ? 0x7F000001u : 0u, port});
  if (bind(handle, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0) return fail("can't be opened");
  SocketLength length = sizeof(address);
  if (getsockname(handle, reinterpret_cast<sockaddr*>(&address), &length) != 0) return fail("has no address");
  return std::make_unique<SystemUdpSocket>(handle, ntohs(address.sin_port));
}

}  // namespace ssx::platform
