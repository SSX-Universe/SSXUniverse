#pragma once

#include "ssx/net/transport.h"

#include <deque>
#include <map>
#include <random>
#include <vector>

namespace ssx::test {

// Machines joined by a bad network: packets get lost, arrive twice and overtake each other. The same every run.
struct FakeNetwork {
  struct Packet {
    platform::NetAddress from, to;
    std::vector<u8> data;
    double due;
  };
  double now = 0.0;
  double delay = 0.0, jitter = 0.0;
  int lossPercent = 0, doublePercent = 0;
  std::mt19937 random{7};
  std::deque<Packet> flying;
  std::map<u16, size_t> sentFrom;  // bytes, by port

  bool Chance(int percent) { return static_cast<int>(random() % 100) < percent; }
  void Send(const platform::NetAddress& from, const platform::NetAddress& to, std::span<const u8> data) {
    sentFrom[from.port] += data.size();
    const int copies = Chance(lossPercent) ? 0 : Chance(doublePercent) ? 2 : 1;
    for (int i = 0; i < copies; ++i) {
      const double late = jitter * static_cast<double>(random() % 1000) / 1000.0;
      flying.push_back({from, to, {data.begin(), data.end()}, now + delay + late});
    }
  }
};

class FakeTransport final : public net::Transport {
public:
  FakeTransport(FakeNetwork& network, u16 port, u32 ip = 1) : network_(network), me_{ip, port} {}
  void Send(const platform::NetAddress& to, std::span<const u8> packet) override { network_.Send(me_, to, packet); }
  bool Receive(platform::NetAddress& from, std::vector<u8>& packet) override {
    for (auto it = network_.flying.begin(); it != network_.flying.end(); ++it) {
      if (it->to != me_ || it->due > network_.now) continue;
      from = it->from;
      packet = std::move(it->data);
      network_.flying.erase(it);
      return true;
    }
    return false;
  }

private:
  FakeNetwork& network_;
  platform::NetAddress me_;
};

}  // namespace ssx::test
