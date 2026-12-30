// What is sent, as a Party::Note. It starts with what it is (u8).
//   Offer  to all: whether the sender shares at all (u8), then whose outfit it is (text, empty for none), its hash (32 bytes), its size (u32), and in
//          a party on the server the sender's slot there (u8), by which to ask the server for it; then there is no Ask and no Piece
//   Ask    to who offered it: the hash (32 bytes), from which byte (u32)
//   Piece  back: the hash, from which byte, and the bytes: kPiece of them, or what is left
// An outfit is packed as: how many pictures (u8), then for each its number among the character's own (u8), its width and height (u16
// each), and how many bytes follow (u32), which unpack to one byte for each pixel, whether it is another than the game's, and then all
// pixels (RGBA), 0 where they are the game's. There is one way only to write the same thing, up to the packing: the numbers go up, whether
// it is another is 0 or 1, and no picture is without one.
#include "ssx/online/outfit_share.h"

#include "ssx/core/packed_image.h"
#include "ssx/core/sha256.h"
#include "ssx/net/wire.h"
#include "ssx/vfs/deflate.h"

#include <algorithm>
#include <cstdlib>
#include <tuple>

namespace ssx::online {
namespace {

constexpr u32 kLongestSide = 512;  // of a picture that is sent
constexpr size_t kMostPictures = 16;
// How far a channel can be from the game's own and still be that: painting changes the range of the colours there and back.
constexpr int kAlike = 4;

enum : u8 { kOffer = 1, kAsk, kPiece };
constexpr size_t kPieceSize = 1000;
constexpr size_t kAhead = 16 * kPieceSize;  // asked for at once, so that whatever else has to be sent never waits long
constexpr double kAskAgain = 5.0;           // seconds without an answer
constexpr int kMostAnswers = 64;            // to one player in a frame
constexpr size_t kHash = std::tuple_size_v<Sha256::Digest>;
constexpr size_t kLongestId = 200;
constexpr double kGetAgain = 5.0;  // seconds until the server is asked once more for what it didn't have
constexpr int kMostTries = 4;

std::string HashOf(std::span<const u8> bytes) {
  return Sha256::ToHex(Sha256::Of(bytes.data(), bytes.size()));
}

void PutHash(net::Writer& w, const std::string& hex) {
  for (size_t i = 0; i < kHash; ++i) w.U8(static_cast<u8>(std::strtoul(hex.substr(i * 2, 2).c_str(), nullptr, 16)));
}

std::string GetHash(net::Reader& r) {
  Sha256::Digest digest{};
  const std::span<const u8> bytes = r.Bytes(kHash);
  std::copy(bytes.begin(), bytes.end(), digest.begin());
  return Sha256::ToHex(digest);
}

// One picture of those that were sent: `raw` as above.
struct Sent {
  u8 number = 0;
  u32 width = 0, height = 0;
  std::vector<u8> raw;
};

// Everything that can be said about it without the character's own pictures.
bool Read(std::span<const u8> packed, const OutfitLimits& limits, std::vector<Sent>& out, std::string* hash) {
  net::Reader r(packed);
  const size_t count = r.U8();
  if (packed.size() > limits.bytes || count == 0 || count > kMostPictures) return false;
  Sha256 sha;
  sha.Update(packed.data(), 1);
  size_t all = 0;
  for (size_t n = 0; n < count; ++n) {
    Sent s{.number = r.U8(), .width = r.U16(), .height = r.U16(), .raw = {}};
    const std::span<const u8> bytes = r.Bytes(r.U32());
    if (!r.Ok() || (n > 0 && s.number <= out.back().number)) return false;  // they come in order, so none is there twice
    if (s.width == 0 || s.height == 0 || s.width > kLongestSide || s.height > kLongestSide) return false;
    const size_t pixels = size_t{s.width} * s.height;
    if ((all += pixels) > limits.pixels) return false;
    s.raw.resize(pixels * 5);
    if (!vfs::Inflate(bytes, s.raw)) return false;
    bool any = false;
    for (size_t i = 0; i < pixels; ++i) {
      const u8* const is = &s.raw[pixels + i * 4];
      if (s.raw[i] > 1 || (s.raw[i] == 0 && std::any_of(is, is + 4, [](u8 b) { return b != 0; }))) return false;
      any |= s.raw[i] == 1;
    }
    if (!any) return false;
    std::vector<u8> head;
    net::Writer w(head);
    w.U8(s.number), w.U16(static_cast<u16>(s.width)), w.U16(static_cast<u16>(s.height));
    sha.Update(head.data(), head.size());
    sha.Update(s.raw.data(), s.raw.size());
    out.push_back(std::move(s));
  }
  if (!r.AtEnd()) return false;
  if (hash) *hash = Sha256::ToHex(sha.Finish());
  return true;
}

std::vector<u8> Pack(std::span<const OutfitTexture> own, const std::map<std::string, Image>& pictures) {
  std::vector<u8> out{0};
  net::Writer w(out);
  for (size_t number = 0; number < own.size() && number < 256; ++number) {
    const auto of = pictures.find(own[number].Key());
    if (of == pictures.end() || of->second.Empty() || own[number].picture.Empty() || out[0] == kMostPictures) continue;
    Image picture = of->second;
    while (std::max(picture.width, picture.height) > kLongestSide) HalveImage(picture);
    const Image game = Scaled(own[number].picture, picture.width, picture.height);
    const size_t pixels = size_t{picture.width} * picture.height;
    std::vector<u8> raw(pixels * 5, 0);
    bool any = false;
    for (size_t i = 0; i < pixels; ++i) {
      const u8 *const is = &picture.rgba[i * 4], *const was = &game.rgba[i * 4];
      if (std::equal(is, is + 4, was, [](u8 a, u8 b) { return std::abs(a - b) <= kAlike; })) continue;
      raw[i] = 1, any = true;
      std::copy(is, is + 4, &raw[pixels + i * 4]);
    }
    if (!any) continue;
    const std::vector<u8> packed = vfs::Deflate(raw);
    w.U8(static_cast<u8>(number));
    w.U16(static_cast<u16>(picture.width));
    w.U16(static_cast<u16>(picture.height));
    w.U32(static_cast<u32>(packed.size()));
    w.Bytes(packed);
    ++out[0];
  }
  return out[0] == 0 ? std::vector<u8>{} : out;
}

}  // namespace

std::vector<u8> PackOutfit(std::span<const OutfitTexture> own, const std::map<std::string, Image>& pictures, const OutfitLimits& limits) {
  std::map<std::string, Image> sent;
  for (const OutfitTexture& t : own) {
    const auto of = pictures.find(t.Key());
    if (of == pictures.end() || of->second.Empty() || t.picture.Empty()) continue;
    Image& picture = sent[t.Key()] = of->second;
    while (std::max(picture.width, picture.height) > kLongestSide) HalveImage(picture);
  }
  while (true) {
    size_t pixels = 0;
    Image* largest = nullptr;
    for (auto& [key, picture] : sent) {
      const size_t its = size_t{picture.width} * picture.height;
      pixels += its;
      if (!largest || its > size_t{largest->width} * largest->height) largest = &picture;
    }
    if (pixels <= limits.pixels) {
      std::vector<u8> out = Pack(own, sent);
      if (out.size() <= limits.bytes) return out;
    }
    if (std::max(largest->width, largest->height) <= 16) return {};
    HalveImage(*largest);
  }
}

std::string OutfitHash(std::span<const u8> packed, const OutfitLimits& limits) {
  std::vector<Sent> sent;
  std::string hash;
  return Read(packed, limits, sent, &hash) ? hash : std::string();
}

bool UnpackOutfit(std::span<const u8> packed, std::span<const OutfitTexture> own, std::map<std::string, Image>& pictures, const OutfitLimits& limits, std::string* hash) {
  pictures.clear();
  std::vector<Sent> sent;
  if (!Read(packed, limits, sent, hash)) return false;
  std::map<std::string, Image> read;
  for (const Sent& s : sent) {
    if (s.number >= own.size()) return false;
    if (own[s.number].picture.Empty()) continue;  // of a game that isn't here, on somebody who was made of several
    const size_t pixels = size_t{s.width} * s.height;
    Image picture = Scaled(own[s.number].picture, s.width, s.height);
    picture.detail.reset();  // a texture pack's, which doesn't have what they painted
    for (size_t i = 0; i < pixels; ++i) {
      if (s.raw[i]) std::copy_n(&s.raw[pixels + i * 4], 4, &picture.rgba[i * 4]);
    }
    read.insert_or_assign(own[s.number].Key(), std::move(picture));
  }
  pictures = std::move(read);
  return true;
}

void OutfitExchange::SetMine(const std::string& characterId, std::vector<u8> packed) {
  if (packed.size() > kDirectOutfits.bytes || characterId.size() > kLongestId) packed.clear();
  Outfit mine;
  if (!packed.empty()) mine = {characterId, HashOf(packed), std::move(packed)};
  if (mine.hash == mine_.hash && mine.characterId == mine_.characterId) return;
  mine_ = std::move(mine), changed_ = on_;
}

void OutfitExchange::SetMineThere(const std::string& characterId, const std::string& hash) {
  const bool good = hash.size() == kHash * 2 && characterId.size() <= kLongestId;
  mine_ = good ? Outfit{characterId, hash, {}} : Outfit{}, changed_ = on_;
}

std::optional<OutfitExchange::ToGet> OutfitExchange::Next() const {
  if (!on_ || !slot_) return std::nullopt;
  for (const auto& [id, o] : others_) {
    if (!o.refused && o.size > 0 && o.outfit.packed.empty() && now_ >= o.from) return ToGet{id, o.slot, o.outfit.hash};
  }
  return std::nullopt;
}

void OutfitExchange::Came(const ToGet& what, std::vector<u8> packed) {
  const auto known = others_.find(what.who);
  if (known == others_.end() || known->second.outfit.hash != what.hash) return;  // they have another one on by now
  Other& o = known->second;
  if (packed.empty() || packed.size() > kServerOutfits.bytes) {
    o.from = now_ + kGetAgain, o.refused = ++o.tries >= kMostTries;
  } else {
    o.size = packed.size(), o.outfit.packed = std::move(packed);
  }
}

std::vector<OutfitExchange::ToGet> OutfitExchange::Got() const {
  std::vector<ToGet> got;
  for (const auto& [id, o] : others_) {
    if (slot_ && !o.refused && !o.outfit.packed.empty()) got.push_back({id, o.slot, o.outfit.hash});
  }
  return got;
}

void OutfitExchange::Gone(const ToGet& what) {
  if (const auto o = others_.find(what.who); o != others_.end() && o->second.outfit.hash == what.hash) Refuse(what.who);
}

void OutfitExchange::Tell(Party& party, net::PlayerId to) const {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kOffer);
  w.U8(on_ ? 1 : 0);
  if (on_) {
    w.Text(mine_.characterId);
    PutHash(w, mine_.hash.empty() ? std::string(kHash * 2, '0') : mine_.hash);
    w.U32(slot_ && !mine_.hash.empty() ? 1 : static_cast<u32>(mine_.packed.size()));  // the server's has the size it gives it
    if (slot_) w.U8(*slot_);
  }
  party.SendNote(to, out);
}

