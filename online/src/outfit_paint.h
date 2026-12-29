#pragma once

#include "ssx/games/common/ea_shape.h"
#include "ssx/core/log.h"
#include "ssx/online/content.h"
#include "ssx/online/course_build.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"

#include <format>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace ssx::online {

// What LoadPainted asks of a game's own reader of riders.
struct Painting {
  const std::map<std::string, Image>& paint;
  std::vector<OutfitTexture>& textures;
  bool board = false;  // LoadBoard: what they stand on, and nothing of what they wear
};

// Tells `to` of the pictures just read from a rider's texture file, and paints over those that are to be others. `folder` is
// the file as a mod has it, without its ending.
inline void PaintShapes(const Painting& to, const std::string& folder, const std::string& name, std::vector<games::common::ShapeImage>& shapes, bool onlyRacing = false) {
  for (size_t i = 0; i < shapes.size(); ++i) {
    games::common::ShapeImage& s = shapes[i];
    if (s.image.Empty()) continue;
    if (std::exchange(s.storedAlpha, false)) WidenAlpha(s.image);
    const OutfitTexture& t = to.textures.emplace_back(OutfitTexture{std::format("{}/{:04}.png", folder, i), shapes.size() > 1 ? std::format("{} {}", name, i + 1) : name, s.image, onlyRacing});
    if (const auto found = to.paint.find(t.path); found != to.paint.end() && !found->second.Empty()) s.image = found->second;
  }
}

inline const ModOutfit* FindModOutfit(std::span<const ModOutfit> outfits, std::string_view character, std::string_view id) {
  for (const ModOutfit& o : outfits) {
    if (!id.empty() && o.id == id && o.character == character) return &o;
  }
  return nullptr;
}

// Cuts the mod's outfit off an outfit's text, where it comes last, after a '+', or in a game whose texts have those already
// after kModOutfitMark.
inline constexpr char kModOutfitMark = '^';
inline std::string CutModOutfit(std::string_view& text, char mark = '+') {
  const size_t plus = text.find(mark);
  if (plus == std::string_view::npos) return {};
  std::string id(text.substr(plus + 1));
  text = text.substr(0, plus);
  return id;
}

// Those ids in a game whose characters choose each piece of clothing: any number of them, with that mark between.
inline std::vector<std::string> ModPieces(std::string_view ids) {
  std::vector<std::string> out;
  while (!ids.empty()) {
    const std::string_view id = ids.substr(0, ids.find(kModOutfitMark));
    ids.remove_prefix(std::min(id.size() + 1, ids.size()));
    if (!id.empty()) out.emplace_back(id);
  }
  return out;
}

// The picture a mod's outfit has for a texture, by OutfitTexture::Key; empty if it has none.
inline Image PictureOf(const ModOutfit& outfit, const std::string& key) {
  if (outfit.images) {
    const auto image = outfit.images->find(key);
    return image != outfit.images->end() ? image->second : Image{};
  }
  const auto of = outfit.pictures.find(key);
  if (of == outfit.pictures.end()) return {};
  std::vector<u8> bytes;
  Image picture;
  if (!platform::ReadFile(of->second, bytes) || !platform::DecodePng(bytes, 4096, picture) || picture.Empty()) {
    log::Warn("Mods: {} can't be read", of->second);
    return {};
  }
  return picture;
}

// Lays a painted piece of clothing over a texture. `shared`: others have it too, so it counts only where it is opaque. True if the
// picture says by itself how opaque it is, or how it shines.
inline bool LayPiece(Image& texture, const Image& piece, bool shared) { return LayOver(texture, piece, !shared); }
// Leaves only what is opaque in `part`, the piece's texture as LoadPainted gives it (OutfitTexture::part).
inline void CutPart(Image& picture, const Image& part) {
  for (u32 y = 0; y < picture.height && !part.Empty(); ++y) {
    for (u32 x = 0; x < picture.width; ++x) {
      u8& alpha = picture.rgba[(size_t{y} * picture.width + x) * 4 + 3];
      alpha = std::min(alpha, part.rgba[(size_t{y * part.height / picture.height} * part.width + x * part.width / picture.width) * 4 + 3]);
    }
  }
}

// Puts a mod's picture in the place of the one just read from a rider's texture file.
inline void WearModOutfit(const ModOutfit* outfit, const std::string& name, std::vector<games::common::ShapeImage>& shapes) {
  if (!outfit || shapes.empty() || shapes[0].image.Empty()) return;
  if (Image picture = PictureOf(*outfit, name); !picture.Empty()) shapes[0].image = std::move(picture), shapes[0].storedAlpha = false;
}

// What a mod's board looks like; empty if it can't be read.
inline Image PictureOf(const ModBoard& board) {
  if (board.image) return *board.image;
  std::vector<u8> bytes;
  Image picture;
  if (!platform::ReadFile(board.picture, bytes) || !platform::DecodePng(bytes, 4096, picture) || picture.Empty()) {
    log::Warn("Mods: {} can't be read", board.picture);
    return {};
  }
  return picture;
}

// The same for the picture just read from the file of a board.
inline void WearModBoard(const ModBoard* board, std::vector<games::common::ShapeImage>& shapes) {
  if (!board || shapes.empty() || shapes[0].image.Empty()) return;
  Image picture = PictureOf(*board);
  if (picture.Empty()) return;
  shapes[0].image = std::move(picture), shapes[0].storedAlpha = false;
}

// A mod's board by itself, for Content::LoadRiderBoard, by what the game has for the Board Studio (Content::LoadBoard). `id`:
// from ModBoardsForOthers.
inline bool LoadModBoard(const Content& content, std::span<const ModBoard> mods, std::string_view id, Figure& out, std::string* error) {
  const size_t colon = id.find(':');
  const std::vector<BoardType> types = content.BoardTypes();
  for (const ModBoard& m : mods) {
    if (colon == std::string_view::npos || m.id != id.substr(colon + 1) || m.type < 0 || static_cast<size_t>(m.type) >= types.size()) continue;
    const std::string& type = types[static_cast<size_t>(m.type)].id;
    if (type.substr(type.rfind('/') + 1) != id.substr(0, colon)) continue;
    const Image picture = PictureOf(m);
    std::vector<OutfitTexture> textures;
    if (picture.Empty() || !content.LoadBoard(type, {}, out, textures, error) || textures.empty()) return false;
    const std::map<std::string, Image> paint{{textures[0].path, picture}};
    textures.clear();
    return content.LoadBoard(type, paint, out, textures, error);
  }
  if (error) *error = "there is no such board";
  return false;
}

}  // namespace ssx::online
