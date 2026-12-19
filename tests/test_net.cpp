#include "ssx/net/session.h"
#include "ssx/net/wire.h"
#include "ssx/platform/time.h"
#include "test_framework.h"

#include <chrono>
#include <deque>
#include <random>
#include <string>
#include <thread>

using namespace ssx;
using net::Session;
using net::SessionEvent;

namespace {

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

  bool Chance(int percent) { return static_cast<int>(random() % 100) < percent; }
  void Send(const platform::NetAddress& from, const platform::NetAddress& to, std::span<const u8> data) {
    const int copies = Chance(lossPercent) ? 0 : Chance(doublePercent) ? 2 : 1;
    for (int i = 0; i < copies; ++i) {
      const double late = jitter * static_cast<double>(random() % 1000) / 1000.0;
      flying.push_back({from, to, {data.begin(), data.end()}, now + delay + late});
    }
  }
};

class FakeTransport final : public net::Transport {
public:
  FakeTransport(FakeNetwork& network, u16 port) : network_(network), me_{1, port} {}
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

constexpr platform::NetAddress kHostAddress{1, 100};

Session MakeHost(FakeNetwork& n, int maxPlayers = 16) {
  return Session::Host(std::make_unique<FakeTransport>(n, kHostAddress.port), {"Host", "v1", maxPlayers});
}
Session MakeGuest(FakeNetwork& n, u16 port, const char* name, const char* version = "v1") {
  return Session::Join(std::make_unique<FakeTransport>(n, port), kHostAddress, {name, version});
}

void Run(FakeNetwork& n, double seconds, std::initializer_list<Session*> sessions) {
  for (const double end = n.now + seconds; n.now < end; n.now += 1.0 / 60.0) {
    for (Session* s : sessions) s->Update(n.now);
  }
}

std::vector<SessionEvent> Events(Session& s) {
  std::vector<SessionEvent> out;
  for (SessionEvent e; s.Poll(e);) out.push_back(e);
  return out;
}

std::vector<SessionEvent> EventsOf(Session& s, SessionEvent::Kind kind) {
  std::vector<SessionEvent> out = Events(s);
  std::erase_if(out, [&](const SessionEvent& e) { return e.kind != kind; });
  return out;
}

std::vector<u8> Number(u32 v) {
  std::vector<u8> out;
  net::Writer(out).U32(v);
  return out;
}
u32 NumberIn(const SessionEvent& e) { return net::Reader(e.data).U32(); }

}  // namespace

SSX_TEST(Net_WireRoundTripAndTruncation) {
  std::vector<u8> bytes;
  net::Writer w(bytes);
  w.U8(200);
  w.U16(0x1234);
  w.U32(0xDEADBEEF);
  w.U64(0x0123456789ABCDEFull);
  w.F32(-1.5f);
  w.Text("snow");
  CHECK_EQ(bytes[1], 0x34);  // little-endian
  net::Reader r(bytes);
  CHECK_EQ(r.U8(), 200);
  CHECK_EQ(r.U16(), 0x1234);
  CHECK_EQ(r.U32(), 0xDEADBEEFu);
  CHECK_EQ(r.U64(), 0x0123456789ABCDEFull);
  CHECK_EQ(r.F32(), -1.5f);
  CHECK_EQ(r.Text(), "snow");
  CHECK(r.Ok() && r.AtEnd());
  CHECK_EQ(r.U32(), 0u);
  CHECK(!r.Ok());
  net::Reader cut(std::span<const u8>(bytes).first(bytes.size() - 1));
  cut.Bytes(19);
  CHECK_EQ(cut.Text(), "");
  CHECK(!cut.Ok());
}

SSX_TEST(Net_PlayerNamesAreCleaned) {
  CHECK_EQ(net::CleanPlayerName("  Mac\n\x01 "), "Mac");
  CHECK_EQ(net::CleanPlayerName("Zo\xC3\xAB"), "Zo\xC3\xAB");
  CHECK_EQ(net::CleanPlayerName("\xC3"), "Player");
  CHECK_EQ(net::CleanPlayerName("a\xE2\x80\xAE" "b"), "ab");  // a right-to-left override
  CHECK_EQ(net::CleanPlayerName(std::string(31, 'x') + "\xC3\xAB"), std::string(31, 'x'));  // never half a character
}

