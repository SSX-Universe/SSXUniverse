#include "riders.h"

#include "animations.h"
#include "bytes.h"
#include "outfit.h"
#include "program.h"
#include "ubers.h"
#include "rider_model.h"
#include "wardrobe.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <format>
#include <map>
#include <optional>

namespace ssx::online::ssx3 {
namespace {

constexpr size_t kTableBytes = size_t{1} << 20;  // of an archive, more than its table of files ever is

// The archives the outfits are in, opened when something in them is wanted.
class Archives {
public:
  explicit Archives(std::string filesDir) : filesDir_(std::move(filesDir)) {}

  // `path` is as the game writes it: "data/char/mdlps2.big|zoe_topa.mpf". Modified discs also have files by themselves,
  // as "data/char/mdlps2/zoe_topa.mpf", which the game opens as well (filesys.cpp).
  bool Read(std::string_view path, std::vector<u8>& out) {
    std::vector<u8> packed;
    const size_t bar = path.find('|');
    if (bar == std::string_view::npos ? !ReadLoose(path, packed) : !ReadMember(std::string(path.substr(0, bar)), path.substr(bar + 1), packed)) return false;
    if (!games::common::IsRefPack(packed)) {
      out = std::move(packed);
      return true;
    }
    return games::common::RefPackDecompress(packed, out);
  }

private:
  // Names on the disc are in capitals.
  static std::string Capitals(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(c == '\\' ? '/' : std::toupper(c)); });
    return name;
  }
  bool ReadLoose(std::string_view path, std::vector<u8>& out) const {
    // From the disc's own table, which may be damaged: nothing but a plain name within the install.
    const bool plain = std::all_of(path.begin(), path.end(), [](char c) { return c > ' ' && c < 0x7F && c != ':'; });
    return plain && !path.empty() && path.find("..") == std::string_view::npos && platform::ReadFile(platform::JoinPath(filesDir_, Capitals(std::string(path))), out);
  }
  bool ReadMember(std::string archive, std::string_view name, std::vector<u8>& out) {
    archive = Capitals(std::move(archive));
    const auto [found, added] = open_.try_emplace(archive);
    Archive& a = found->second;
    if (added) {
      if (a.file.Open(platform::JoinPath(filesDir_, archive))) {
        std::vector<u8> table(static_cast<size_t>(std::min<u64>(kTableBytes, a.file.Size())));
        if (!a.file.ReadAt(0, table.data(), table.size()) || !games::common::ReadBigArchive(table, a.members, nullptr, a.file.Size())) a.members.clear();
      }
      if (a.members.empty()) log::Warn("SSX 3: {} can't be read", archive);
    }
    const games::common::BigMember* member = games::common::FindBigMember(a.members, name);
    if (!member) return false;
    out.resize(member->size);
    return a.file.ReadAt(member->offset, out.data(), out.size());
  }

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

// How one of this game's riders moves; null for another's.
const RiderMoves* MovesOf(const online::Character& rider) {
  return rider.moves && std::string_view(rider.moves->GameId()) == "ssx3" ? static_cast<const RiderMoves*>(rider.moves.get()) : nullptr;
}

// Who goes by this key, or null.
const games::ssx3::EventCharacter* Find(std::string_view key) {
  const std::vector<games::ssx3::EventCharacter>& all = games::ssx3::EventCharacters();
  const auto who = std::find_if(all.begin(), all.end(), [&](const games::ssx3::EventCharacter& c) { return !key.empty() && key == c.artKey; });
  return who == all.end() ? nullptr : &*who;
}

bool ReadClothes(const std::string& filesDir, int who, std::string_view outfit, std::optional<Clothes>& out) {
  std::vector<u8> table;
  if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/CHAR/BOLTPS2.DAT"), table)) return false;
  out.emplace(table, who);
  if (!out->Read(outfit)) log::Warn("SSX 3: this can't be worn: {}", outfit);
  return true;
}

}  // namespace

bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view wear, online::Character& out, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const games::ssx3::EventCharacter* who = Find(key);
  if (!who) return fail(std::format("SSX 3 has no rider {}", key));
  out.name = who->name;

  const UberChoices ubers = TakeUbers(wear);
  std::optional<Clothes> clothes;
  if (!ReadClothes(filesDir, who->id, wear, clothes)) return fail("the riders' outfits can't be read");
  const OutfitFiles outfit = clothes->Files();
  Archives archives(filesDir);
  std::vector<ModelFile> models;
  std::vector<std::vector<u8>> textures;
  for (const OutfitFiles::Model& model : outfit.models) {
    ModelFile file{.name = model.name, .simpler = model.simpler};
    if (archives.Read(model.file, file.data)) models.push_back(std::move(file));
    else log::Warn("SSX 3: {} has no {}", who->name, model.file);
  }
  for (const std::string& path : outfit.textures) {
    if (std::vector<u8> bytes; archives.Read(path, bytes)) textures.push_back(std::move(bytes));
    else log::Warn("SSX 3: {} has no {}", who->name, path);
  }
  std::vector<std::vector<u8>> shines(2);
  for (size_t i = 0; i < shines.size(); ++i) (void)platform::ReadFile(platform::JoinPath(filesDir, i == 0 ? "DATA/TEXTURES/PARTICLE.SSH" : "DATA/TEXTURES/EFFECTS.SSH"), shines[i]);
  RiderModel model;
  std::string why;
  if (!BuildRider(models, textures, shines, model, &why)) return fail(std::format("{} can't be put together: {}", who->name, why));

  std::vector<u8> motion;
  if (!archives.Read("data/char/anm.big|data/char/basic.afl", motion)) return fail("the riders' animations can't be read");
  std::vector<u8> program;
  (void)platform::ReadFile(platform::JoinPath(filesDir, kProgram), program);
  out.figure = std::move(model.figure);
  out.simpler = std::move(model.simpler);
  Build build = BuildOf(filesDir, who->id);
  build.ubers = ubers;
  // visualfx/attachedemitterfx.h: 20 kinds, two at once from 50 on, on 26 places (cAttachedEmitterFX::findBones).
  constexpr i32 kKinds = 20, kPairsFrom = 50, kPlaces = 26;
  for (const OutfitFiles::Effect& e : outfit.effects) {
    const bool kind = e.kind >= kPairsFrom ? e.kind - kPairsFrom + 1 < kKinds : e.kind >= 0 && e.kind < kKinds;
    const auto place = [](i32 p) { return p >= -1 && p < kPlaces; };
    if (kind && place(e.places[0]) && place(e.places[1])) build.effects.push_back({e.kind, {e.places[0], e.places[1]}, e.piece});
    else log::Warn("SSX 3: {} wears an effect the game hasn't ({}, {} {})", who->name, e.kind, e.places[0], e.places[1]);
  }
  auto moves = std::make_shared<RiderMoves>(std::move(motion), program, std::move(model.skeleton), build);
  if (moves->Clips() == 0) return fail("the riders' animations are damaged");
  out.moves = std::move(moves);
  return online::ValidFigure(out.figure, error);
}

