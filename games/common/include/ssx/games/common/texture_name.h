#pragma once

// The name that the PCSX2 emulator gives a texture of a PS2 game, by which packs of replacements for it are made: a hash of the
// texture's bytes as they lie in the console's graphics memory, one of its palette, and the format it is read in. Working it out
// for the textures of an install says which of them each of a pack's pictures stands for.
//
// How the bytes lie there is the console's; that whole blocks are hashed one after another with XXH3 (Yann Collet's, whose
// description this follows), and small textures by row, is how such names came to be, and was checked with real packs.
#include "ssx/games/common/ea_shape.h"

#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace ssx::games::common {

u64 Xxh3(std::span<const u8> bytes);

struct TextureName {
  u64 pixels = 0;
  u64 palette = 0;  // 0: it has none
  auto operator<=>(const TextureName&) const = default;
};

// The names a texture may go by, as a game can have it in graphics memory in more than one way.
std::vector<TextureName> TextureNames(const RawShape& shape);

struct ReplacementName {
  TextureName name;
  u32 width = 0, height = 0;  // of the game's own
};
// Of a file: "<pixels>-<palette>-<format>.dds" or .png, all in hexadecimal, the palette only where there is one. Nothing for any
// other, such as those of smaller levels ("-mip1").
std::optional<ReplacementName> ReadReplacementName(std::string_view file);

}  // namespace ssx::games::common
