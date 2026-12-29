#include "ssx/net/relay.h"

#include "seal.h"

#include "ssx/net/session.h"

#include <algorithm>

namespace ssx::net {
namespace {

constexpr size_t kHeader = 18;  // version and type, connection (8), counter (8), slot; what is sealed follows
constexpr u8 kVersion = 1;
constexpr double kAliveEvery = 1.0, kMeasureEvery = 0.26;  // no more than 4 a second
constexpr double kLostAfter = 10.0;
static_assert(kRelayExtra == kHeader + kSealSize);

void PutU64(std::vector<u8>& out, u64 v) {
  for (int i = 0; i < 8; ++i) out.push_back(static_cast<u8>(v >> (8 * i)));
}
u64 GetU64(const u8* p) {
  u64 v = 0;
  for (int i = 7; i >= 0; --i) v = (v << 8) | p[i];
  return v;
}
SealNonce NonceOf(u64 counter) {
  SealNonce nonce{};
  for (size_t i = 0; i < 8; ++i) nonce[i] = static_cast<u8>(counter >> (8 * i));
  return nonce;
}

class RelayTransport final : public Transport {
public:
  explicit RelayTransport(std::shared_ptr<RelayLine> line) : line_(std::move(line)) {}
  void Send(const platform::NetAddress& to, std::span<const u8> packet) override {
    if (const std::optional<u8> slot = RelaySlot(to)) line_->Send(*slot, packet);
  }
  bool Receive(platform::NetAddress& from, std::vector<u8>& packet) override {
    u8 slot = 0;
    if (!line_->Receive(slot, packet)) return false;
    from = RelayAddress(slot);
    return true;
  }

private:
  std::shared_ptr<RelayLine> line_;
};

}  // namespace

RelayLine::RelayLine(std::unique_ptr<Transport> under, const platform::NetAddress& relay, const RelayTicket& ticket, bool onlyMeasures)
    : under_(std::move(under)), relay_(relay), ticket_(ticket), onlyMeasures_(onlyMeasures), roundTrip_(onlyMeasures ? 0.0 : 2.0) {}

RelayLine::~RelayLine() {
  if (end_ != End::None) return;
  for (int i = 0; i < 3; ++i) Put(Type::Leave, 0, {});  // one may get lost
}

void RelayLine::Update(double now) {
  if (end_ != End::None) return;
  // A machine that stood still, such as while loading, hears nothing either.
  if (now_ < 0.0) heard_ = now;
  else if (now - now_ > 1.0) heard_ += now - now_;
  now_ = now;
  roundTrip_.Look(now);
  if (now - heard_ > kLostAfter) return void(end_ = End::Lost);
  if (aliveAt_ >= 0.0 && now - aliveAt_ < (onlyMeasures_ ? kMeasureEvery : kAliveEvery)) return;
  aliveAt_ = now;
  std::vector<u8> when;  // comes back as it is
  PutU64(when, static_cast<u64>(now * 1e6));
  Put(Type::Alive, 0, when);
}

void RelayLine::Put(Type type, u8 slot, std::span<const u8> contents) {
  std::vector<u8> packet;
  packet.reserve(contents.size() + kRelayExtra);
  packet.push_back(static_cast<u8>((kVersion << 4) | static_cast<u8>(type)));
  PutU64(packet, ticket_.connection);
  PutU64(packet, ++sent_);
  packet.push_back(slot);
  Seal(ticket_.sendKey, NonceOf(sent_), contents, packet);
  under_->Send(relay_, packet);
}

void RelayLine::Send(u8 slot, std::span<const u8> packet) {
  if (end_ == End::None && packet.size() <= kMaxPacket) Put(Type::Data, slot, packet);
}

bool RelayLine::Fresh(u64 counter) {
  const u64 size = had_.size();
  if (counter == 0 || counter + size <= newest_) return false;
  if (counter > newest_) {
    if (counter - newest_ >= size) had_.reset();
    else for (u64 c = newest_ + 1; c < counter; ++c) had_.reset(c % size);
    newest_ = counter;
  } else if (had_.test(counter % size)) {
    return false;
  }
  had_.set(counter % size);
  return true;
}

bool RelayLine::Receive(u8& slot, std::vector<u8>& packet) {
  platform::NetAddress from;
  std::vector<u8> in;
  while (end_ == End::None && under_->Receive(from, in)) {
    if (from != relay_ || in.size() < kRelayExtra || in[0] >> 4 != kVersion || GetU64(&in[1]) != ticket_.connection) continue;
    const u64 counter = GetU64(&in[9]);
    // Only what is genuine counts as had.
    if (!Unseal(ticket_.receiveKey, NonceOf(counter), in, kHeader, packet) || !Fresh(counter)) continue;
    heard_ = now_;
    const Type type = static_cast<Type>(in[0] & 15);
    if (type == Type::Data) {
      slot = in[17];
      return true;
    }
    if (type == Type::Closed) {
      const u8 why = packet.empty() ? 0 : packet[0];
      end_ = why == 2 ? End::Removed : why == 3 ? End::Silent : why == 4 ? End::TooMuch : why == 5 ? End::Stopping : End::Over;
    }
    if (type == Type::Gone && ticket_.slot == 0 && in[17] != 0 && std::find(gone_.begin(), gone_.end(), in[17]) == gone_.end()) gone_.push_back(in[17]);
    if (type == Type::Alive && packet.size() == 8) {
      const double took = now_ - static_cast<double>(GetU64(packet.data())) / 1e6;
      if (took >= 0.0 && took < kLostAfter) roundTrip_.Add(now_, took);
    }
  }
  return false;
}

std::unique_ptr<Transport> MakeRelayTransport(std::shared_ptr<RelayLine> line) { return std::make_unique<RelayTransport>(std::move(line)); }
platform::NetAddress RelayHost() { return RelayAddress(0); }
platform::NetAddress RelayAddress(u8 slot) { return {0, static_cast<u16>(slot + 1)}; }  // no machine has 0.0.0.0
std::optional<u8> RelaySlot(const platform::NetAddress& address) {
  if (address.ip != 0 || address.port < 1 || address.port > 256) return std::nullopt;
  return static_cast<u8>(address.port - 1);
}

}  // namespace ssx::net
