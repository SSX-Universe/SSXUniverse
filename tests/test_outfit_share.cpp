// Outfits from mods that players of a party send each other (ADR 0010).
#include "fake_network.h"
#include "test_framework.h"

#include "ssx/core/packed_image.h"
#include "ssx/net/wire.h"
#include "ssx/online/outfit_share.h"
#include "ssx/vfs/deflate.h"

#include <algorithm>
#include <memory>
#include <random>

using namespace ssx;
using namespace ssx::online;

namespace {

Image Noise(u32 width, u32 height, u32 seed) {
  std::minstd_rand chance(seed);
  Image out{width, height, {}};
  for (size_t i = 0; i < size_t{width} * height * 4; ++i) out.rgba.push_back(static_cast<u8>(chance() >> 8));
  return out;
}

std::vector<OutfitTexture> Own() { return {{"a/0000.png", "Suit", Noise(64, 64, 1)}, {"b/0000.png", "Boots", Noise(32, 16, 2)}}; }

// The suit with a red corner, at `times` the size.
std::map<std::string, Image> Painted(u32 times = 1) {
  Image suit = Scaled(Own()[0].picture, 64 * times, 64 * times);
  for (u32 y = 0; y < 16; ++y) {
    for (u32 x = 0; x < 16; ++x) std::copy_n(std::initializer_list<u8>{255, 0, 0, 255}.begin(), 4, &suit.rgba[(size_t{y} * suit.width + x) * 4]);
  }
  return {{"Suit", suit}};
}

// Two in a party on a bad network, with what each of them shares.
struct Two {
  test::FakeNetwork net;
  std::unique_ptr<Party> parties[2];
  OutfitExchange shares[2];
  bool on[2] = {true, true};
  bool server = false;
  Two() {
    net.delay = 0.04, net.jitter = 0.03, net.lossPercent = 10, net.doublePercent = 5;
    parties[0] = Party::Host(std::make_unique<test::FakeTransport>(net, u16{100}), "Host", "v1");
    parties[1] = Party::Join(std::make_unique<test::FakeTransport>(net, u16{101}), {1, 100}, "Guest", "v1");
  }
  void Run(double seconds) {
    for (const double end = net.now + seconds; net.now < end; net.now += 1.0 / 60.0) {
      for (int i = 0; i < 2; ++i) parties[i]->Update(net.now + 10.0), shares[i].Update(*parties[i], on[i], net.now, server ? std::optional(static_cast<u8>(i * 3)) : std::nullopt);
    }
  }
};

}  // namespace

SSX_TEST(OnlyWhatWasPaintedIsSent) {
  std::vector<OutfitTexture> own = Own();
  own[0].picture.detail = std::make_shared<DetailedPicture>();  // this player has a texture pack, which mustn't hide it
  for (const u32 times : {1u, 2u}) {
    const std::map<std::string, Image> painted = Painted(times);
    const std::vector<u8> packed = PackOutfit(own, painted);
    CHECK(!packed.empty() && packed.size() < 1000);  // of 16 KB or more of noise, which packs to nothing smaller
    std::map<std::string, Image> got;
    CHECK(UnpackOutfit(packed, own, got) && got.size() == 1 && got["Suit"].rgba == painted.at("Suit").rgba && !got["Suit"].detail);
  }
  // Of somebody who was made of several games' pieces, one of which isn't here: the rest is.
  std::vector<OutfitTexture> some = own;
  some[1].picture = {};
  std::map<std::string, Image> both = Painted(), here;
  both["Boots"] = Noise(32, 16, 9);
  CHECK(UnpackOutfit(PackOutfit(own, both), some, here) && here.size() == 1 && here.contains("Suit"));
  CHECK(PackOutfit(own, {{"Suit", own[0].picture}, {"Nothing of theirs", Noise(8, 8, 3)}}).empty());
  std::map<std::string, Image> got;
  const std::vector<u8> large = PackOutfit(own, {{"Suit", Noise(2048, 1024, 4)}});  // made smaller
  CHECK(UnpackOutfit(large, own, got) && got["Suit"].width == 512 && got["Suit"].height == 256);
}