void OutfitExchange::Take(Party& party, const Party::Note& note) {
  net::Reader r(note.what);
  const u8 what = r.U8();
  if (what == kOffer) {
    const bool shares = r.U8() != 0;
    if (!shares) return void(others_.erase(note.from));
    std::string character = r.Text(), hash = GetHash(r);
    const size_t size = r.U32();
    const u8 slot = slot_ ? r.U8() : u8{0};
    if (!r.Ok() || character.size() > kLongestId || size > kDirectOutfits.bytes) return;
    Other& o = others_[note.from];
    if (o.outfit.hash == hash && o.outfit.characterId == character && (slot_ ? o.slot == slot : o.size == size)) return;
    o = {.outfit = {std::move(character), std::move(hash), {}}, .size = size, .heard = now_, .slot = slot};
    return;
  }
  const auto known = others_.find(note.from);
  if (!on_ || slot_ || known == others_.end()) return;
  Other& o = known->second;
  const std::string hash = GetHash(r);
  const size_t from = r.U32();
  if (!r.Ok()) return;
  if (what == kAsk) {
    if (hash != mine_.hash || from >= mine_.packed.size() || party.GetStage() != Party::Stage::Lobby || ++o.answers > kMostAnswers) return;
    std::vector<u8> out;
    net::Writer w(out);
    w.U8(kPiece);
    PutHash(w, hash);
    w.U32(static_cast<u32>(from));
    w.Bytes(std::span(mine_.packed).subspan(from, std::min(kPieceSize, mine_.packed.size() - from)));
    party.SendNote(note.from, out);
  } else if (what == kPiece) {
    std::vector<u8>& got = o.outfit.packed;
    if (hash != o.outfit.hash || from != got.size() || from >= o.size) return;  // of an earlier one, or once more
    const std::span<const u8> bytes = r.Bytes(std::min(kPieceSize, o.size - from));
    if (!r.Ok() || !r.AtEnd()) return;
    got.insert(got.end(), bytes.begin(), bytes.end());
    o.heard = now_;
    if (got.size() == o.size && HashOf(got) != hash) o.refused = true, got.clear();
  }
}

