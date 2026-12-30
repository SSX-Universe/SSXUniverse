#pragma once

#include "ssx/online/content.h"
#include "ssx/online/party.h"

#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// How players of a party send each other the outfits from mods that they wear, if they want to (ADR 0010, which also says how to
// take this out again).
namespace ssx::online {

// An outfit as it is sent: where its pictures differ from the game's own (`own`, from Content::LoadPainted) and nothing else.
// `pictures` are by OutfitTexture::name. Empty if there is nothing to send.
struct OutfitLimits {
  size_t bytes, pixels;  // packed, and of all its pictures together
};
inline constexpr OutfitLimits kDirectOutfits{4u << 20, 4u << 20};
inline constexpr OutfitLimits kServerOutfits{256u << 10, 1u << 20};  // what the official server takes
// The largest pictures are made smaller until all of it is within `limits`.
std::vector<u8> PackOutfit(std::span<const OutfitTexture> own, const std::map<std::string, Image>& pictures, const OutfitLimits& limits = kDirectOutfits);
// The pictures again, over this machine's own. `packed` can be from anybody: false if anything about it is wrong. `hash`: gets
// OutfitHash as well. Where one of `own` has no picture, what was sent for it is left out.
bool UnpackOutfit(std::span<const u8> packed, std::span<const OutfitTexture> own, std::map<std::string, Image>& pictures, const OutfitLimits& limits = kDirectOutfits, std::string* hash = nullptr);
// SHA-256, as hex, over what is in it, however it was packed: the server packs it again. Empty if anything about it is wrong.
std::string OutfitHash(std::span<const u8> packed, const OutfitLimits& limits);

// Tells the others in a party what this machine's player wears, and gets what they wear, only while both are in the lobby:
// a piece at a time from each other, or, in a party on the official server, from there (docs/plans/online-mod-outfits.md): then
// only what there is to get goes through the party. Nothing is sent to anybody, and nothing taken, who hasn't told that they want to.
class OutfitExchange {
public:

  // Every frame. `on`: this player wants to share. `slot`: what the server knows this player by, in a party there.
  void Update(Party& party, bool on, double now, std::optional<u8> slot = std::nullopt);
  // What this player wears, by PackOutfit; empty for nothing that others would have to be sent.
  void SetMine(const std::string& characterId, std::vector<u8> packed);
  // In a party on the server, once that has it.
  void SetMineThere(const std::string& characterId, const std::string& hash);
  bool Anybody() const { return !others_.empty(); }  // else who shares

  // What is still to be got from the server. Whoever gets it checks it by its hash, and says so with Came or Refuse.
  struct ToGet {
    net::PlayerId who = net::kNobody;
    u8 slot = 0;
    std::string hash;
  };
  std::optional<ToGet> Next() const;
  void Came(const ToGet& what, std::vector<u8> packed);  // nothing: it isn't there, or not yet
  std::vector<ToGet> Got() const;                        // what came from there
  void Gone(const ToGet& what);                          // the server took it off again: as if they hadn't any, until they offer another

  struct Outfit {
    std::string characterId;
    std::string hash;  // as hex: another one for each that there is. Of `packed`; on the server OutfitHash
    std::vector<u8> packed;
  };
  // What a player wears, once all of it is here. Null for nothing, or somebody who doesn't share.
  const Outfit* Of(net::PlayerId id) const;
  // It isn't what it says it is: as if they hadn't any.
  void Refuse(net::PlayerId id);

private:
  struct Other {
    Outfit outfit;
    size_t size = 0, asked = 0;  // bytes of it there are, and that were asked for
    double heard = 0.0;
    bool refused = false;
    u8 slot = 0;
    double from = 0.0;  // when to ask the server
    int tries = 0;
    int answers = 0;  // since the last frame
  };
  void Tell(Party& party, net::PlayerId to) const;
  void Take(Party& party, const Party::Note& note);

  bool on_ = false;
  std::optional<u8> slot_;
  Outfit mine_;
  bool changed_ = false;
  double now_ = 0.0;
  std::vector<net::PlayerId> told_;      // of `mine_`, by a word that they share
  std::map<net::PlayerId, Other> others_;  // who shares
};

}  // namespace ssx::online