SSX_TEST(Net_JoinMessageAndLeave) {
  FakeNetwork n;
  Session host = MakeHost(n), a = MakeGuest(n, 101, "A"), b = MakeGuest(n, 102, "B");
  Run(n, 1.0, {&host, &a, &b});
  CHECK(a.GetState() == Session::State::Open && b.GetState() == Session::State::Open);
  CHECK_EQ(host.Players().size(), 3u);
  CHECK_EQ(a.Players().size(), 3u);
  CHECK_EQ(b.Players().size(), 3u);
  CHECK(a.LocalId() != b.LocalId());
  Events(host);
  Events(a);
  Events(b);

  // One guest to the other goes by the host, which doesn't take it for its own; one to all reaches both.
  CHECK(a.Send(b.LocalId(), Number(5), Session::Delivery::Reliable));
  CHECK(a.Send(net::kEveryone, Number(6), Session::Delivery::Latest));
  CHECK(!a.Send(77, Number(7), Session::Delivery::Reliable));
  CHECK(!a.Send(net::kEveryone, std::vector<u8>(net::kMaxMessage + 1), Session::Delivery::Reliable));
  Run(n, 0.2, {&host, &a, &b});
  const auto atHost = EventsOf(host, SessionEvent::Kind::Message);
  const auto atB = EventsOf(b, SessionEvent::Kind::Message);
  CHECK(atHost.size() == 1 && NumberIn(atHost[0]) == 6 && atHost[0].player == a.LocalId());
  CHECK_EQ(atB.size(), 2u);
  for (const auto& e : atB) CHECK_EQ(e.player, a.LocalId());
  CHECK(EventsOf(a, SessionEvent::Kind::Message).empty());

  const net::PlayerId left = a.LocalId();
  a.Leave();
  Run(n, 0.2, {&host, &b});
  const auto gone = EventsOf(b, SessionEvent::Kind::PlayerLeft);
  CHECK(gone.size() == 1 && gone[0].player == left);
  CHECK_EQ(host.Players().size(), 2u);

  host.Leave();
  Run(n, 0.2, {&b});
  CHECK(b.GetState() == Session::State::Closed);
  CHECK_EQ(EventsOf(b, SessionEvent::Kind::Closed).size(), 1u);
}

SSX_TEST(Net_MessagesSurviveABadNetwork) {
  FakeNetwork n;
  n.delay = 0.05;
  n.jitter = 0.08;
  n.lossPercent = 25;
  n.doublePercent = 10;
  Session host = MakeHost(n), a = MakeGuest(n, 101, "A"), b = MakeGuest(n, 102, "B");
  Run(n, 4.0, {&host, &a, &b});
  CHECK(a.GetState() == Session::State::Open && b.GetState() == Session::State::Open);
  Events(b);
  for (u32 i = 0; i < 1000; ++i) {  // more than can be on its way at once
    CHECK(a.Send(b.LocalId(), Number(i), Session::Delivery::Reliable));
  }
  u32 state = 1000000;
  u32 lastState = 0;
  std::vector<u32> got;
  for (int frame = 0; frame < 60 * 20; ++frame) {
    a.Send(net::kEveryone, Number(++state), Session::Delivery::Latest);
    Run(n, 1.0 / 60.0, {&host, &a, &b});
    for (const SessionEvent& e : EventsOf(b, SessionEvent::Kind::Message)) {
      const u32 v = NumberIn(e);
      if (v < 1000000) {
        got.push_back(v);
      } else {
        CHECK(v > lastState);
        lastState = v;
      }
    }
  }
  CHECK_EQ(got.size(), 1000u);
  for (u32 i = 0; i < got.size(); ++i) CHECK_EQ(got[i], i);
  CHECK(lastState > state - 60);
  const double trip = a.RoundTrip(net::kHostId).value_or(0.0);
  CHECK(trip > 0.10 && trip < 0.30);
}

SSX_TEST(Net_RefusesFullAndOtherVersions) {
  FakeNetwork n;
  Session host = MakeHost(n, 2), a = MakeGuest(n, 101, "A"), other = MakeGuest(n, 103, "C", "v2");
  Run(n, 0.5, {&host, &a, &other});
  Session late = MakeGuest(n, 102, "B");
  Run(n, 0.5, {&host, &a, &late});
  CHECK(a.GetState() == Session::State::Open);
  CHECK(late.GetState() == Session::State::Closed && other.GetState() == Session::State::Closed);
  const auto full = EventsOf(late, SessionEvent::Kind::Closed), version = EventsOf(other, SessionEvent::Kind::Closed);
  CHECK(full.size() == 1 && version.size() == 1 && full[0].reason != version[0].reason);
}

