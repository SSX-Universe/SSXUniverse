#include "xbox_textures.h"

#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/xbox_shape.h"
#include "ssx/games/tricky/textures.h"
#include "ssx/install/xbox_image.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <map>

namespace ssx::games::tricky {
namespace {

constexpr u32 kGrid = 32;  // what two pictures are compared by

std::string Lower(std::string s) {
  for (char& c : s) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return s;
}

// A colour for each part of the picture as it looks there, by what of it can be seen in `seen`; with how much that is.
std::array<std::array<float, 4>, kGrid * kGrid> Small(const Image& image, const Image& seen, float scale) {
  std::array<std::array<float, 4>, kGrid * kGrid> out{};
  const u32 width = std::max(image.width, seen.width), height = std::max(image.height, seen.height);
  for (u32 y = 0; y < height; ++y) {
    for (u32 x = 0; x < width; ++x) {
      const u8* const c = &image.rgba[(size_t{y * image.height / height} * image.width + x * image.width / width) * 4];
      const float a = seen.rgba[(size_t{y * seen.height / height} * seen.width + x * seen.width / width) * 4 + 3];
      auto& to = out[size_t{y * kGrid / height} * kGrid + x * kGrid / width];
      for (size_t i = 0; i < 3; ++i) to[i] += std::min(static_cast<float>(c[i]) * scale, 255.0f) * a;
      to[3] += a;
    }
  }
  for (auto& c : out) {
    for (size_t i = 0; i < 3 && c[3] > 0; ++i) c[i] /= c[3];
  }
  return out;
}

// The Xbox's bump maps have red to the left and green up, a mod's right and down.
void TurnBump(Image& map) {
  for (size_t p = 0; p < map.rgba.size(); p += 4) map.rgba[p] = static_cast<u8>(255 - map.rgba[p]), map.rgba[p + 1] = static_cast<u8>(255 - map.rgba[p + 1]), map.rgba[p + 3] = 255;
}

// An archive of either version, whole.
struct Archive {
  std::vector<u8> bytes;
  std::vector<common::BigMember> members;

