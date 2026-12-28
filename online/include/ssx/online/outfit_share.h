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
std::vector<u8> PackOutfit(std::span<const OutfitTexture> own, const std::map<std::string, Image>& pictures);
// The pictures again, over this machine's own. `packed` can be from anybody: false if anything about it is wrong.
bool UnpackOutfit(std::span<const u8> packed, std::span<const OutfitTexture> own, std::map<std::string, Image>& pictures);

// Tells the others in a party what this machine's player wears, and gets what they wear, a piece at a time and only while
// both are in the lobby. Nothing is sent to anybody, and nothing taken, who hasn't told that they want to.
class OutfitExchange {
public:
  static constexpr size_t kLongest = 4u << 20;  // of a packed outfit

  // Every frame. `on`: this player wants to share.
  void Update(Party& party, bool on, double now);
  // What this player wears, by PackOutfit; empty for nothing that others would have to be sent.
  void SetMine(const std::string& characterId, std::vector<u8> packed);

  struct Outfit {
    std::string characterId;
    std::string hash;  // of `packed`, as hex: another one for each that there is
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
    int answers = 0;  // since the last frame
  };
  void Tell(Party& party, net::PlayerId to) const;
  void Take(Party& party, const Party::Note& note);

  bool on_ = false;
  Outfit mine_;
  bool changed_ = false;
  double now_ = 0.0;
  std::vector<net::PlayerId> told_;      // of `mine_`, by a word that they share
  std::map<net::PlayerId, Other> others_;  // who shares
};

}  // namespace ssx::online
