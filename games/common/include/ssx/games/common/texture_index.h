#pragma once

// Every texture of an installed game: where it is, and what it goes by. Texture packs name what they replace in two ways, by its
// place (a mod's "files/DATA/TEXTURES/HUD/0003.png") and as the PCSX2 emulator does, by its bytes (texture_name.h); this list
// brings both together.
#include "ssx/core/image.h"
#include "ssx/games/common/texture_name.h"

#include <array>
#include <atomic>
#include <functional>
#include <string>
#include <vector>

namespace ssx::games::common {

// What a texture is known by wherever it is read (ShownPictures): its pixels. `storedAlpha` as in ShapeImage.
u64 PictureKey(const Image& image, bool storedAlpha);

struct IndexedTexture {
  std::string archive, file;  // as BuildModOverlay has them, lower case: an archive and its texture file, or none and the path of one
  u32 number = 0;             // of the picture in it
  u32 width = 0, height = 0;
  u64 key = 0;
  std::vector<TextureName> names;
  std::array<u8, 3> colour{};  // on the whole
};

// Those that a game keeps in a form of its own, by the texture file that stands for them ("data/worlds/bam/textures.ssh").
struct OtherTextures {
  std::string file;
  std::function<void(const std::function<void(u32 number, const RawShape& shape)>& with)> read;
};

// Reads them all, on several threads. Takes seconds, so it is kept in the file `cache`, which holds as long as `stamp` is the same.
std::vector<IndexedTexture> IndexTextures(const std::string& installFiles, const OtherTextures* others, const std::string& cache, const std::string& stamp, const std::atomic<bool>* stop = nullptr);

// What has to be known of a pack's picture beside its name. Converting a pack writes it into the zip, as `kPictureList`, a line for
// each: its file, its size and its colour. Having to look into thousands of pictures takes minutes on a hard disk.
struct PictureFacts {
  u32 width = 0, height = 0;    // 0: not known
  std::array<u8, 3> colour{};  // on the whole
};
constexpr const char* kPictureList = "replacements.txt";
bool ReadPictureFacts(std::span<const u8> file, PictureFacts& out);  // of all of a PNG or DDS (BC7) file

// A picture of a pack that is named as PCSX2 does.
struct Replacement {
  ReplacementName name;
  std::string place;  // of the file, or of its part of one (platform::PartReader)
  bool dds = false;   // by its name: packed for the graphics card already
  PictureFacts facts = {};
};
struct ReplacedTexture {
  size_t texture = 0, by = 0;  // in the two lists
};
// Which textures those are for. The emulator sees a texture in the colours it has just then, tinted or faded, and some packs have
// only such a one: then the nearest in colour of those with the same pixels is taken, if it is near.
std::vector<ReplacedTexture> MatchReplacements(const std::vector<IndexedTexture>& textures, const std::vector<Replacement>& pack, const std::atomic<bool>* stop = nullptr);

}  // namespace ssx::games::common
