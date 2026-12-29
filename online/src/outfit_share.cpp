// What is sent, as a Party::Note. It starts with what it is (u8).
//   Offer  to all: whether the sender shares at all (u8), then whose outfit it is (text, empty for none), its hash (20 bytes), its size (u32)
//   Ask    to who offered it: the hash (20 bytes), from which byte (u32)
//   Piece  back: the hash, from which byte, and the bytes: kPiece of them, or what is left
// An outfit is packed as: how many pictures (u8), then for each its number among the character's own (u8), its width and height (u16
// each), and how many bytes follow (u32), which unpack to one byte for each pixel, whether it is another than the game's, and then all
// pixels (RGBA), 0 where they are the game's.
#include "ssx/online/outfit_share.h"

#include "ssx/core/packed_image.h"
#include "ssx/core/sha1.h"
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
constexpr size_t kHash = std::tuple_size_v<Sha1::Digest>;
constexpr size_t kLongestId = 200;

std::string HashOf(std::span<const u8> bytes) {
  Sha1 sha;
  sha.Update(bytes.data(), bytes.size());
  return Sha1::ToHex(sha.Finish());
}

void PutHash(net::Writer& w, const std::string& hex) {
  for (size_t i = 0; i < kHash; ++i) w.U8(static_cast<u8>(std::strtoul(hex.substr(i * 2, 2).c_str(), nullptr, 16)));
}

std::string GetHash(net::Reader& r) {
  Sha1::Digest digest{};
  const std::span<const u8> bytes = r.Bytes(kHash);
  std::copy(bytes.begin(), bytes.end(), digest.begin());
  return Sha1::ToHex(digest);
}

}  // namespace

std::vector<u8> PackOutfit(std::span<const OutfitTexture> own, const std::map<std::string, Image>& pictures) {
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
    bool any = picture.width != own[number].picture.width || picture.height != own[number].picture.height;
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

bool UnpackOutfit(std::span<const u8> packed, std::span<const OutfitTexture> own, std::map<std::string, Image>& pictures) {
  pictures.clear();
  net::Reader r(packed);
  const size_t count = r.U8();
  if (count == 0 || count > kMostPictures) return false;
  std::map<std::string, Image> read;
  size_t next = 0;  // they come in order, so none is there twice
  for (size_t n = 0; n < count; ++n) {
    const size_t number = r.U8();
    const u32 width = r.U16(), height = r.U16();
    const std::span<const u8> bytes = r.Bytes(r.U32());
    if (!r.Ok() || number < next || number >= own.size() || own[number].picture.Empty()) return false;
    if (width == 0 || height == 0 || width > kLongestSide || height > kLongestSide) return false;
    next = number + 1;
    const size_t pixels = size_t{width} * height;
    std::vector<u8> raw(pixels * 5);
    if (!vfs::Inflate(bytes, raw)) return false;
    Image picture = Scaled(own[number].picture, width, height);
    for (size_t i = 0; i < pixels; ++i) {
      if (raw[i]) std::copy_n(&raw[pixels + i * 4], 4, &picture.rgba[i * 4]);
    }
    read.insert_or_assign(own[number].Key(), std::move(picture));
  }
  if (!r.AtEnd()) return false;
  pictures = std::move(read);
  return true;
}

void OutfitExchange::SetMine(const std::string& characterId, std::vector<u8> packed) {
  if (packed.size() > kLongest || characterId.size() > kLongestId) packed.clear();
  Outfit mine;
  if (!packed.empty()) mine = {characterId, HashOf(packed), std::move(packed)};
  if (mine.hash == mine_.hash && mine.characterId == mine_.characterId) return;
  mine_ = std::move(mine), changed_ = on_;
}

void OutfitExchange::Tell(Party& party, net::PlayerId to) const {
  std::vector<u8> out;
  net::Writer w(out);
  w.U8(kOffer);
  w.U8(on_ ? 1 : 0);
  if (on_) {
    w.Text(mine_.characterId);
    PutHash(w, mine_.hash.empty() ? std::string(kHash * 2, '0') : mine_.hash);
    w.U32(static_cast<u32>(mine_.packed.size()));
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
    if (!r.Ok() || character.size() > kLongestId || size > kLongest) return;
    Other& o = others_[note.from];
    if (o.outfit.hash == hash && o.outfit.characterId == character && o.size == size) return;
    o = {.outfit = {std::move(character), std::move(hash), {}}, .size = size, .heard = now_};
    return;
  }
  const auto known = others_.find(note.from);
  if (!on_ || known == others_.end()) return;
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

void OutfitExchange::Update(Party& party, bool on, double now) {
  now_ = now;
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

  if (!on_ || party.GetStage() != Party::Stage::Lobby) return;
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
