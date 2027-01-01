#pragma once

#include <string>

namespace ssx::games::ssx3 {

// How bright white is in a texture of the game's, of 255. The PS2's drawing counts 128 as full, and each game keeps some of its
// textures darker to be lit beyond that. Here those are its riders' clothes and its boards: none of their textures goes over this.
// `archive` (or none) and `file` are paths in the install, lower case.
inline int TextureWhite(const std::string& archive, const std::string& file) {
  const std::string& place = archive.empty() ? file : archive;
  const bool worn = place.starts_with("data/char/") && !place.starts_with("data/char/rwrdps2");  // rewards
  return worn && file.find("icon") == std::string::npos && !file.ends_with("board_enviro.ssh") ? 128 : 255;
}

}  // namespace ssx::games::ssx3
