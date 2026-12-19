#include "ssx/net/transport.h"

#include "ssx/net/session.h"

namespace ssx::net {
namespace {

class UdpTransport final : public Transport {
public:
  explicit UdpTransport(std::unique_ptr<platform::UdpSocket> socket) : socket_(std::move(socket)) {}
  void Send(const platform::NetAddress& to, std::span<const u8> packet) override { socket_->Send(to, packet); }
  bool Receive(platform::NetAddress& from, std::vector<u8>& packet) override {
    packet.resize(kMaxPacket);
    const std::optional<size_t> size = socket_->Receive(from, packet);
    packet.resize(size.value_or(0));
    return size.has_value();
  }

private:
  std::unique_ptr<platform::UdpSocket> socket_;
};

}  // namespace

std::unique_ptr<Transport> MakeUdpTransport(std::unique_ptr<platform::UdpSocket> socket) {
  return socket ? std::make_unique<UdpTransport>(std::move(socket)) : nullptr;
}

}  // namespace ssx::net
