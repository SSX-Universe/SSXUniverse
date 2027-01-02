#pragma once

#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <functional>
#include <string>
#include <vector>

namespace ssx::games::tricky {

// Mods made for OpenTricky and ReTricky, other ports of SSX Tricky, as Tricky Hub has them: a zip with a folder of pictures for
// each of the two. OpenTricky's are PNGs, named as the textures of the game's Xbox version are ("mac1_suit_suit.png", with
// "mac1_suit_st_b.png" as its bump map), and lie as ours do. ReTricky's are the Xbox's own files, which are left alone.
enum class HubMod { NotOne, Converted, Refused };

// What is said of one where it is listed. Without a name the zip isn't from a list, and its own texture.json tells.
struct HubListing {
  std::string id;  // the mod's, once it is one of ours
  std::string name, author, version, about;
};

// Writes its outfits and boards to `to` as a mod of ours (docs/mods/Outfits.md, Boards.md). Only pictures are taken out of it, and
// each is packed anew by `png`. Refused says why in `error`, for the player, and may leave a part of a zip behind.
HubMod ConvertHubMod(const std::string& zip, const HubListing& listing, const std::function<std::vector<u8>(const Image&)>& png, const std::string& to, std::string& error);

}  // namespace ssx::games::tricky
