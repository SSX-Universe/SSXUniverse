#pragma once

// A PlayStation 2 memory card's save, as the console's own browser showed it: one folder on the card, with icon.sys
// (the title, the colours behind the icon and its lights) and an .ico model (a 3D icon, its texture and the shapes it
// moves between). Used for the PS2 titles' saves, which the ports keep as folders (games/ssx3/port/game/sdk_mc.cpp).
//
// The layouts follow the public descriptions of the formats (icon.sys: 964 bytes, "PS2D"; .ico: version 0x10000).
// Everything is read from the player's own saves and checked: a damaged file gives no icon, never a crash.
#include "ssx/core/image.h"
#include "ssx/core/types.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace ssx::games::common {

struct Ps2IconVertex {
  float x = 0.0f, y = 0.0f, z = 0.0f;  // y points down, as the PS2 drew them; about -1 to 1
  float u = 0.0f, v = 0.0f;            // 0 to 1 in the texture
  u32 rgba = 0xFFFFFFFFu;              // the vertex's colour, R in the low byte
};

// How much of a shape is in the picture over time: (seconds, weight), in order of time, a straight line between two.
struct Ps2IconMove {
  u32 shape = 0;
  std::vector<std::array<float, 2>> keys;
};

struct Ps2Icon {
  std::vector<Ps2IconVertex> triangles;  // three to a triangle, in the first shape
  // The shapes it moves between, each with a place for every corner, and how. Empty: it keeps still.
  std::vector<std::vector<std::array<float, 3>>> shapes;
  std::vector<Ps2IconMove> moves;
  float seconds = 0.0f;                  // then it starts again
  Image texture;                         // 128 x 128
};

struct Ps2Save {
  std::string folder;                 // the folder's name on the card, e.g. BASLUS-20772-GAM0001
  std::string title;                  // UTF-8; "\n" where the browser broke the line
  std::array<u32, 4> background{};    // corners top left, top right, bottom left, bottom right (RGBA, R low; A is
                                      // how strongly the browser laid them over its own picture)
  u64 bytes = 0;                      // every file in the folder
  i64 modifiedUnix = 0;               // the newest file in it
  std::optional<Ps2Icon> icon;
  std::optional<Ps2Icon> copyIcon, deleteIcon;  // while it is copied or deleted; only where they are other files
};

// Reads icon.sys's text (Shift-JIS) into UTF-8: ASCII and the full-width letters, digits and signs PS2 games used;
// anything else becomes "?". `lineBreak` is the byte at which the second line starts (0 or past the end: one line).
std::string Ps2TitleToUtf8(const u8* text, size_t size, size_t lineBreak);

// Parses icon.sys. False if it isn't one.
bool ParsePs2IconSys(const std::vector<u8>& file, Ps2Save& save, std::string& iconFile);
// Parses an .ico: its shapes, how it moves and its texture.
std::optional<Ps2Icon> ParsePs2Icon(const std::vector<u8>& file);

// Reads one save folder; nothing if it has no icon.sys.
std::optional<Ps2Save> ReadPs2Save(const std::string& folderPath);

}  // namespace ssx::games::common