  // `alone`: the name of a file that is in no archive, which is then the only one here.
  bool Read(const std::string& alone) {
    if (!alone.empty()) return members = {{alone, 0, static_cast<u32>(bytes.size())}}, true;
    return common::ReadC0fbArchive(bytes, members) || common::ReadBigArchive(bytes, members);
  }
  // A file in it, unpacked into `room` if it is packed.
  std::span<const u8> File(const common::BigMember& m, std::vector<u8>& room) const {
    const std::span<const u8> stored = common::BigMemberData(bytes, m);
    return common::RefPackDecompress(stored, room) ? std::span<const u8>(room) : stored;
  }
};

// Which picture of its course's file of bump maps goes with each texture: the course's own file (.xbd) has both in every piece of snow
// (SSX-Library's BDHandler). A texture always has the same one.
std::map<u32, u32> BumpsOf(std::span<const u8> d) {
  constexpr size_t kPiece = 720, kTexture = 448;  // the size of a piece, and where the two numbers are in it
  const auto word = [&](size_t at) { return u32{d[at]} | u32{d[at + 1]} << 8 | u32{d[at + 2]} << 16 | u32{d[at + 3]} << 24; };
  std::map<u32, u32> out;
  if (d.size() < 84) return out;
  const u64 count = word(8), start = word(80);
  if (start + count * kPiece > d.size()) return out;
  for (u64 i = 0; i < count; ++i) {
    const u32 both = word(static_cast<size_t>(start + i * kPiece + kTexture));
    if ((both & 0x80008000u) == 0) out.emplace(both & 0xFFFF, both >> 16);
  }
  return out;
}

// How far two pictures of the same thing are apart where it can be seen, 0 to 255.
float Apart(const Image& ours, int white, const Image& theirs) {
  const auto a = Small(ours, ours, 255.0f / static_cast<float>(white)), b = Small(theirs, ours, 1.0f);
  float sum = 0, weight = 0;
  for (size_t i = 0; i < a.size(); ++i) {
    if (a[i][3] <= 0) continue;
    for (size_t c = 0; c < 3; ++c) sum += std::abs(a[i][c] - b[i][c]) * a[i][3] / 3.0f;
    weight += a[i][3];
  }
  return weight > 0 ? sum / weight : 255.0f;  // one that can't be seen at all is better left alone
}

}  // namespace

bool MakeXboxTextures(install::ExtraContext& ctx) {
  // The same picture, packed in another way, is within 10, and nearly always within 6. What is further apart is other art, such as a sheet
  // with the Xbox's buttons or a photo of another trick.
  constexpr float kSame = 11.0f;
  install::XboxImage disc;
  if (!disc.Open(ctx.image)) return ctx.error = "It can't be read as an Xbox disc.", false;
  std::vector<const install::XboxImage::File*> archives;
  u64 whole = 0, done = 0;
  for (const auto& f : disc.Files()) {
    const std::string name = Lower(f.path);
    // Menus, loading screens, the race display and the crowd. The particles are the same there, only stored more coarsely.
    const bool screens = name.starts_with("data/textures/") && (name.ends_with(".xsh") || name.ends_with("/xboxload.big")) && !name.ends_with("/particle.xsh");
    if (name != "data/char/texxbx.big" && !(name.starts_with("data/models/") && name.ends_with(".big")) && !screens) continue;
    archives.push_back(&f);
    whole += f.size;
  }
  size_t made = 0, other = 0, without = 0, coarser = 0;
  for (const install::XboxImage::File* file : archives) {
    // The PS2 version's, by the same name but for that of the riders'.
    std::string place = Lower(file->path);
    const bool worn = place.starts_with("data/char/");
    if (worn) place = "data/char/texps2.big";
    if (place == "data/textures/xboxload.big") place = "data/textures/ps2load.big";
    const bool loose = place.ends_with(".xsh");
    if (loose) place = place.substr(0, place.size() - 4) + ".ssh";
    const std::string alone = loose ? Lower(file->path) : "";
    std::string upper = place;
    for (char& c : upper) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
    Archive ours, theirs;
    std::vector<u8> ourRoom, theirRoom;
    if (!platform::ReadFile(platform::JoinPath(ctx.files, upper), ours.bytes) || !ours.Read(loose ? place : "")) {
      log::Info("Xbox textures: the PS2 version has no {}", upper);
      ++without;
      done += file->size;
      continue;
    }
    if (!disc.Read(*file, theirs.bytes) || !theirs.Read(alone)) return ctx.error = std::format("{} on the disc is damaged.", file->path), false;
    size_t at = 0;
    for (const common::BigMember& m : theirs.members) {
      if (!ctx.say(whole ? static_cast<float>(static_cast<double>(done + file->size * u64{at++} / theirs.members.size()) / static_cast<double>(whole)) : 0.0f)) return false;
      const std::string name = Lower(m.path);
      // Light maps are made for another sum than the PS2's, and bump maps go with their textures below.
      if (!name.ends_with(".xsh") || name.ends_with("_l.xsh") || name.ends_with("_b.xsh")) continue;
      const std::string stem = name.substr(0, name.size() - 4);
      const common::BigMember* const own = common::FindBigMember(ours.members, stem + ".ssh");
      if (!own) {
        log::Info("Xbox textures: {} has no place in the PS2 version", name);
        ++without;
        continue;
      }
      std::vector<common::XboxShape> pictures;
      std::vector<common::ShapeImage> shapes;
      if (!common::ReadXboxShapeFile(theirs.File(m, theirRoom), pictures) || !common::ReadShapeFile(ours.File(*own, ourRoom), shapes)) {
        log::Warn("Xbox textures: {} can't be read", name);
        continue;
      }
      const int white = TextureWhite(loose ? "" : place, stem + ".ssh");
      const std::string folder = "files/" + upper.substr(0, upper.size() - 4) + "/" + (loose ? "" : stem.substr(stem.rfind('/') + 1) + "/");
      for (size_t i = 0; i < pictures.size(); ++i) {
        // A course's are no larger than the PS2's, and the few that aren't coarser look the same (the owner's decision).
        if (place.starts_with("data/models/")) {
          ++coarser;
          continue;
        }
        Image& picture = pictures[i].image;
        if (picture.Empty()) {
          log::Warn("Xbox textures: picture {} of {} can't be read", i, name);
          continue;
        }
        // A rider's file has the maps of its one picture in it.
        const std::string& kind = pictures[i].name;
        if (const char* const map = worn && kind.ends_with("_b") ? "_b" : worn && kind.ends_with("_g") ? "_g" : nullptr) {
          if (map[1] == 'b') TurnBump(picture);
          if (!ctx.put(std::format("{}0000{}.png", folder, map), picture)) return false;
          ++made;
          continue;
        }
        // Sheets of buttons have another name there, and buttons in other places.
        if (i >= shapes.size() || shapes[i].image.Empty() || (place.starts_with("data/textures/") && shapes[i].shortName != kind)) {
          log::Info("Xbox textures: picture {} of {} has no place in the PS2 version", i, name);
          ++without;
          continue;
        }
        Image& mine = shapes[i].image;
        if (shapes[i].storedAlpha) {
          for (size_t p = 3; p < mine.rgba.size(); p += 4) mine.rgba[p] = static_cast<u8>(std::min(mine.rgba[p] * 2, 255));
        }
        if (const float apart = Apart(mine, white, picture); apart > kSame) {
          log::Detail("Xbox textures: picture {} of {} is another one there ({:.0f}), so the PS2's stays", i, name, apart);
          ++other;
          continue;
        } else {
          log::Detail("Xbox textures: {} {} {:.1f}", name, i, apart);
        }
        // No larger and in blocks, it is a coarser copy: the PS2 has 256 colours of its own for each.
        if (pictures[i].blocks && picture.width <= mine.width && picture.height <= mine.height) {
          ++coarser;
          continue;
        }
        // What can be seen through stays as the PS2 has it: the two cut some things out a little differently, and its models go by its own.
        if (mine.width == picture.width && mine.height == picture.height) {
          for (size_t p = 3; p < mine.rgba.size(); p += 4) picture.rgba[p] = mine.rgba[p];
        }
        if (!ctx.put(std::format("{}{:04}.png", folder, i), picture)) return false;
        ++made;
      }
      const common::BigMember* const pieces = worn ? nullptr : common::FindBigMember(theirs.members, stem + ".xbd");
      const common::BigMember* bumps = pieces ? common::FindBigMember(theirs.members, stem + "_b.xsh") : nullptr;
      if (pieces && !bumps) bumps = common::FindBigMember(theirs.members, stem.substr(0, stem.size() - 1) + "_b.xsh");  // untrack.xsh has untrac_b.xsh
      if (!bumps || !common::ReadXboxShapeFile(theirs.File(*bumps, theirRoom), pictures)) continue;
      for (const auto& [texture, bump] : BumpsOf(theirs.File(*pieces, ourRoom))) {
        if (texture >= shapes.size() || bump >= pictures.size() || pictures[bump].image.Empty()) continue;
        Image map = pictures[bump].image;
        TurnBump(map);
        if (!ctx.put(std::format("{}{:04}_b.png", folder, texture), map)) return false;
        ++made;
      }
    }
    done += file->size;
  }
  log::Info("Xbox textures: {} pictures, {} left out as they are others there, {} as they are no better, {} without a place", made, other, coarser, without);
  return made > 0 || (ctx.error = "None of the game's textures are on it.", false);
}

}  // namespace ssx::games::tricky