SSX_TEST(Net_NoticesSilence) {
  FakeNetwork n;
  Session host = MakeHost(n), a = MakeGuest(n, 101, "A");
  Session nobody = Session::Join(std::make_unique<FakeTransport>(n, u16{105}), {1, 999}, {"N", "v1"});
  Run(n, 1.0, {&host, &a, &nobody});
  n.lossPercent = 100;
  Run(n, 12.0, {&host, &a, &nobody});
  CHECK_EQ(host.Players().size(), 1u);
  CHECK(host.GetState() == Session::State::Open);
  CHECK(a.GetState() == Session::State::Closed);
  CHECK(nobody.GetState() == Session::State::Closed);
}

SSX_TEST(Net_ADroppedPlayerCanComeBack) {
  FakeNetwork n;
  Session host = MakeHost(n);
  net::PlayerId first = net::kNobody;
  {
    Session a = MakeGuest(n, 101, "A");
    Run(n, 0.5, {&host, &a});
    first = a.LocalId();
    n.lossPercent = 100;  // its program is gone without a word
  }
  n.lossPercent = 0;
  Session again = MakeGuest(n, 101, "A");
  Run(n, 4.0, {&host, &again});
  CHECK(again.GetState() == Session::State::Open);
  CHECK_EQ(host.Players().size(), 2u);
  CHECK(again.LocalId() != first);
}

SSX_TEST(Net_SurvivesDamagedPackets) {
  FakeNetwork n;
  Session host = MakeHost(n), a = MakeGuest(n, 101, "A");
  Run(n, 0.5, {&host, &a});
  // Damaged copies of real packets, from strangers and from the player's own address.
  constexpr size_t kHeader = 15;
  std::mt19937 random(3);
  for (int i = 0; i < 5000; ++i) {
    a.Send(net::kEveryone, Number(1), i % 2 ? Session::Delivery::Reliable : Session::Delivery::Latest);
    a.Update(n.now);
    n.now += 0.001;
    if (n.flying.empty()) continue;
    FakeNetwork::Packet bad = n.flying.back();
    for (int k = 0; k < 3 && bad.data.size() > kHeader; ++k) {
      bad.data[kHeader + random() % (bad.data.size() - kHeader)] = static_cast<u8>(random());
    }
    if (random() % 3 == 0) bad.data.resize(random() % (bad.data.size() + 1));
    if (random() % 2 == 0) bad.from = {9, static_cast<u16>(random())};
    n.flying.push_back(std::move(bad));
    host.Update(n.now);
  }
  Run(n, 0.5, {&host, &a});
  for (const SessionEvent& e : Events(host)) CHECK(e.data.size() <= net::kMaxMessage);
  CHECK(host.GetState() == Session::State::Open);
  CHECK(a.GetState() == Session::State::Open);
}

// Over real sockets, on this machine only.
SSX_TEST(Net_UdpOnLoopback) {
  auto hostSocket = platform::OpenUdpSocket(0, true);
  auto guestSocket = platform::OpenUdpSocket(0, true);
  CHECK(hostSocket && guestSocket);
  if (!hostSocket || !guestSocket) return;
  const u16 port = hostSocket->Port();
  const auto address = platform::ResolveAddress(" 127.0.0.1:" + std::to_string(port), net::kDefaultPort);
  CHECK(address.has_value() && address->ip == 0x7F000001 && address->port == port);
  CHECK(!platform::ResolveAddress("127.0.0.1:x", 1));
  CHECK(!platform::ResolveAddress("", 1));
  CHECK(!platform::ResolveAddress("1.2.3.4:99999", 1));
  if (!address) return;
  Session host = Session::Host(net::MakeUdpTransport(std::move(hostSocket)), {"Host", "v1"});
  Session guest = Session::Join(net::MakeUdpTransport(std::move(guestSocket)), *address, {"Guest", "v1"});
  bool got = false, sent = false;
  for (const double end = platform::NowSeconds() + 5.0; !got && platform::NowSeconds() < end;) {
    host.Update(platform::NowSeconds());
    guest.Update(platform::NowSeconds());
    if (!sent && guest.GetState() == Session::State::Open) {
      sent = guest.Send(net::kHostId, Number(42), Session::Delivery::Reliable);
    }
    for (const SessionEvent& e : EventsOf(host, SessionEvent::Kind::Message)) got = NumberIn(e) == 42;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  CHECK(got);
}
