#include "riders.h"

#include "animations.h"
#include "bytes.h"
#include "outfit.h"
#include "program.h"
#include "rider_model.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <format>
#include <map>

namespace ssx::online::ssx3 {
namespace {

constexpr size_t kTableBytes = size_t{1} << 20;  // of an archive, more than its table of files ever is

// The archives the outfits are in, opened when something in them is wanted.
class Archives {
public:
  explicit Archives(std::string filesDir) : filesDir_(std::move(filesDir)) {}

  // `path` is as the game writes it: "data/char/mdlps2.big|zoe_topa.mpf".
  bool Read(std::string_view path, std::vector<u8>& out) {
    const size_t bar = path.find('|');
    if (bar == std::string_view::npos) return false;
    std::string archive(path.substr(0, bar));
    std::transform(archive.begin(), archive.end(), archive.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    const auto [found, added] = open_.try_emplace(archive);
    Archive& a = found->second;
    if (added) {
      if (a.file.Open(platform::JoinPath(filesDir_, archive))) {
        std::vector<u8> table(static_cast<size_t>(std::min<u64>(kTableBytes, a.file.Size())));
        if (!a.file.ReadAt(0, table.data(), table.size()) || !games::common::ReadBigArchive(table, a.members, nullptr, a.file.Size())) a.members.clear();
      }
      if (a.members.empty()) log::Warn("SSX 3: {} can't be read", archive);
    }
    const games::common::BigMember* member = games::common::FindBigMember(a.members, path.substr(bar + 1));
    if (!member) return false;
    std::vector<u8> packed(member->size);
    if (!a.file.ReadAt(member->offset, packed.data(), packed.size())) return false;
    if (!games::common::IsRefPack(packed)) {
      out = std::move(packed);
      return true;
    }
    return games::common::RefPackDecompress(packed, out);
  }

private:
  struct Archive {
    platform::FileReader file;
    std::vector<games::common::BigMember> members;
  };
  std::string filesDir_;
  std::map<std::string, Archive> open_;
};

// How tall they are, which foot they ride with and how heavy they are: DATA/BE/CHARDB.DBL (tBECharacterDB), and for the cheat characters, who
// aren't in it, cBECharacterInterface::getScale.
Build BuildOf(const std::string& filesDir, int rider) {
  constexpr size_t kRecord = 0x88;
  constexpr int kInTheTable = 10, kWeight = 100;
  if (rider >= kInTheTable) {
    constexpr std::array<float, 20> kSizes{0.98f, 0.85f, 0.9f, 1.0f, 0.85f, 0.75f, 0.9f, 0.75f, 1.0f, 1.0f, 1.2f, 1.0f, 1.3f, 1.3f, 0.9f, 0.9f, 1.5f, 0.9f, 0.7f, 2.0f};
    const size_t i = static_cast<size_t>(rider - kInTheTable);
    return {.who = rider, .size = i < kSizes.size() ? kSizes[i] : 1.0f, .weight = kWeight};
  }
  std::vector<u8> bytes;
  if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/BE/CHARDB.DBL"), bytes)) return {.who = rider, .weight = kWeight};
  const Bytes d(bytes);
  const size_t at = static_cast<size_t>(rider) * kRecord;
  const u32 hundredths = d.U32(at + 0x48);
  return {.who = rider, .size = hundredths >= 10 && hundredths <= 300 ? static_cast<float>(hundredths) * 0.01f : 1.0f, .goofy = d.U32(at + 0x44) != 0, .weight = std::clamp(d.I32(at + 0x40), 0, 1000)};
}

}  // namespace

bool LoadRider(const std::string& filesDir, std::string_view key, online::Character& out, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const std::vector<games::ssx3::EventCharacter>& all = games::ssx3::EventCharacters();
  const auto who = std::find_if(all.begin(), all.end(), [&](const games::ssx3::EventCharacter& c) { return !key.empty() && key == c.artKey; });
  if (who == all.end()) return fail(std::format("SSX 3 has no rider {}", key));
  out.name = who->name;

  std::vector<u8> table;
  if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/CHAR/BOLTPS2.DAT"), table)) return fail("the riders' outfits can't be read");
  const OutfitFiles outfit = DefaultOutfit(table, who->id);
  Archives archives(filesDir);
  std::vector<ModelFile> models;
  std::vector<std::vector<u8>> textures;
  for (const OutfitFiles::Model& model : outfit.models) {
    ModelFile file{.name = model.name};
    if (archives.Read(model.file, file.data)) models.push_back(std::move(file));
    else log::Warn("SSX 3: {} has no {}", who->name, model.file);
  }
  for (const std::string& path : outfit.textures) {
    if (std::vector<u8> bytes; archives.Read(path, bytes)) textures.push_back(std::move(bytes));
    else log::Warn("SSX 3: {} has no {}", who->name, path);
  }
  RiderModel model;
  std::string why;
  if (!BuildRider(models, textures, model, &why)) return fail(std::format("{} can't be put together: {}", who->name, why));

  std::vector<u8> motion;
  if (!archives.Read("data/char/anm.big|data/char/basic.afl", motion)) return fail("the riders' animations can't be read");
  std::vector<u8> program;
  (void)platform::ReadFile(platform::JoinPath(filesDir, kProgram), program);
  out.figure = std::move(model.figure);
  auto moves = std::make_shared<RiderMoves>(std::move(motion), program, std::move(model.skeleton), BuildOf(filesDir, who->id));
  if (moves->Clips() == 0) return fail("the riders' animations are damaged");
  out.moves = std::move(moves);
  return online::ValidFigure(out.figure, error);
}

}  // namespace ssx::online::ssx3
