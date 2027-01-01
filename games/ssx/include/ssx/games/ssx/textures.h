#pragma once

#include <string>

namespace ssx::games::ssx {

// How bright white is in a texture of the game's, of 255. The PS2's drawing counts 128 as full, and each game keeps some of its
// textures darker to be lit beyond that. Here those are its courses, but not their skies, and its riders and boards: none of their textures goes over this.
// `archive` (or none) and `file` are paths in the install, lower case.
inline int TextureWhite(const std::string& archive, const std::string& file) {
  const std::string& place = archive.empty() ? file : archive;
  if (place.starts_with("data/char/")) return 191;
  return place.starts_with("data/models/") && !file.ends_with("_sky.ssh") && !file.ends_with("l.ssh") ? 128 : 255;  // the last are light maps
}

}  // namespace ssx::games::ssx