SSX_TEST(DamagedOutfitsAreRefused) {
  const std::vector<OutfitTexture> own = Own();
  std::map<std::string, Image> both = Painted(), got;
  both["Boots"] = Noise(32, 16, 9);
  const std::vector<u8> good = PackOutfit(own, both);
  CHECK(UnpackOutfit(good, own, got) && got.size() == 2);
  // One picture of 4 by 2, a red pixel in each row, written and hashed by other code: the server reads the same.
  const std::vector<u8> known{0x01, 0x00, 0x04, 0x00, 0x02, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x63, 0x64, 0x00, 0x02, 0x46, 0x06, 0x86, 0xff, 0x60, 0x84, 0x0a, 0x90, 0xc5, 0x00};
  CHECK_EQ(OutfitHash(known, kServerOutfits), std::string("4d3408bac30927b7cfe5b46b660835d3196b32e011a22bafe47d2f76a461538d"));
  // There is one way only to write a picture, and nothing can hide in it.
  std::vector<u8> right(40, 0);
  right[0] = right[5] = 1, right[8] = right[11] = right[28] = right[31] = 255;
  const auto reads = [](std::vector<u8> raw, u8 numbers = 1, u8 more = 0) {
    std::vector<u8> out{numbers};
    net::Writer w(out);
    for (u8 n = 0; n < numbers; ++n) {
      std::vector<u8> packed = vfs::Deflate(raw);
      packed.insert(packed.end(), more, 0);
      w.U8(static_cast<u8>(3 - n)), w.U16(4), w.U16(2), w.U32(static_cast<u32>(packed.size())), w.Bytes(packed);
    }
    return !OutfitHash(out, kServerOutfits).empty();
  };
  const auto changed = [&](size_t at, u8 value) {
    std::vector<u8> raw = right;
    raw[at] = value;
    return raw;
  };
  CHECK(reads(right) && !reads(right, 2) && !reads(right, 1, 1));             // numbers that go down, and something behind the stream
  CHECK(!reads(changed(1, 2)) && !reads(changed(12, 9)));                     // neither the game's nor painted, and a colour where it is the game's
  CHECK(!reads(std::vector<u8>(40, 0)) && !reads(std::vector<u8>(41, 0)) && !reads(std::vector<u8>(39, 1)));
  const std::vector<u8> large = PackOutfit(own, {{"Suit", Noise(512, 512, 4)}, {"Boots", Noise(512, 512, 5)}}), fits = PackOutfit(own, {{"Suit", Noise(512, 512, 4)}, {"Boots", Noise(512, 512, 5)}}, kServerOutfits);
  CHECK(OutfitHash(large, kServerOutfits).empty() && !OutfitHash(large, kDirectOutfits).empty() && fits.size() <= kServerOutfits.bytes && !OutfitHash(fits, kServerOutfits).empty());

  for (size_t size = 0; size < good.size(); size += size < 64 ? 1 : 37) CHECK(!UnpackOutfit(std::span(good).first(size), own, got) && got.empty());
  std::vector<u8> bad = good;
  bad.push_back(0);
  CHECK(!UnpackOutfit(bad, own, got));
  const auto with = [&](size_t at, u8 value) {
    bad = good, bad[at] = value;
    return UnpackOutfit(bad, own, got);
  };
  CHECK(!with(0, 0) && !with(0, 200) && !with(1, 7));  // none, too many, one they haven't
  CHECK(!with(2, 32) && !with(2, 128) && !with(3, 255));  // unpacks to more, or less, than it says, or is too large
  CHECK(!UnpackOutfit(good, std::span(own).first(1), got));
  std::minstd_rand chance(5);
  for (int i = 0; i < 2000; ++i) {  // whatever comes: no crash, and no picture larger than there may be
    bad = good;
    for (int n = 0; n < 3; ++n) bad[chance() % bad.size()] = static_cast<u8>(chance() >> 8);
    if (UnpackOutfit(bad, own, got)) CHECK(std::all_of(got.begin(), got.end(), [](const auto& p) { return p.second.width <= 512 && p.second.height <= 512; }));
  }
}

