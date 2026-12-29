#include "ssx/net/room_list.h"

#include "ssx/net/session.h"
#include "ssx/net/wire.h"

#include <algorithm>
#include <cmath>

namespace ssx::net {
namespace {

constexpr u32 kAsks = 0x3F525353, kAnswers = 0x21525353;  // "SSR?" and "SSR!"
constexpr u8 kVersion = 1;
// A question is as long as an answer may be, so that nobody can use the answers to flood somebody else.
constexpr size_t kLongest = 420;
constexpr int kAnswersASecond = 40;
constexpr size_t kMostRooms = 100;

// Ids and versions: printable, and not endless.
std::string Plain(std::string text, size_t most) {
  if (text.size() > most || !std::all_of(text.begin(), text.end(), [](char c) { return c >= 0x20 && c < 0x7F; })) text.clear();
  return text;
}
std::string_view Cut(std::string_view text, size_t most) { return text.substr(0, most); }

}  // namespace

bool OnThisNetwork(u32 ip) {
  return (ip >> 24) == 127 || (ip >> 24) == 10 || (ip >> 20) == 0xAC1 || (ip >> 16) == 0xC0A8 || (ip >> 16) == 0xA9FE;
}

void RoomAnswerer::Update(double now, const RoomInfo& room) {
  if (now - from_ >= 1.0) from_ = now, answers_ = 0;
  platform::NetAddress from;
  std::vector<u8> packet;
  for (int i = 0; i < 100 && transport_->Receive(from, packet); ++i) {
    Reader in(packet);
    const u32 what = in.U32();
    const u8 version = in.U8();
    const u32 nonce = in.U32();
    if (what != kAsks || version != kVersion || packet.size() < kLongest || !OnThisNetwork(from.ip) || ++answers_ > kAnswersASecond) continue;
    std::vector<u8> out;
    Writer w(out);
    w.U32(kAnswers), w.U8(kVersion), w.U32(nonce);
    w.U16(room.port), w.U8(room.event), w.U8(room.players), w.U8(room.most), w.U8(room.racing ? 1 : 0);
    w.Text(Cut(room.compatibility, 48)), w.Text(Cut(room.name, 96)), w.Text(Cut(room.host, 32)), w.Text(Cut(room.playId, 32)), w.Text(Cut(room.courseId, 64));
    if (out.size() <= kLongest) transport_->Send(from, out);
  }
}

void RoomFinder::Update(double now) {
  if (asked_ < 0.0 || now - asked_ >= kAskEvery) {
    asked_ = now;
    ++nonce_;
    std::vector<u8> out;
    Writer w(out);
    w.U32(kAsks), w.U8(kVersion), w.U32(nonce_);
    out.resize(kLongest);
    for (const u32 ip : everybody_) {
      for (int i = 0; i < kRoomPorts; ++i) transport_->Send({ip, static_cast<u16>(kFirstRoomPort + i)}, out);
    }
  }
  platform::NetAddress from;
  std::vector<u8> packet;
  for (int i = 0; i < 200 && transport_->Receive(from, packet); ++i) {
    Reader in(packet);
    const u32 what = in.U32();
    const u8 version = in.U8();
    const u32 nonce = in.U32();
    if (what != kAnswers || version != kVersion || nonce != nonce_ || !OnThisNetwork(from.ip)) continue;
    Found f;
    RoomInfo& r = f.room;
    r.port = in.U16(), r.event = in.U8(), r.players = in.U8(), r.most = in.U8(), r.racing = in.U8() != 0;
    r.compatibility = Plain(in.Text(), 48);
    const std::string name = in.Text(), host = in.Text();
    r.playId = Plain(in.Text(), 32), r.courseId = Plain(in.Text(), 64);
    if (!in.Ok() || r.port == 0 || r.compatibility.empty()) continue;
    if (!name.empty()) r.name = CleanPlayerName(name);
    r.host = CleanPlayerName(host);
    f.address = {from.ip, r.port};
    f.heard = now;
    f.ping = static_cast<int>(std::lround((now - asked_) * 1000.0));
    const auto known = std::find_if(rooms_.begin(), rooms_.end(), [&](const Found& k) { return k.address == f.address; });
    if (known != rooms_.end()) f.ping = std::min(f.ping, known->ping + 5), *known = std::move(f);
    else if (rooms_.size() < kMostRooms) rooms_.push_back(std::move(f));
  }
  std::erase_if(rooms_, [&](const Found& f) { return now - f.heard > kForgetAfter; });
}

}  // namespace ssx::net
