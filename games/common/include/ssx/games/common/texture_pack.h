#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace ssx::games::common {

// Texture packs made for the PCSX2 emulator: a folder, a .zip or a .7z with "SLUS-20772/replacements/<name>.dds" (or .png) in it,
// the game by its serial and each picture by the name PCSX2 has for the texture (texture_name.h).
enum class TexturePack { NotOne, Converted, Refused };

// Writes such a pack to `zip` as one of ours: its pictures, by the same names, in the folder "replacements". Which texture each is
// for is found when it is used. Refused says why in `error`, for the player, and may leave a part of a zip behind.
// `say` hears how far it is, 0 to 1, and stops it with false.
TexturePack ConvertTexturePack(const std::string& path, const std::string& zip, std::string& error, const std::function<bool(float)>& say = {});

// The id of the mod that the pack we know for a game becomes, by which Install Extras finds it. Empty if there is none.
std::string KnownPackMod(std::string_view game);

}  // namespace ssx::games::common
