#include "ssx/games/common/texture_pack.h"

#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/core/sha256.h"
#include "ssx/games/common/texture_index.h"
#include "ssx/games/common/texture_name.h"
#include "ssx/platform/file.h"
#include "ssx/vfs/file_set.h"
#include "ssx/vfs/seven_zip.h"
#include "ssx/vfs/zip_writer.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <set>

namespace ssx::games::common {
namespace {

constexpr u64 kMostPicture = u64{64} << 20;  // 4096 pixels a side take 22 MB as BC7

// The serials of the discs that SSX Universe knows, as each game's importer has them.
constexpr std::pair<const char*, const char*> kSerials[] = {{"slus-20095", "ssx"}, {"slus-20326", "tricky"}, {"slus-20772", "ssx3"}};

// Packs whose name isn't in them, by the SHA-256 of the file they are handed out as.
struct Known {
  const char *game, *sha256, *author, *name;
};
constexpr Known kKnown[] = {
    {"ssx", "b58f6e55444a0c3fc39cc439ba19ada712696c58079656428cec6538a807c87e", "Bl4ckH4nd", "Bl4ckH4nd SSX Texture Pack"},
    {"tricky", "38049ae022c6bc22aec3a458a0ccad280988d7e91cbb00dd13fb5ad7e0522a36", "Bl4ckH4nd", "Bl4ckH4nd SSX Tricky Texture Pack"},
    {"ssx3", "69f6f778cec89ecf22e508e604aef5cf5e6c9d7ef6db4cd292e8d585102ac3ea", "Bl4ckH4nd", "Bl4ckH4nd SSX 3 Texture Pack"},
};

std::string Lower(std::string s) {
  for (char& c : s) c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return s;
}

// The game that a file of a pack is for, and its name in the pack; no game for one that isn't of any.
std::string GameOf(const std::string& name, std::string& file) {
  const std::string low = Lower(name);
  const size_t slash = low.rfind('/'), folder = low.rfind("/replacements/");
  file = low.substr(slash == std::string::npos ? 0 : slash + 1);
  if (folder == std::string::npos || (!file.ends_with(".dds") && !file.ends_with(".png")) || !ReadReplacementName(file)) return {};
  const std::string before = "/" + low.substr(0, folder);
  for (const auto& [serial, game] : kSerials) {
    if (before.ends_with(std::string("/") + serial)) return game;
  }
  return "?";
}

// Pictures of 16-bit textures are frames of the films, which SSX Universe plays itself, and what the PS2 had drawn.
bool OfUse(const std::string& file) {
  const size_t dash = file.rfind('-');
  const unsigned long bits = std::strtoul(file.c_str() + dash + 1, nullptr, 16);
  return (bits & 63) != 2 && (bits & 63) != 10;
}

std::string HashOf(const std::string& path, const std::function<bool(float)>& say) {
  platform::FileReader file;
  if (!file.Open(path)) return {};
  Sha256 hash;
  std::vector<u8> part(4 << 20);
  for (u64 at = 0; at < file.Size(); at += part.size()) {
    part.resize(static_cast<size_t>(std::min<u64>(part.size(), file.Size() - at)));
    if (!file.ReadAt(at, part.data(), part.size()) || (say && !say(0.0f))) return {};
    hash.Update(part.data(), part.size());
  }
  return Sha256::ToHex(hash.Finish());
}

std::string Slug(const std::string& s) {
  std::string out;
  for (const char c : Lower(s)) {
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out += c;
    else if (!out.empty() && out.back() != '-') out += '-';
  }
  out = out.substr(0, 40);
  while (out.ends_with('-')) out.pop_back();
  return out.empty() ? "pack" : out;
}

std::string IdOf(const std::string& author, const std::string& name) { return (author.empty() ? "pcsx2" : Slug(author)) + "." + Slug(name); }

}  // namespace

std::string KnownPackMod(std::string_view game) {
  for (const Known& k : kKnown) {
    if (game == k.game) return IdOf(k.author, k.name);
  }
  return {};
}

TexturePack ConvertTexturePack(const std::string& path, const std::string& zipPath, std::string& error, const std::function<bool(float)>& say) {
  const auto refuse = [&](std::string why) { return error = std::move(why), TexturePack::Refused; };
  const bool seven = !platform::IsDirectory(path) && vfs::SevenZipReader::IsOne(path);
  vfs::SevenZipReader packed;
  vfs::FileSet plain;
  if (seven ? !packed.Open(path, error) : !plain.Open(path, error)) return seven ? TexturePack::Refused : TexturePack::NotOne;

  std::set<std::string> games;
  std::string file, game;
  u64 whole = 0;
  bool ours = false;
  // A folder may be that of the serial, or the one in it.
  const std::string folder = platform::IsDirectory(path) ? path + "/" : "";
  const auto look = [&](std::string name, u64 size) {
    name = folder + name;
    ours = ours || Lower(name).ends_with("mod.json") || Lower(name).ends_with("modinfo.json");
    if (const std::string of = GameOf(name, file); !of.empty()) games.insert(of), whole += size;
  };
  if (seven) for (const auto& e : packed.Entries()) look(e.name, e.size);
  else for (const auto& e : plain.Entries()) look(e.name, e.size);
  if (ours) return seven ? refuse("Mods can't be read from a .7z. Unpack it, and add the folder or .zip in it.") : TexturePack::NotOne;
  if (games.empty()) return seven ? refuse("There is no mod in it that SSX Universe knows: neither a mod.json nor a texture pack for PCSX2.") : TexturePack::NotOne;
  if (games.contains("?")) return refuse("It is a texture pack for PCSX2, but of a game or a version that SSX Universe doesn't have. It takes those of the American SSX, SSX Tricky and SSX 3.");
  if (games.size() > 1) return refuse("It has textures for more than one game. Unpack it, and add the folder of each game by itself.");
  game = *games.begin();
  // Pictures are kept as they are, so that they can be shown straight from the zip; more than that wouldn't go into one.
  if (whole > 0xF0000000ull) return refuse(std::format("It is too big: it has {} GB in it, and 4 is the most.", whole >> 30));

  std::string name = platform::FileName(path), author;
  if (const size_t dot = name.rfind('.'); dot != std::string::npos && !platform::IsDirectory(path)) name.resize(dot);
  if (const std::string hash = seven ? HashOf(path, say) : std::string(); !hash.empty()) {
    for (const Known& k : kKnown) {
      if (hash == k.sha256) name = k.name, author = k.author;
    }
  }
  std::string json = std::format("{{\n  \"format\": 1,\n  \"id\": \"{}\",\n  \"game\": \"{}\",\n  \"name\": {},\n", IdOf(author, name), game, JsonQuoted(name));
  if (!author.empty()) json += std::format("  \"author\": {},\n", JsonQuoted(author));
  json += "  \"type\": \"texture\",\n  \"tags\": [\"PCSX2 Texture Pack\"],\n  \"description\": \"A texture pack made for the PCSX2 emulator.\"\n}\n";

  constexpr const char* kFull = "It couldn't be written to the mods folder. Is the disk full?";
  vfs::ZipWriter zip;
  if (!zip.Open(zipPath) || !zip.Add("mod.json", {reinterpret_cast<const u8*>(json.data()), json.size()})) return refuse(kFull);
  std::set<std::string> done;
  std::string list;  // kPictureList
  u64 written = 0;
  std::string why;
  const auto put = [&](const std::string& from, std::span<const u8> bytes) {
    GameOf(folder + from, file);
    written += bytes.size();
    if (say && !say(whole > 0 ? static_cast<float>(static_cast<double>(written) / static_cast<double>(whole)) : 1.0f)) return why = "It was stopped.", false;
    PackedInfo info;
    const bool good = file.ends_with(".dds") ? ReadPackedInfo(bytes.first(std::min(bytes.size(), kPackedHeader)), bytes.size(), info) : bytes.size() > 8 && std::memcmp(bytes.data(), "\x89PNG", 4) == 0;
    if (!good) return log::Warn("Texture pack: {} is of a kind that can't be shown", from), true;
    if (!done.insert(file).second) return true;
    if (PictureFacts f; ReadPictureFacts(bytes, f)) list += std::format("{} {} {} {} {} {}\n", file, f.width, f.height, f.colour[0], f.colour[1], f.colour[2]);
    return zip.Add("replacements/" + file, bytes, true) || (why = kFull, false);
  };
  const auto wants = [&](const std::string& n, u64 size) { return !GameOf(folder + n, file).empty() && OfUse(file) && size <= kMostPicture; };
  if (seven) {
    if (!packed.ReadAll([&](const auto& e) { return wants(e.name, e.size); }, [&](const auto& e, std::span<const u8> bytes) { return put(e.name, bytes); }, error)) return refuse(why.empty() ? error : why);
  } else {
    std::vector<u8> bytes;
    for (const auto& e : plain.Entries()) {
      if (!wants(e.name, e.size)) continue;
      if (!plain.Read(e, kMostPicture, bytes)) return refuse(e.name + " in it is damaged.");
      if (!put(e.name, bytes)) return refuse(why);
    }
  }
  if (done.empty()) return refuse("None of its pictures can be shown. They have to be PNGs, or DDS files packed as BC7.");
  if (!zip.Add(kPictureList, {reinterpret_cast<const u8*>(list.data()), list.size()}) || !zip.Close()) return refuse(kFull);
  error.clear();
  log::Info("Converted {}, a texture pack for PCSX2: {} pictures", name, done.size());
  return TexturePack::Converted;
}

}  // namespace ssx::games::common
