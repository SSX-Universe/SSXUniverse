#pragma once

#include <string>

namespace ssx::games::tricky {

// How bright white is in a texture of the game's, of 255. The PS2's drawing counts 128 as full, and each game keeps some of its
// textures darker to be lit beyond that. Here that is everything in its world, as every one of them shows beside the Xbox version's (docs/plans/xbox-textures.md);
// its menus and loading screens are not.
// `archive` (or none) and `file` are paths in the install, lower case.
inline int TextureWhite(const std::string& archive, const std::string& file) {
  const std::string& place = archive.empty() ? file : archive;
  const bool world = place.starts_with("data/models/") || place.starts_with("data/char/");
  return world && !file.ends_with("_l.ssh") ? 128 : 255;  // those are light maps
}

}  // namespace ssx::games::tricky
