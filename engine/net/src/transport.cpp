#include "ssx/net/transport.h"

#include "ssx/net/relay.h"
#include "ssx/net/session.h"

namespace ssx::net {
namespace {

class UdpTransport final : public Transport {
public:
  explicit UdpTransport(std::unique_ptr<platform::UdpSocket> socket) : socket_(std::move(socket)) {}
  void Send(const platform::NetAddress& to, std::span<const u8> packet) override { socket_->Send(to, packet); }
  bool Receive(platform::NetAddress& from, std::vector<u8>& packet) override {
    packet.resize(kMaxPacket + kRelayExtra);
    const std::optional<size_t> size = socket_->Receive(from, packet);
    packet.resize(size.value_or(0));
    return size.has_value();
  }

private:
  std::unique_ptr<platform::UdpSocket> socket_;
};

class TroubledTransport final : public Transport {
public:
  TroubledTransport(std::unique_ptr<Transport> inner, const Trouble& trouble, double (*now)())
      : inner_(std::move(inner)), trouble_(trouble), now_(now), random_(trouble.seed) {}
  void Send(const platform::NetAddress& to, std::span<const u8> packet) override {
    Flush();
    if (Chance() < trouble_.loss) return;
    held_.push_back({now_() + trouble_.delay + Chance() * trouble_.jitter, to, {packet.begin(), packet.end()}});
  }
  bool Receive(platform::NetAddress& from, std::vector<u8>& packet) override {
    Flush();
    return inner_->Receive(from, packet);
  }

private:
  struct Held {
    double due;
    platform::NetAddress to;
    std::vector<u8> packet;
  };
  void Flush() {
    const double now = now_();
    for (size_t i = 0; i < held_.size();) {
      if (held_[i].due > now) {
        ++i;
        continue;
      }
      inner_->Send(held_[i].to, held_[i].packet);
      held_.erase(held_.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
  double Chance() {  // 0 to 1
    random_ = random_ * 1664525u + 1013904223u;
    return static_cast<double>(random_ >> 8) / static_cast<double>(1u << 24);
  }
  std::unique_ptr<Transport> inner_;
  Trouble trouble_;
  double (*now_)();
  u32 random_;
  std::vector<Held> held_;
};

}  // namespace

std::unique_ptr<Transport> MakeTroubledTransport(std::unique_ptr<Transport> inner, const Trouble& trouble, double (*now)()) {
  return inner ? std::make_unique<TroubledTransport>(std::move(inner), trouble, now) : nullptr;
}

std::unique_ptr<Transport> MakeUdpTransport(std::unique_ptr<platform::UdpSocket> socket) {
  return socket ? std::make_unique<UdpTransport>(std::move(socket)) : nullptr;
}

}  // namespace ssx::net
