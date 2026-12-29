#include "ssx/net/room_list.h"
#include "ssx/net/session.h"
#include "ssx/net/wire.h"
#include "ssx/platform/time.h"
#include "fake_network.h"
#include "test_framework.h"

#include "../engine/net/src/seal.h"
#include "ssx/core/sha256.h"
#include "ssx/net/relay.h"
#include "ssx/net/room_door.h"

#include <chrono>
#include <deque>
#include <format>
#include <optional>
#include <random>
#include <string>
#include <thread>

using namespace ssx;
using net::Session;
using net::SessionEvent;

using test::FakeNetwork;
using test::FakeTransport;

namespace {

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

  // Somebody else carries the packets and knows that one is gone: the others hear of it at once.
  Session c = MakeGuest(n, 103, "C");
  Run(n, 1.0, {&host, &b, &c});
  Events(b);
  const auto at = host.AddressOf(c.LocalId());
  CHECK(at && at->port == 103 && !host.AddressOf(host.LocalId()) && !b.AddressOf(c.LocalId()));
  b.Drop(*at);  // only the host's to say
  host.Drop({1, 999});
  CHECK_EQ(host.Players().size(), 3u);
  host.Drop(*at);
  Run(n, 0.2, {&host, &b});
  CHECK_EQ(EventsOf(b, SessionEvent::Kind::PlayerLeft).size(), 1u);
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
  CHECK(host.Players().size() == 2 && host.Quiet(a.LocalId()) && a.GetState() == Session::State::Open && a.Quiet(net::kHostId));
  Run(n, Session::kSilenceTimeout, {&host, &a});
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

// Out of reach for a while, and then back from another address: they are still who they were, and hear what they missed.
SSX_TEST(Net_ALostConnectionGoesOn) {
  FakeNetwork n;
  Session host = MakeHost(n), a = MakeGuest(n, 101, "A"), b = MakeGuest(n, 102, "B");
  Run(n, 1.0, {&host, &a, &b});
  const net::PlayerId id = a.LocalId();
  Events(a), Events(host);
  n.lossPercent = 100;
  Run(n, 20.0, {&a});
  CHECK(host.Send(net::kEveryone, Number(1), Session::Delivery::Reliable));
  CHECK(b.Send(id, Number(2), Session::Delivery::Reliable) && a.Send(net::kEveryone, Number(3), Session::Delivery::Reliable));
  n.lossPercent = 0;
  // Their router gives them another port from now on.
  const auto run = [&](double seconds) {
    for (const double end = n.now + seconds; n.now < end; n.now += 1.0 / 60.0) {
      a.Update(n.now);
      for (auto& p : n.flying) p.from.port = p.from.port == 101 ? u16{201} : p.from.port;
      host.Update(n.now), b.Update(n.now);
      for (auto& p : n.flying) p.to.port = p.to.port == 201 ? u16{101} : p.to.port;
    }
  };
  run(3.0);
  CHECK(a.GetState() == Session::State::Open && a.LocalId() == id && host.Players().size() == 3 && !host.Quiet(id));
  const auto atA = EventsOf(a, SessionEvent::Kind::Message), atHost = EventsOf(host, SessionEvent::Kind::Message);
  CHECK(atA.size() == 2 && atHost.size() == 1 && NumberIn(atHost[0]) == 3);
  // How much gets lost is noticed.
  n.lossPercent = 30;
  run(12.0);
  CHECK(host.Loss(id) > 0.1f && host.Loss(id) < 0.6f && a.Loss(net::kHostId) > 0.1f);
}

// Without the host those who want to go on do, with the first of them as the host; nobody else is told where they are.
SSX_TEST(Net_AnotherBecomesTheHost) {
  for (const bool said : {true, false}) {
    FakeNetwork n;
    n.delay = 0.03, n.jitter = 0.02, n.lossPercent = 10;
    std::optional<Session> host(MakeHost(n));
    Session a = MakeGuest(n, 101, "A"), b = MakeGuest(n, 102, "B"), c = MakeGuest(n, 103, "C");
    b.SetGoesOn(true), c.SetGoesOn(true);
    Run(n, 1.0, {&*host, &a, &b, &c});
    b.SetGoesOn(true), c.SetGoesOn(true);
    Run(n, 1.0, {&*host, &a, &b, &c});
    // One who only loses their own connection doesn't become the host.
    for (const double end = n.now + 14.0; n.now < end; n.now += 1.0 / 60.0) {
      b.Update(n.now);
      std::erase_if(n.flying, [](const FakeNetwork::Packet& p) { return p.from.port == 102 || p.to.port == 102; });
      host->Update(n.now), a.Update(n.now), c.Update(n.now);
      std::erase_if(n.flying, [](const FakeNetwork::Packet& p) { return p.from.port == 102 || p.to.port == 102; });
    }
    CHECK(!b.IsHost());
    Run(n, 2.0, {&*host, &a, &b, &c});
    CHECK(!b.IsHost() && !b.Quiet(net::kHostId) && host->Players().size() == 4);
    Events(a), Events(b), Events(c);
    if (said) host->Leave();
    else n.lossPercent = 10;
    for (const double end = n.now + (said ? 14.0 : 70.0); n.now < end; n.now += 1.0 / 60.0) {
      a.Update(n.now), b.Update(n.now), c.Update(n.now);
      for (const FakeNetwork::Packet& p : n.flying) CHECK(p.to.port != 101 || p.from.port == 100);  // who doesn't go on is left alone
    }
    CHECK(a.GetState() == Session::State::Closed);
    CHECK(b.IsHost() != c.IsHost() && b.HostId() == c.HostId() && b.Players().size() == 2 && c.Players().size() == 2);
    CHECK(EventsOf(b, SessionEvent::Kind::HostChanged).size() == (b.IsHost() ? 2u : 1u));
    CHECK(c.Send(b.LocalId(), Number(9), Session::Delivery::Reliable) && b.Send(net::kEveryone, Number(8), Session::Delivery::Latest));
    Session late = Session::Join(std::make_unique<FakeTransport>(n, u16{110}), {1, static_cast<u16>(b.IsHost() ? 102 : 103)}, {"D", "v1"});
    Run(n, 2.0, {&b, &c, &late});
    CHECK(EventsOf(b, SessionEvent::Kind::Message).size() == 1 && late.GetState() == Session::State::Open && late.Players().size() == 3 && c.Players().size() == 3);
    CHECK(late.LocalId() != net::kHostId && late.HostId() == b.HostId());
  }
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

// Only machines of the same network find a room, and what they hear of it is checked.
SSX_TEST(PublicRoomsAreFound) {
  using namespace net;
  constexpr u32 kHere = 0xC0A80005, kFaraway = 0x08080808;
  struct Wire final : Transport {
    std::vector<std::pair<platform::NetAddress, std::vector<u8>>>*in, *out;
    platform::NetAddress me;
    void Send(const platform::NetAddress& to, std::span<const u8> p) override {
      if (to.port == kFirstRoomPort || to.port == 5000) out->push_back({me, {p.begin(), p.end()}});
    }
    bool Receive(platform::NetAddress& from, std::vector<u8>& p) override {
      if (in->empty()) return false;
      from = in->front().first, p = in->front().second;
      in->erase(in->begin());
      return true;
    }
  };
  std::vector<std::pair<platform::NetAddress, std::vector<u8>>> asked, answered;
  auto a = std::make_unique<Wire>(), b = std::make_unique<Wire>();
  a->in = &asked, a->out = &answered, a->me = {kHere, kFirstRoomPort};
  b->in = &answered, b->out = &asked, b->me = {kHere + 1, 5000};
  RoomAnswerer host(std::move(a));
  RoomFinder finder(std::move(b), {0xFFFFFFFF}, 7);
  RoomInfo room{.name = "Friday\n night", .host = "Ann", .compatibility = "v1", .playId = "ssx3", .courseId = "ssx3/course/ARA1", .event = 1, .players = 2, .most = 6, .port = 27020};
  finder.Update(1.0);
  const auto question = asked;
  host.Update(1.0, room);
  CHECK(answered.size() == 1 && answered[0].second.size() <= question.at(0).second.size());
  const auto answer = answered.at(0);
  finder.Update(1.1);
  CHECK(finder.Rooms().size() == 1 && finder.Rooms()[0].address == (platform::NetAddress{kHere, 27020}) && finder.Rooms()[0].room.courseId == room.courseId);
  CHECK(finder.Rooms()[0].room.name.find('\n') == std::string::npos);
  // Questions from the internet, and short ones, get no answer; nor does an answer to another question count.
  asked = {{{kFaraway, 5000}, question[0].second}, {{kHere + 1, 5000}, {question[0].second.begin(), question[0].second.begin() + 9}}};
  host.Update(1.2, room);
  CHECK(answered.empty());
  finder.Update(20.0);
  CHECK(finder.Rooms().empty());
  answered = {answer};
  finder.Update(20.1);
  CHECK(finder.Rooms().empty());
  // Damaged ones are dropped.
  asked.clear();
  finder.Update(30.0);
  asked.erase(asked.begin() + 1, asked.end());
  host.Update(30.0, room);
  const auto good = answered.at(0);
  answered.clear();
  for (size_t n = 0; n < good.second.size(); ++n) answered.push_back({good.first, {good.second.begin(), good.second.begin() + static_cast<std::ptrdiff_t>(n)}});
  finder.Update(30.1);
  CHECK(finder.Rooms().empty());
}

using namespace ssx::net;

// What golang.org/x/crypto/chacha20poly1305 makes of the same (NewX).
SSX_TEST(PacketsForTheRelayAreSealed) {
  constexpr std::pair<size_t, const char*> kRight[] = {{0, "570fcff6961719b5"}, {1, "48e10ad48d70484e"}, {15, "34b43aff814c970d"}, {16, "d0c368f33f749b0b"}, {17, "5258aaca12af0a14"},
                                                       {63, "79ea0fc162c52f91"}, {64, "0ad0fa7df501e0f3"}, {65, "e0314149fab5ca2f"}, {127, "1a8840d0796f5f93"}, {1200, "53797ee3630e4472"}};
  for (const auto& [size, right] : kRight) {
    SealKey key;
    SealNonce nonce;
    std::vector<u8> packet(18), plain(size), back;
    for (size_t i = 0; i < key.size(); ++i) key[i] = static_cast<u8>(200 + i * 7 + size);
    for (size_t i = 0; i < nonce.size(); ++i) nonce[i] = static_cast<u8>(255 - i * 3);
    for (size_t i = 0; i < packet.size(); ++i) packet[i] = static_cast<u8>(i * 11);
    for (size_t i = 0; i < plain.size(); ++i) plain[i] = static_cast<u8>(255 - i * 5);
    Seal(key, nonce, plain, packet);
    const auto sum = Sha256::Of(packet.data(), packet.size());
    std::string text;
    for (size_t i = 0; i < 8; ++i) text += std::format("{:02x}", sum[i]);
    CHECK_EQ(text, std::string(right));
    CHECK(Unseal(key, nonce, packet, 18, back) && back == plain);
    for (const size_t at : {size_t{0}, size_t{17}, packet.size() - 17, packet.size() - 1}) {
      packet[at] ^= 1;
      CHECK(!Unseal(key, nonce, packet, 18, back) && back.empty());
      packet[at] ^= 1;
    }
    CHECK(!Unseal(key, nonce, std::span(packet).first(33), 18, back));
  }
}

// A room on somebody's own machine: its players use what they use for the relay, and nobody else gets a word out of it.
SSX_TEST(ADoorOnlyOpensToWhoWasLetIn) {
  FakeNetwork n;
  const platform::NetAddress here{1, 50};
  RoomDoor door(std::make_unique<FakeTransport>(n, here.port));
  const auto ticket = [](u8 slot, u8 key) {
    RelayTicket t{.connection = u64{slot} * 1000, .slot = slot};
    t.sendKey.fill(key), t.receiveKey.fill(static_cast<u8>(key + 1));
    return t;
  };
  const auto guest = [](const RelayTicket& t) { return DoorGuest{t.slot, t.connection, t.receiveKey, t.sendKey}; };
  const RelayTicket one = ticket(1, 10), two = ticket(2, 20), stranger = ticket(3, 30), looks = ticket(255, 40);
  RelayTicket wrong = two;
  wrong.sendKey.fill(99);
  auto a = std::make_unique<RelayLine>(std::make_unique<FakeTransport>(n, u16{51}), here, one);
  RelayLine b(std::make_unique<FakeTransport>(n, u16{52}), here, two), c(std::make_unique<FakeTransport>(n, u16{53}), here, stranger), d(std::make_unique<FakeTransport>(n, u16{54}), here, wrong), e(std::make_unique<FakeTransport>(n, u16{55}), here, looks);
  const std::array<DoorGuest, 3> guests{guest(one), guest(two), guest(looks)};
  door.SetGuests(guests);
  platform::NetAddress from;
  std::vector<u8> packet;
  u8 slot = 9;
  std::vector<std::vector<u8>> came, heard;  // by the room, and by the second player
  double now = 0.0;
  const auto run = [&](double seconds) {
    for (const double end = now + seconds; now < end; now += 0.05) {
      n.now = now;
      door.Update(now);
      while (door.Receive(from, packet)) {
        came.push_back(packet);
        CHECK(from == RelayAddress(1) || from == RelayAddress(2));
      }
      for (RelayLine* l : {a.get(), &b, &c, &d, &e}) {
        if (l) l->Update(now);
      }
      CHECK(!c.Receive(slot, packet) && !d.Receive(slot, packet) && !e.Receive(slot, packet) && !(a && a->Receive(slot, packet)));
      while (b.Receive(slot, packet)) heard.push_back(packet);
    }
  };
  run(1.0);
  CHECK(a->Answered() && b.Answered() && e.Answered() && !c.Answered() && !d.Answered());
  a->Send(0, std::vector<u8>{1}), b.Send(0, std::vector<u8>{2}), c.Send(0, std::vector<u8>{3}), d.Send(0, std::vector<u8>{4}), e.Send(0, std::vector<u8>{5});
  run(1.0);
  CHECK(came.size() == 2);
  door.Send(RelayAddress(2), std::vector<u8>{7});
  run(0.5);
  CHECK(heard == std::vector<std::vector<u8>>{{7}});
  a.reset();  // says that it leaves
  run(0.5);
  CHECK(door.TakeGone() == std::vector<u8>{1} && door.Left() == std::vector<u64>{1000} && door.TakeGone().empty());
  door.SetGuests(std::span(guests).subspan(0, 1));  // the server put the other one out
  run(0.5);
  CHECK(b.Ended() == RelayLine::End::Removed && door.TakeGone() == std::vector<u8>{2});
}

SSX_TEST(TheRelayIsTakenAtItsWordOnlyOnce) {
  struct Wire final : Transport {
    std::vector<std::vector<u8>>*sent, *comes;
    platform::NetAddress who{0x7F000001, 9};
    void Send(const platform::NetAddress&, std::span<const u8> p) override { sent->emplace_back(p.begin(), p.end()); }
    bool Receive(platform::NetAddress& from, std::vector<u8>& p) override {
      if (comes->empty()) return false;
      from = who, p = comes->front(), comes->erase(comes->begin());
      return true;
    }
  };
  std::vector<std::vector<u8>> sent, comes;
  auto wire = std::make_unique<Wire>();
  wire->sent = &sent, wire->comes = &comes;
  RelayTicket ticket{.connection = 0x0102030405060708, .slot = 1};
  ticket.sendKey.fill(1), ticket.receiveKey.fill(2);
  auto line = std::make_shared<RelayLine>(std::move(wire), platform::NetAddress{0x7F000001, 9}, ticket);
  const auto says = [&](u8 type, u64 counter, u8 slot, std::vector<u8> what) {
    std::vector<u8> p{static_cast<u8>(0x10 | type), 8, 7, 6, 5, 4, 3, 2, 1};
    SealNonce nonce{};
    for (int i = 0; i < 8; ++i) p.push_back(static_cast<u8>(counter >> (8 * i))), nonce[static_cast<size_t>(i)] = p.back();
    p.push_back(slot);
    Seal(ticket.receiveKey, nonce, what, p);
    return p;
  };
  line->Update(0.0);
  CHECK(sent.size() == 1 && sent[0].size() == kRelayExtra + 8 && sent[0][0] == 0x12 && sent[0][1] == 8);  // Alive, at once
  const auto session = MakeRelayTransport(line);
  session->Send(RelayHost(), std::vector<u8>{1, 2, 3});
  CHECK(sent.size() == 2 && sent[1][0] == 0x11 && sent[1][9] == 2 && sent[1][17] == 0);

  platform::NetAddress from;
  std::vector<u8> packet;
  std::vector<u8> bad = says(1, 6, 0, {9});
  bad.back() ^= 1;
  comes = {says(1, 5, 3, {7}), says(1, 5, 3, {7}), bad, {}, {1, 2}, says(1, 4, 0, {8}), says(1, 3000, 0, {6}), says(1, 6, 0, {5})};
  CHECK(session->Receive(from, packet) && packet == std::vector<u8>{7} && from != RelayHost());
  CHECK(session->Receive(from, packet) && packet == std::vector<u8>{8} && from == RelayHost());  // late, but new; the one again and the bad one are left out
  CHECK(session->Receive(from, packet) && packet == std::vector<u8>{6});
  CHECK(!session->Receive(from, packet));  // far too late
  comes = {says(4, 3001, 2, {})};
  CHECK(!session->Receive(from, packet) && line->TakeGone().empty());  // that is for the host to hear
  // What Alive brings comes back as it was: the time it was sent. Anything else says nothing.
  line->Update(0.25);
  comes = {says(2, 3003, 0, {1, 2, 3}), says(2, 3004, 0, std::vector<u8>(8, 0xFF))};
  CHECK(!session->Receive(from, packet) && !line->Answered());
  comes = {says(2, 3005, 0, std::vector<u8>(8, 0))};
  CHECK(!session->Receive(from, packet) && line->Answered() && !line->RoundTrip());  // no number yet from the first moments
  // Answers that lay unread while either machine loaded something don't count as the way being long.
  {
    net::RoundTripMeter meter;
    meter.Look(0.0);
    meter.Look(2.0);
    meter.Add(2.0, 1.5);
    CHECK(!meter.Best());
    for (double now = 2.0; now < 3.9; now += 0.1) meter.Look(now), meter.Add(now, 1.4);
    CHECK(!meter.Best());  // it had only just begun
    for (double now = 4.0; now < 11.0; now += 0.1) meter.Look(now), meter.Add(now, now < 5.0 ? 1.0e-3 : now < 6.0 ? 0.9 : 0.2);
    CHECK(meter.Best() && std::abs(*meter.Best() - 0.2) < 1e-9);
  }
  for (double t = 0.5; t < 9.0; t += 0.5) line->Update(t);
  CHECK(line->Ended() == RelayLine::End::None);
  comes = {says(5, 3006, 0, {2})};
  CHECK(!session->Receive(from, packet) && line->Ended() == RelayLine::End::Removed);

  ticket.slot = 0;  // they host
  auto hosts = std::make_unique<Wire>();
  hosts->sent = &sent, hosts->comes = &comes;
  RelayLine host(std::move(hosts), platform::NetAddress{0x7F000001, 9}, ticket);
  host.Update(0.0);
  comes = {says(4, 1, 2, {}), says(4, 2, 2, {}), says(4, 3, 0, {})};  // said more than once, as it can get lost
  u8 slot = 0;
  CHECK(!host.Receive(slot, packet) && host.TakeGone() == std::vector<u8>{2} && host.TakeGone().empty());
  CHECK(RelaySlot(RelayAddress(255)) == 255 && !RelaySlot({1, 3}) && !RelaySlot({0, 0}));
}