SSX_TEST(OutfitsReachThoseWhoShare) {
  Two t;
  const std::vector<u8> packed = PackOutfit(Own(), {{"Suit", Noise(128, 128, 7)}});
  CHECK(packed.size() > 50000);
  t.on[1] = false;
  t.shares[0].SetMine("game/rider/x", packed);
  t.Run(6.0);
  const net::PlayerId guest = t.parties[1]->Me();
  CHECK(!t.shares[1].Of(0));  // said no
  t.on[1] = true;
  t.Run(8.0);
  const OutfitExchange::Outfit* got = t.shares[1].Of(0);
  CHECK(got && got->characterId == "game/rider/x" && got->packed == packed);
  CHECK(!t.shares[0].Of(guest));  // wears none
  t.shares[1].Refuse(0);
  t.Run(2.0);
  CHECK(!t.shares[1].Of(0));
  t.shares[0].SetMine("game/rider/x", PackOutfit(Own(), Painted()));  // another one, which hasn't been refused
  t.Run(3.0);
  CHECK(t.shares[1].Of(0) && t.shares[1].Of(0)->packed.size() < 1000);
  t.on[0] = false;
  t.Run(1.0);
  CHECK(!t.shares[1].Of(0));  // no longer shares
}

SSX_TEST(OutfitsOnTheServerAreGotFromThere) {
  Two t;
  t.server = true;
  t.Run(2.0);
  const std::vector<u8> packed = PackOutfit(Own(), Painted(), kServerOutfits);
  const std::string hash = OutfitHash(packed, kServerOutfits);
  t.shares[1].SetMineThere("game/rider/x", hash);
  t.Run(2.0);
  const auto next = t.shares[0].Next();
  CHECK(next && next->who == t.parties[1]->Me() && next->slot == 3 && next->hash == hash && !t.shares[1].Next());
  t.shares[0].Came(*next, {});  // not there yet
  CHECK(!t.shares[0].Next());
  t.Run(6.0);
  CHECK(t.shares[0].Next().has_value() && !t.shares[0].Of(next->who));  // and nothing came through the party meanwhile
  t.shares[0].Came(*next, packed);
  CHECK(!t.shares[0].Next() && t.shares[0].Of(next->who) && t.shares[0].Of(next->who)->packed == packed);
  CHECK(t.shares[0].Got().size() == 1);
  t.shares[0].Gone(*next);  // the server took it off; it is shown again once they offer it again
  CHECK(!t.shares[0].Of(next->who) && !t.shares[0].Next() && t.shares[0].Got().empty());
  t.shares[1].SetMine({}, {});
  t.Run(1.0);
  t.shares[1].SetMineThere("game/rider/x", hash);
  t.Run(1.0);
  CHECK(t.shares[0].Next().has_value());
  t.shares[1].SetMineThere("game/rider/y", std::string(64, 'a'));
  t.Run(1.0);
  t.shares[0].Came(*next, packed);  // of the one before
  CHECK(!t.shares[0].Of(next->who));
  for (int i = 0; i < 20 && t.shares[0].Next(); ++i) t.shares[0].Came(*t.shares[0].Next(), {}), t.Run(5.5);
  t.Run(20.0);
  CHECK(!t.shares[0].Next());  // it gives up
}

SSX_TEST(OutfitNotesFromAnybodyDoNoHarm) {
  Two t;
  t.shares[0].SetMine("game/rider/x", PackOutfit(Own(), Painted()));
  t.Run(2.0);
  std::minstd_rand chance(11);
  for (int i = 0; i < 600; ++i) {
    std::vector<u8> note{static_cast<u8>(chance() % 5)};
    for (size_t n = chance() % 60; n > 0; --n) note.push_back(static_cast<u8>(chance() >> 8));
    t.parties[1]->SendNote(0, note);
    if (i % 20 == 0) t.Run(0.1);
  }
  // One that says to be endless, and one whose bytes aren't what their hash says.
  const auto offer = [&](u8 hash, u32 size) {
    std::vector<u8> note;
    net::Writer w(note);
    w.U8(1), w.U8(1), w.Text("game/rider/y"), w.Bytes(std::vector<u8>(32, hash)), w.U32(size);
    t.parties[1]->SendNote(0, note);
  };
  offer(1, 0xFFFFFFFF);
  t.Run(1.0);
  CHECK(!t.shares[0].Of(t.parties[1]->Me()));
  offer(2, 10);
  std::vector<u8> piece;
  net::Writer w(piece);
  w.U8(3), w.Bytes(std::vector<u8>(32, 2)), w.U32(0), w.Bytes(std::vector<u8>(10, 5));
  t.parties[1]->SendNote(0, piece);
  t.Run(1.0);
  CHECK(!t.shares[0].Of(t.parties[1]->Me()));
}