std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return nullptr;
  };
  const games::ssx3::EventCharacter* who = Find(key);
  std::optional<Clothes> clothes;
  if (!who) return fail(std::format("SSX 3 has no rider {}", key));
  const UberChoices ubers = TakeUbers(outfit);
  if (!ReadClothes(filesDir, who->id, outfit, clothes)) return fail("The riders' outfits can't be read.");
  if (!clothes->HasChoice()) return fail(std::format("{} has no other clothes to wear.", who->name));
  // cBEBoltInterface::getIconFile
  constexpr const char* kIcons[] = {"moby", "kaori", "arielle", "mac", "zoe", "grommet", "elise", "rocco", "psymon", "deiter"};
  constexpr const char* kArchives[] = {"moby", "kaori", "alleg", "mac", "zoe", "griff", "elise", "nate", "psymo", "viggo"};
  std::vector<Image> pictures;
  std::vector<std::string> names;
  const size_t i = static_cast<size_t>(who->id);
  std::vector<u8> bytes;
  std::vector<games::common::ShapeImage> shapes;
  if (i < std::size(kIcons) && Archives(filesDir).Read(std::format("data/char/{}txp.big|{}_icons.ssh", kArchives[i], kIcons[i]), bytes) && games::common::ReadShapeFile(bytes, shapes)) {
    for (games::common::ShapeImage& s : shapes) {
      if (s.image.Empty()) continue;
      for (size_t a = 3; s.storedAlpha && a < s.image.rgba.size(); a += 4) s.image.rgba[a] = static_cast<u8>(std::min(255, s.image.rgba[a] * 2));
      pictures.push_back(std::move(s.image));
      names.push_back(std::move(s.shortName));
    }
  } else {
    log::Warn("SSX 3: the pictures of {}'s clothes can't be read", who->name);
  }
  return MakeWardrobe(std::move(*clothes), who->id, ubers, filesDir, std::move(pictures), names);
}

std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& rider, const online::LightAround& light, std::string* error) {
  const RiderMoves* moves = MovesOf(rider);
  std::vector<u8> motion, program;
  if (!moves || !Archives(filesDir).Read("data/char/anm.big|data/char/fe.afl", motion)) {
    if (error) *error = "the menus' animations can't be read";
    return nullptr;
  }
  (void)platform::ReadFile(platform::JoinPath(filesDir, kProgram), program);
  return MakeStanding(*moves, std::move(motion), program, light, moves->Who().effects.empty() ? std::vector<Image>{} : ThrownPictures(filesDir));
}

std::vector<Image> ThrownPictures(const std::string& filesDir) {
  constexpr std::pair<size_t, const char*> kThrown[] = {{5, "spry"}, {6, "impt"}, {14, "tmb1"}, {15, "tmb2"}, {16, "tmb3"}, {17, "tmb4"}, {18, "tmb5"},
                                                        {19, "tmb6"}, {20, "tmb7"}, {21, "tmb8"}, {22, "sprk"}, {23, "exlm"}, {24, "ospk"}, {25, "brth"},
                                                        {38, "bsha"}, {41, "rdha"}, {56, "wake"}, {57, "yrbn"}, {58, "orbn"}, {59, "rrbn"},
                                                        {60, "brbn"}, {61, "prbn"}, {62, "psmr"}, {63, "strm"}};
  std::vector<Image> pictures(64);
  for (const char* file : {"DATA/TEXTURES/PARTICLE.SSH", "DATA/TEXTURES/EFFECTS.SSH"}) {
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> shapes;
    if (!platform::ReadFile(platform::JoinPath(filesDir, file), bytes) || !games::common::ReadShapeFile(bytes, shapes)) continue;
    for (const auto& [number, name] : kThrown) {
      const games::common::ShapeImage* shape = games::common::FindShape(shapes, name);
      if (!shape || shape->image.Empty() || !pictures[number].Empty()) continue;
      Image& image = pictures[number] = shape->image;
      for (size_t i = 3; shape->storedAlpha && i < image.rgba.size(); i += 4) image.rgba[i] = static_cast<u8>(std::min(255, image.rgba[i] * 2));
    }
  }
  for (const auto& [number, name] : kThrown) {
    if (pictures[number].Empty()) log::Warn("SSX Online: the picture {} of what riders throw up is missing", name);
  }
  return pictures;
}

std::string_view FrontEndLight(const online::Character& rider) {
  const RiderMoves* moves = MovesOf(rider);
  constexpr std::string_view kLights[] = {"moby", "kaori", "allegra", "mac", "zoe", "griff", "elise", "elise", "elise", "viggo"};
  const size_t who = moves ? static_cast<size_t>(moves->Who().who) : std::size(kLights);
  return who < std::size(kLights) ? kLights[who] : "fe_map";
}

}  // namespace ssx::online::ssx3
