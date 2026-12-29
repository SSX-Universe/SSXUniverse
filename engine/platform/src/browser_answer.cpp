#include "ssx/platform/browser_answer.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
using SocketHandle = SOCKET;
using SocketLength = int;
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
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

constexpr size_t kMostRequest = 8 * 1024;  // bytes, with all that a browser says of itself
constexpr size_t kMostOpen = 16;           // connections at once; browsers open some to spare
constexpr double kOneRequest = 10.0;       // seconds that one may take

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

#if defined(_WIN32)
void CloseSocket(SocketHandle s) { closesocket(s); }
bool WouldBlock() { return WSAGetLastError() == WSAEWOULDBLOCK; }
int Poll(pollfd* all, size_t count, int ms) { return WSAPoll(all, static_cast<ULONG>(count), ms); }
constexpr int kSendFlags = 0;
constexpr int kNoMore = SD_SEND;
void DontBlock(SocketHandle s) {
  u_long on = 1;
  ioctlsocket(s, FIONBIO, &on);
}
#else
void CloseSocket(SocketHandle s) { close(s); }
bool WouldBlock() { return errno == EAGAIN || errno == EWOULDBLOCK; }
int Poll(pollfd* all, size_t count, int ms) { return poll(all, static_cast<nfds_t>(count), ms); }
constexpr int kSendFlags = MSG_NOSIGNAL;
constexpr int kNoMore = SHUT_WR;
void DontBlock(SocketHandle s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK); }
#endif

struct Connection {
  SocketHandle handle = INVALID_SOCKET;
  double until = 0.0;
  std::string said;
};

class SystemBrowserAnswer final : public BrowserAnswer {
public:
  SystemBrowserAnswer(SocketHandle listener, u16 port) : listener_(listener), port_(port) {}
  ~SystemBrowserAnswer() override {
    for (const Connection& c : open_) CloseSocket(c.handle);
    CloseSocket(listener_);
  }
  u16 Port() const override { return port_; }

  bool Wait(double seconds, const std::atomic<bool>& stop, const Take& take) override {
    const double end = Now() + seconds;
    while (!stop && Now() < end) {
      std::vector<pollfd> all{{listener_, POLLIN, 0}};
      for (const Connection& c : open_) all.push_back({c.handle, POLLIN, 0});
      if (Poll(all.data(), all.size(), 50) < 0) return false;
      for (size_t i = open_.size(); i-- > 0;) {
        bool answered = false;
        const bool goesOn = all[i + 1].revents == 0 ? Now() < open_[i].until : Read(open_[i], take, answered);
        if (!goesOn) CloseSocket(open_[i].handle), open_.erase(open_.begin() + static_cast<std::ptrdiff_t>(i));
        if (answered) return true;
      }
      if (all[0].revents & POLLIN) {
        const SocketHandle in = accept(listener_, nullptr, nullptr);
        if (in == INVALID_SOCKET) continue;
        DontBlock(in);
        if (open_.size() >= kMostOpen) CloseSocket(open_.front().handle), open_.erase(open_.begin());
        open_.push_back({in, Now() + kOneRequest, {}});
      }
    }
    return false;
  }

private:
  // False once the connection is done with.
  static bool Read(Connection& c, const Take& take, bool& answered) {
    char piece[2048];
    for (;;) {
      const auto got = recv(c.handle, piece, sizeof(piece), 0);
      if (got < 0) return WouldBlock() && Now() < c.until;
      if (got == 0) return false;
      c.said.append(piece, static_cast<size_t>(got));
      if (c.said.size() > kMostRequest) return false;
      if (c.said.find("\r\n\r\n") != std::string::npos) break;
    }
    const std::string_view line = std::string_view(c.said).substr(0, c.said.find("\r\n"));
    constexpr std::string_view kStart = "GET /?";
    std::optional<std::string> page;
    if (const size_t end = line.rfind(" HTTP/1."); line.starts_with(kStart) && end != std::string_view::npos && end >= kStart.size()) page = take(line.substr(kStart.size(), end - kStart.size()));
    answered = page.has_value();
    const std::string body = page.value_or("Not here");
    // Nothing is kept, and the address, which has the answer in it, goes nowhere else.
    const std::string out = std::format("HTTP/1.1 {}\r\nContent-Type: {}; charset=utf-8\r\nContent-Length: {}\r\nConnection: close\r\nCache-Control: no-store\r\n"
                                        "Referrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\nContent-Security-Policy: default-src 'none'; style-src 'unsafe-inline'\r\n\r\n{}",
                                        answered ? "200 OK" : "404 Not Found", answered ? "text/html" : "text/plain", body.size(), body);
    send(c.handle, out.data(), static_cast<int>(out.size()), kSendFlags);  // small enough to go at once
    shutdown(c.handle, kNoMore);
    // Until the browser has it all: closed earlier, it could lose the page.
    for (const double end = Now() + 0.5; Now() < end;) {
      pollfd one{c.handle, POLLIN, 0};
      if (Poll(&one, 1, 50) < 0 || (one.revents != 0 && recv(c.handle, piece, sizeof(piece), 0) <= 0)) break;
    }
    return false;
  }

  SocketHandle listener_;
  u16 port_;
  std::vector<Connection> open_;  // oldest first
};

}  // namespace

std::unique_ptr<BrowserAnswer> BrowserAnswer::Open() {
#if defined(_WIN32)
  static const bool started = [] {  // counted by the system and undone as the process ends
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
  }();
  if (!started) return nullptr;
#endif
  const SocketHandle s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == INVALID_SOCKET) return nullptr;
#if defined(_WIN32)
  const int alone = 1;  // no other program gets the same port
  setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&alone), sizeof(alone));
#endif
  sockaddr_in at{};
  at.sin_family = AF_INET;
  at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  SocketLength length = sizeof(at);
  if (bind(s, reinterpret_cast<const sockaddr*>(&at), sizeof(at)) != 0 || listen(s, 8) != 0 || getsockname(s, reinterpret_cast<sockaddr*>(&at), &length) != 0) {
    log::Error("Nothing can be received from the browser");
    CloseSocket(s);
    return nullptr;
  }
  DontBlock(s);
  return std::make_unique<SystemBrowserAnswer>(s, ntohs(at.sin_port));
}

}  // namespace ssx::platform