void OutfitExchange::Update(Party& party, bool on, double now, std::optional<u8> slot) {
  now_ = now, slot_ = slot;
  if (on != on_) on_ = on, changed_ = true;
  for (auto& [id, o] : others_) o.answers = 0;
  for (const Party::Note& note : party.TakeNotes()) Take(party, note);

  const auto here = [&](net::PlayerId id) { return party.Find(id) != nullptr; };
  std::erase_if(others_, [&](const auto& o) { return !here(o.first); });
  std::erase_if(told_, [&](net::PlayerId id) { return !here(id); });
  if (changed_) told_.clear();
  for (const PartyMember& m : party.Members()) {
    if (m.computer || m.id == party.Me() || std::find(told_.begin(), told_.end(), m.id) != told_.end()) continue;
    if (on_ || changed_) Tell(party, m.id);
    told_.push_back(m.id);
  }
  changed_ = false;

  if (!on_ || slot_ || party.GetStage() != Party::Stage::Lobby) return;
  for (auto& [id, o] : others_) {
    const size_t got = o.outfit.packed.size();
    if (o.refused || got >= o.size) continue;
    if (o.asked < got || now - o.heard > kAskAgain) o.asked = got, o.heard = now;
    for (; o.asked < o.size && o.asked < got + kAhead; o.asked += kPieceSize) {
      std::vector<u8> out;
      net::Writer w(out);
      w.U8(kAsk);
      PutHash(w, o.outfit.hash);
      w.U32(static_cast<u32>(o.asked));
      party.SendNote(id, out);
    }
  }
}

const OutfitExchange::Outfit* OutfitExchange::Of(net::PlayerId id) const {
  const auto o = others_.find(id);
  return !on_ || o == others_.end() || o->second.refused || o->second.size == 0 || o->second.outfit.packed.size() != o->second.size ? nullptr : &o->second.outfit;
}

void OutfitExchange::Refuse(net::PlayerId id) {
  if (const auto o = others_.find(id); o != others_.end()) o->second.refused = true, o->second.outfit.packed.clear();
}

}  // namespace ssx::online
