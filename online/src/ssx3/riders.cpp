#include "riders.h"

#include "animations.h"
#include "bytes.h"
#include "guests.h"
#include "outfit.h"
#include "program.h"
#include "ubers.h"
#include "rider_model.h"
#include "sounds.h"
#include "wardrobe.h"
#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/games/common/art.h"
#include "ssx/games/common/ea_archive.h"
#include "ssx/games/common/ea_big.h"
#include "ssx/games/common/ea_refpack.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/ssx3/events.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <format>
#include <functional>
#include <map>
#include <numbers>
#include <optional>

namespace ssx::online::ssx3 {
namespace {

// The archives the outfits are in, or the folders in their place, opened when something in them is wanted.
class Archives {
public:
  explicit Archives(std::string filesDir) : filesDir_(std::move(filesDir)) {}

  // `path` is as the game writes it: "data/char/mdlps2.big|zoe_topa.mpf". Modified discs also have files by themselves,
  // as "data/char/mdlps2/zoe_topa.mpf", which the game opens as well (filesys.cpp).
  bool Read(std::string_view path, std::vector<u8>& out) {
    const size_t bar = path.find('|');
    if (bar != std::string_view::npos) return ReadMember(std::string(path.substr(0, bar)), path.substr(bar + 1), out);
    std::vector<u8> packed;
    if (!ReadLoose(path, packed)) return false;
    if (games::common::IsRefPack(packed)) return games::common::RefPackDecompress(packed, out);
    out = std::move(packed);
    return true;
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
    games::common::EaArchive& a = found->second;
    if (std::string why; added && !a.Open(platform::JoinPath(filesDir_, archive), &why)) log::Warn("SSX 3: {} can't be read: {}", archive, why);
    const games::common::EaArchive::File* file = a.Find(name);
    return file && a.Read(*file, out);
  }

  std::string filesDir_;
  std::map<std::string, games::common::EaArchive> open_;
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

// One of the game's scenes, by its name: its script, animations and sounds.
class SceneFile {
public:
  bool Open(Archives& archives, std::string_view name) {
    const auto read = [&](std::string_view path, std::vector<u8>& out) { return archives.Read(std::format("data/scripts/scdat.big|data/scripts/{}", path), out); };
    // The names of all scenes, one after the other; the files go by their places among them.
    std::vector<u8> names;
    if (!read("scmasterdbg.dat", names)) return false;
    number_ = 0;
    for (size_t at = 0; at < names.size();) {
      const size_t end = static_cast<size_t>(std::find(names.begin() + static_cast<ptrdiff_t>(at), names.end(), u8{0}) - names.begin());
      if (std::string_view(reinterpret_cast<const char*>(&names[at]), end - at) == name) {
        return read(std::format("{:08}.big", number_), file_) && games::common::ReadBigArchive(file_, members_);
      }
      if (end > at) ++number_;
      at = end + 1;
    }
    return false;
  }
  // Such as "scr" and "isb"; empty if it has none.
  std::span<const u8> Member(std::string_view start, std::string_view ending) const {
    const games::common::BigMember* m = games::common::FindBigMember(members_, std::format("{}{:08}.{}", start, number_, ending));
    return m ? games::common::BigMemberData(file_, *m) : std::span<const u8>{};
  }

private:
  int number_ = 0;
  std::vector<u8> file_;
  std::vector<games::common::BigMember> members_;
};

// The game's scenes of riding up in the gondola between two peaks (cSSXScriptEngine::PlayTransportSequence): one for each
// rider, two for when several go together, and one for anybody. Each is one animation, over and over, somewhere in the cabin.
std::vector<GondolaScene> GondolaScenes(Archives& archives, int rider) {
  constexpr const char* kNames[] = {"moby", "kaori", "arielle", "mac", "zoe", "grommet", "elise", "rocco", "psymon", "deiter"};  // as the scenes call them, by the game's numbers
  constexpr online::Vec3 kMiddle{41.0f, 0.0f, -606.0f};  // of the cabin's floor, from where it hangs, as places in the scenes are (cm)
  if (rider < 0) return {};
  std::vector<GondolaScene> scenes;
  // The hidden characters have none: theirs is that of one of these.
  for (const std::string& name : {std::format("inair_{}", kNames[static_cast<size_t>(rider) % std::size(kNames)]), std::string("inair_multiplayer"), std::string("inair")}) {
    SceneFile file;
    std::vector<u8> clips;
    if (!file.Open(archives, "transport\\gond_" + name)) continue;
    const std::span<const u8> packed = file.Member("anm", "afl");
    if (!games::common::IsRefPack(packed)) clips.assign(packed.begin(), packed.end());
    else if (!games::common::RefPackDecompress(packed, clips)) continue;
    // The script's actors: a header (tInSeqEntityHeader and tSSXHeaderActor), then nine channels, each with its size. The
    // first has the animations, the fourth to the ninth where they are and how they are turned: one key each that never
    // changes, whose curve's last number it is (tInSeqSplineChannelKey).
    const Bytes d(file.Member("scr", "isb"));
    constexpr u32 kActor = 5, kActorHeader = 40, kActorChannels = 9;
    for (size_t at = 0; d.Has(at, kActorHeader); at += 4) {
      if (d.U16(at) != kActorHeader || d.U8(at + 2) != kActorChannels || d.U8(at + 3) != kActor) continue;
      std::array<size_t, kActorChannels> channels;
      size_t next = at + kActorHeader;
      for (size_t& c : channels) c = next + 4, next = c + d.U16(next + 2);
      const auto value = [&](size_t channel) {
        const float v = d.F32(channels[channel] + 4 + 4 + 3 * 4);
        return std::abs(v) < 1000.0f ? v : 0.0f;  // the cabin is no larger, and a turn is in degrees
      };
      const online::Vec3 place = online::Vec3{value(3), value(4), value(5)} - kMiddle;
      scenes.push_back({.clips = clips, .clip = static_cast<int>(d.U16(channels[0] + 4 + 8)), .at = place * 0.01f, .turn = value(8)});
      // What the game shows by where its camera is, seen from outside: only Zoe has a use for the board: she leans on it.
      // Psymon is outside: he comes up behind the window at the end, hangs upside down from the roof into a side window, and
      // comes up in front of the camera, which is where he is moved out through the wall for ours.
      constexpr size_t kZoe = 4, kNate = 7, kPsymon = 8;
      const size_t who = static_cast<size_t>(rider) % std::size(kNames);
      if (!name.ends_with(kNames[who])) continue;  // one for anybody
      scenes.back().board = who == kZoe;
      if (who == kNate) scenes.back().at = scenes.back().at + online::Vec3{0.18f, 0.22f, 0.0f};  // his toes only just miss the bench
      if (who == kPsymon) scenes.back().outside = {{0.0f, {0.0f, 0.06f, 0.0f}}, {4.45f, {}}, {9.05f, {-0.95f, 0.0f, 0.0f}}};
    }
  }
  return scenes;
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

// Cuts which piece is to be painted off the clothes, where it comes last (Content::OpenClothes); -1 for none.
i32 TakePainted(std::string_view& wear) {
  const size_t mark = wear.find(online::kPaintedMark);
  if (mark == std::string_view::npos) return -1;
  i32 id = -1;
  std::from_chars(wear.data() + mark + 1, wear.data() + wear.size(), id);
  wear = wear.substr(0, mark);
  return id;
}

bool ReadClothes(const std::string& filesDir, int who, std::string_view outfit, std::optional<Clothes>& out) {
  std::vector<u8> table;
  if (!platform::ReadFile(platform::JoinPath(filesDir, "DATA/CHAR/BOLTPS2.DAT"), table)) return false;
  out.emplace(table, who);
  if (!out->Read(outfit)) log::Warn("SSX 3: this can't be worn: {}", outfit);
  return true;
}

// How much a place shines is in a picture's opacity, and is nearly nothing on most of them: that would make it all but unseen
// in a painting program, and blinding with a picture that has none. So pictures to paint on are without, and one that is put on
// gets that of the game's.
Image WithoutShine(Image image) {
  for (size_t i = 3; i < image.rgba.size(); i += 4) image.rgba[i] = 255;
  return image;
}
void PaintOver(Image& image, Image with) {
  const Image shine = std::exchange(image, std::move(with));
  (void)games::common::TakeAlpha(image.rgba, image.width, image.height, shine.rgba, shine.width, shine.height);
}

// What a texture of the clothes is, by the game's numbers; null for what isn't part of an outfit: the board, and what they
// have in their hand in menus.
const char* PartName(u8 kind) {
  constexpr const char* kNames[] = {"Suit", "Head", "Headwear", "Boots and gloves", nullptr, "Accessory", "Accessory"};
  return kind < std::size(kNames) ? kNames[kind] : nullptr;
}

// "data/char/mactxp.big|mac_Suit_A01_B01.ssh": "mac_suit_a01_b01"
std::string TextureKey(const std::string& path) {
  std::string key = path.substr(path.find_last_of("|/") + 1);
  key.resize(std::min(key.rfind('.'), key.size()));
  for (char& c : key) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
  return key;
}

// Which places of a texture that two kinds of clothing share are those of `piece`, in its rows: 255 there and 0 elsewhere. The files
// don't say, but the game has one for every pair of them: what is the piece's changes with it, and the rest with the other.
// Empty if there is nothing to tell it by.
std::vector<u8> PlacesOf(Archives& archives, const Clothes& clothes, i32 piece, u32 width, u32 height) {
  constexpr size_t kEnough = 6;  // of each kind
  std::vector<std::vector<Image>> sheets;  // by the other, then by the piece
  for (const std::vector<std::string>& row : clothes.Sheets(piece, kEnough)) {
    std::vector<Image>& to = sheets.emplace_back();
    for (const std::string& path : row) {
      std::vector<u8> bytes;
      std::vector<games::common::ShapeImage> shapes;
      if (archives.Read(path, bytes) && games::common::ReadShapeFile(bytes, shapes) && !shapes.empty() && shapes[0].image.width == width && shapes[0].image.height == height) to.push_back(std::move(shapes[0].image));
    }
    if (to.size() != row.size()) sheets.pop_back();
  }
  if (sheets.empty() || sheets[0].empty()) return {};
  const size_t across = sheets[0].size(), down = sheets.size(), pixels = size_t{width} * height;
  if (across < 2 && down < 2) return {};
  // How far the colour is from its mean, on the whole, as one changes and the other is evened out; above 0 for the piece's.
  std::vector<float> lead(pixels);
  for (size_t i = 0; i < pixels; ++i) {
    for (size_t c = 0; c < 3; ++c) {
      const auto at = [&](size_t y, size_t x) { return static_cast<float>(sheets[y][x].rgba[i * 4 + c]); };
      float all = 0.0f;
      for (size_t y = 0; y < down; ++y) for (size_t x = 0; x < across; ++x) all += at(y, x) / static_cast<float>(across * down);
      for (size_t x = 0; x < across; ++x) {
        float mean = 0.0f;
        for (size_t y = 0; y < down; ++y) mean += at(y, x) / static_cast<float>(down);
        lead[i] += std::abs(mean - all) / static_cast<float>(across);
      }
      for (size_t y = 0; y < down; ++y) {
        float mean = 0.0f;
        for (size_t x = 0; x < across; ++x) mean += at(y, x) / static_cast<float>(across);
        lead[i] -= std::abs(mean - all) / static_cast<float>(down);
      }
    }
  }
  // A place by itself says little: with those around it.
  const auto around = [&](int radius) {
    const int w = static_cast<int>(width), h = static_cast<int>(height);
    std::vector<float> sums(static_cast<size_t>(w + 1) * static_cast<size_t>(h + 1)), out(pixels);
    const auto sum = [&](int x, int y) -> float& { return sums[static_cast<size_t>(y) * static_cast<size_t>(w + 1) + static_cast<size_t>(x)]; };
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) sum(x + 1, y + 1) = lead[static_cast<size_t>(y * w + x)] + sum(x, y + 1) + sum(x + 1, y) - sum(x, y);
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        const int l = std::max(x - radius, 0), t = std::max(y - radius, 0), r = std::min(x + radius + 1, w), b = std::min(y + radius + 1, h);
        out[static_cast<size_t>(y * w + x)] = (sum(r, b) - sum(l, b) - sum(r, t) + sum(l, t)) / static_cast<float>((r - l) * (b - t));
      }
    }
    return out;
  };
  constexpr float kClear = 0.75f;  // of 255: the colours are rounded, and some places look the same with everything
  const std::vector<float> near = around(1), wider = around(3), widest = around(10);
  std::vector<u8> own(pixels);
  for (size_t i = 0; i < pixels; ++i) own[i] = (std::abs(near[i]) > kClear ? near[i] : std::abs(wider[i]) > kClear ? wider[i] : widest[i]) > 0.0f ? 255 : 0;
  // Specks in the other's are its own.
  const size_t speck = pixels / 100;
  std::vector<bool> seen(pixels);
  for (size_t i = 0; i < pixels; ++i) {
    if (seen[i]) continue;
    std::vector<size_t> patch{i};
    seen[i] = true;
    for (size_t n = 0; n < patch.size(); ++n) {
      const size_t at = patch[n], x = at % width, y = at / width;
      const auto look = [&](bool there, size_t next) {
        if (there && !seen[next] && own[next] == own[at]) seen[next] = true, patch.push_back(next);
      };
      look(x > 0, at - 1), look(x + 1 < width, at + 1), look(y > 0, at - width), look(y + 1 < height, at + width);
    }
    for (const size_t at : patch) {
      if (patch.size() < speck) own[at] = static_cast<u8>(255 - own[at]);
    }
  }
  return own;
}

}  // namespace

online::WaitingRoom::Ride GondolaRide(const std::string& filesDir) {
  constexpr float kFrames = 60.0f;         // a second (cInSeq::UpdateFrame, once for each of the game's)
  // The lobby is a place to wait in, for much longer than the game's scenes last: the ride is only its background.
  constexpr float kRoll = 0.35f;           // of the game's; its bob is as it is
  constexpr float kLoudness = 0.35f;       // of the game's
  constexpr float kLargest = 100.0f;       // cm or degrees; nothing in the scene moves nearly as much
  constexpr u32 kLongest = 3600;           // frames
  constexpr size_t kMostSounds = 32;
  // A scene's entities (tInSeqEntityHeader: size, channels, type, length), which have their channels after them, each a
  // type and a size, then keys.
  constexpr u32 kCamera = 0, kCameraHeader = 0x2C, kCameraChannels = 10, kEvents = 7, kEventsHeader = 8, kEventsChannels = 5;
  Archives archives(filesDir);
  SceneFile file;
  online::WaitingRoom::Ride ride;
  if (!file.Open(archives, "transport\\gond_inair_moby")) return ride;
  const Bytes d(file.Member("scr", "isb"));
  const auto find = [&](u32 header, u32 channels, u32 type) -> std::optional<size_t> {
    for (size_t at = 0x2C; d.Has(at, header); at += 4) {
      if (d.U16(at) == header && d.U8(at + 2) == channels && d.U8(at + 3) == type) return at;
    }
    return std::nullopt;
  };
  const auto channel = [&](size_t entity, u32 number) {
    size_t at = entity + d.U16(entity);
    for (u32 i = 0; i < number; ++i) at += size_t{4} + d.U16(at + 2);
    return at + 4;
  };
  const std::optional<size_t> camera = find(kCameraHeader, kCameraChannels, kCamera);
  const u32 length = camera ? d.U32(*camera + 4) : 0;
  if (length == 0 || length > kLongest) return ride;

  // The curves of a channel (tInSeqSplineChannelKey: size, first frame, cubic), as they are at every frame.
  const auto curve = [&](u32 number) {
    std::vector<float> out(length, 0.0f);
    const size_t at = channel(*camera, number);
    size_t key = at + 4;
    for (u32 left = d.U16(at); left > 0 && d.Has(key, 20) && d.U16(key) >= 20; --left) {
      const size_t own = key;
      const u32 from = d.U16(own + 2);
      key += d.U16(own);
      const u32 to = left > 1 && d.Has(key, 4) ? std::min<u32>(d.U16(key + 2), length) : length;
      for (u32 f = from; f < to; ++f) {
        const float t = static_cast<float>(f - from);
        const float value = ((d.F32(own + 4) * t + d.F32(own + 8)) * t + d.F32(own + 12)) * t + d.F32(own + 16);
        out[f] = std::isfinite(value) ? value : 0.0f;
      }
    }
    return out;
  };
  const std::vector<float> height = curve(2), roll = curve(6);  // GetSSXCameraManualFrame
  ride.seconds = static_cast<float>(length) / kFrames;
  for (u32 f = 0; f < length; ++f) {
    ride.moments.push_back({std::clamp(height[f] - height.back(), -kLargest, kLargest) * 0.01f,
                            std::clamp(roll[f], -kLargest, kLargest) * std::numbers::pi_v<float> / 180.0f * kRoll});
  }

  // What is heard (tInSeqObjectChannelKey, with how loud after it), of the scene's own bank.
  const std::optional<size_t> events = find(kEventsHeader, kEventsChannels, kEvents);
  if (!events) return ride;
  const std::vector<std::shared_ptr<const audio::Patch>> bank = ReadSoundBank(file.Member("snd", "bnk"));
  const size_t at = channel(*events, 3);
  size_t key = at + 4;
  for (u32 left = d.U16(at); left > 0 && d.Has(key, 28) && d.U16(key) >= 28 && ride.sounds.size() < kMostSounds; --left, key += d.U16(key)) {
    const u32 from = d.U16(key + 4), to = std::min<u32>(d.U16(key + 6), length), sound = d.U32(key + 8);
    if (from >= to || sound >= bank.size() || !bank[sound]) continue;
    ride.sounds.push_back({bank[sound], static_cast<float>(std::min<u32>(d.U8(key + 24), 127)) / 127.0f * kLoudness, static_cast<float>(from) / kFrames, static_cast<float>(to) / kFrames});
  }
  return ride;
}

// Everything they wear, put together. `closeUp` as in BuildRider.
bool ReadModel(const std::string& filesDir, std::string_view name, const OutfitFiles& outfit, bool closeUp, RiderModel& model, std::string* error, const std::function<void(const std::string&, std::vector<games::common::ShapeImage>&)>& change = {}) {
  Archives archives(filesDir);
  std::vector<ModelFile> models;
  std::vector<std::vector<u8>> textures;
  std::vector<std::string> paths;  // of those
  for (const OutfitFiles::Model& model : outfit.models) {
    ModelFile file{.name = model.name, .simpler = model.simpler};
    if (archives.Read(model.file, file.data)) models.push_back(std::move(file));
    else log::Warn("SSX 3: {} has no {}", name, model.file);
  }
  for (const std::string& path : outfit.textures) {
    if (std::vector<u8> bytes; archives.Read(path, bytes)) textures.push_back(std::move(bytes)), paths.push_back(path);
    else log::Warn("SSX 3: {} has no {}", name, path);
  }
  std::vector<std::vector<u8>> shines(2);
  for (size_t i = 0; i < shines.size(); ++i) (void)platform::ReadFile(platform::JoinPath(filesDir, i == 0 ? "DATA/TEXTURES/PARTICLE.SSH" : "DATA/TEXTURES/EFFECTS.SSH"), shines[i]);
  std::string why;
  const auto changed = [&](size_t file, std::vector<games::common::ShapeImage>& shapes) {
    if (change) change(paths[file], shapes);
  };
  if (BuildRider(models, textures, shines, closeUp, model, &why, changed)) return true;
  if (error) *error = std::format("{} can't be put together: {}", name, why);
  return false;
}

bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view wear, online::Character& out, std::string* error, const online::Painting* painting, std::span<const online::ModOutfit> mods) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const games::ssx3::EventCharacter* who = Find(key);
  if (!who) return fail(std::format("SSX 3 has no rider {}", key));
  out.name = who->name;

  std::vector<const online::ModOutfit*> looks;
  for (const std::string& id : online::ModPieces(online::CutModOutfit(wear, online::kModOutfitMark))) {
    if (const online::ModOutfit* const look = online::FindModOutfit(mods, who->artKey, id)) looks.push_back(look);
  }
  const i32 only = TakePainted(wear);
  out.otherBoard = online::CutOtherBoard(wear, {}).guest;
  const UberChoices ubers = TakeUbers(wear);
  std::optional<Clothes> clothes;
  if (!ReadClothes(filesDir, who->id, wear, clothes)) return fail("the riders' outfits can't be read");
  const OutfitFiles outfit = clothes->Files();
  Archives archives(filesDir);
  RiderModel model;
  auto painted = std::make_shared<std::map<std::pair<std::string, size_t>, Image>>();
  std::map<std::string, int> named;
  const auto paint = [&](const std::string& path, std::vector<games::common::ShapeImage>& shapes) {
    const auto file = std::find(outfit.textures.begin(), outfit.textures.end(), path);
    if (file == outfit.textures.end()) return;
    const size_t number = static_cast<size_t>(file - outfit.textures.begin());
    const char* const part = PartName(outfit.kinds[number]);
    if (!part) return;
    const auto worn = [&](i32 piece) { return std::find(outfit.wearers[number].begin(), outfit.wearers[number].end(), piece) != outfit.wearers[number].end(); };
    for (size_t i = 0; i < shapes.size(); ++i) {
      games::common::ShapeImage& s = shapes[i];
      if (s.image.Empty()) continue;
      if (std::exchange(s.storedAlpha, false)) online::WidenAlpha(s.image);
      const std::string key = shapes.size() > 1 ? std::format("{} {}", TextureKey(path), i + 1) : TextureKey(path);
      const bool seeThrough = s.shortName == "alph" || s.shortName.starts_with("ea");
      bool changed = false, shines = false;  // the latter by an alpha of the picture's own
      for (const online::ModOutfit* look : looks) {
        if (look->images) {
          Image with = online::PictureOf(*look, key);  // all of it, as somebody else has it
          if (!with.Empty()) shines |= LayOver(s.image, with, true), changed = true;
        } else if (const Piece* const piece = worn(look->piece) && i == 0 ? clothes->Find(look->piece) : nullptr) {
          const Image with = online::PictureOf(*look, online::kPiecePicture);
          if (!with.Empty()) shines |= online::LayPiece(s.image, with, piece->SharesTexture()), changed = true;
        }
      }
      if (painting && only < 0) {
        const int count = ++named[part];
        std::string to = path;
        std::replace(to.begin(), to.end(), '|', '/');
        const online::OutfitTexture& t = painting->textures.emplace_back(online::OutfitTexture{std::format("{}/{:04}.png", to, i), count > 1 ? std::format("{} {}", part, count) : part, seeThrough || shines ? s.image : WithoutShine(s.image), false, key});
        if (const auto found = painting->paint.find(t.path); found != painting->paint.end() && !found->second.Empty()) PaintOver(s.image, found->second), changed = true;
      } else if (const Piece* const piece = painting && i == 0 && worn(only) ? clothes->Find(only) : nullptr) {
        online::OutfitTexture& t = painting->textures.emplace_back(online::OutfitTexture{std::format("{}.png", only), piece->name, seeThrough ? s.image : WithoutShine(s.image), false, online::kPiecePicture});
        if (piece->SharesTexture()) {
          const std::vector<u8> places = PlacesOf(archives, *clothes, only, s.image.width, s.image.height);
          for (size_t p = 0; p < places.size(); ++p) t.picture.rgba[p * 4 + 3] = places[p];
          t.part = !places.empty();
        }
        if (const auto found = painting->paint.find(t.path); found != painting->paint.end() && !found->second.Empty()) {
          Image with = found->second;
          if (t.part) online::CutPart(with, t.picture);
          online::LayPiece(s.image, with, piece->SharesTexture());
          changed = true;
        }
      }
      if (!changed) continue;
      painted->emplace(std::pair(path, i), s.image);
    }
  };
  if (!ReadModel(filesDir, who->name, outfit, false, model, error, painting || !looks.empty() ? std::function(paint) : nullptr)) return false;

  out.figure = std::move(model.figure);
  out.simpler = std::move(model.simpler);
  Build build = BuildOf(filesDir, who->id);
  build.ubers = ubers, build.wear = wear;
  if (!painted->empty()) build.painted = std::move(painted);
  // visualfx/attachedemitterfx.h: 20 kinds, two at once from 50 on, on 26 places (cAttachedEmitterFX::findBones).
  constexpr i32 kKinds = 20, kPairsFrom = 50, kPlaces = 26;
  for (const OutfitFiles::Effect& e : outfit.effects) {
    const bool kind = e.kind >= kPairsFrom ? e.kind - kPairsFrom + 1 < kKinds : e.kind >= 0 && e.kind < kKinds;
    const auto place = [](i32 p) { return p >= -1 && p < kPlaces; };
    if (kind && place(e.places[0]) && place(e.places[1])) build.effects.push_back({e.kind, {e.places[0], e.places[1]}, e.piece});
    else log::Warn("SSX 3: {} wears an effect the game hasn't ({}, {} {})", who->name, e.kind, e.places[0], e.places[1]);
  }
  out.anatomy = AnatomyOf(model.skeleton, build);
  // Gutless is bare bones, and Churchill's legs are a machine: there is nothing to sew cloth to.
  using enum online::BodyPart;
  if (std::string_view(who->artKey) == "gutless") {
    for (const online::BodyPart at : {Neck, Hips, LeftHand, RightHand, LeftFoot, RightFoot}) out.notes.push_back({.at = at, .sewn = false, .closed = false});
  } else if (std::string_view(who->artKey) == "jp") {
    out.notes.push_back({.at = Hips, .loose = true});
  } else if (std::string_view(who->artKey) == "bunnysan") {
    out.notes.push_back({.at = Hips, .sewn = false, .cut = online::PieceNote::Cut{.front = -0.17f, .back = 0.05f}});  // under his belly, and under his belt at the back
  } else if (std::string_view(who->artKey) == "cudmore") {
    out.notes.push_back({.at = Hips, .cut = online::PieceNote::Cut{.front = 0.04f, .back = 0.04f}});  // her hide is one piece from neck to hoof
  } else if (std::string_view(who->artKey) == "churchill") {
    out.notes.push_back({.at = Hips, .sewn = false});
  }
  out.moves = MovesFor(filesDir, std::move(model.skeleton), build, error);
  return out.moves && online::ValidFigure(out.figure, error);
}

std::shared_ptr<const RiderMoves> MovesFor(const std::string& filesDir, Skeleton skeleton, const Build& build, std::string* error) {
  const auto fail = [&](const char* why) {
    if (error) *error = why;
    return nullptr;
  };
  std::vector<u8> motion, program;
  if (!Archives(filesDir).Read("data/char/anm.big|data/char/basic.afl", motion)) return fail("the riders' animations can't be read");
  (void)platform::ReadFile(platform::JoinPath(filesDir, kProgram), program);
  auto moves = std::make_shared<RiderMoves>(std::move(motion), program, std::move(skeleton), build);
  if (moves->Clips() == 0) return fail("the riders' animations are damaged");
  return moves;
}

bool ReadBones(const std::string& filesDir, std::string_view key, std::string_view wear, RidersBones& out, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const games::ssx3::EventCharacter* who = Find(key);
  if (!who) return fail(std::format("SSX 3 has no rider {}", key));
  (void)online::CutModOutfit(wear, online::kModOutfitMark);
  (void)TakePainted(wear);
  (void)online::CutOtherBoard(wear, {});
  const UberChoices ubers = TakeUbers(wear);
  std::optional<Clothes> clothes;
  if (!ReadClothes(filesDir, who->id, wear, clothes)) return fail("the riders' outfits can't be read");
  Archives archives(filesDir);
  std::vector<ModelFile> models;
  for (const OutfitFiles::Model& model : clothes->Files().models) {
    ModelFile file{.name = model.name};
    if (archives.Read(model.file, file.data)) models.push_back(std::move(file));
  }
  RiderModel model;
  if (!BuildRider(models, {}, {}, false, model, error)) return false;
  out.skeleton = std::move(model.skeleton);
  std::erase_if(out.skeleton.parts, [](const SkeletonPart& p) { return p.id != kBodyPart && p.id != kBoardPart; });
  for (SkeletonPart& p : out.skeleton.parts) p.shapes.clear();
  out.build = BuildOf(filesDir, who->id);
  out.build.ubers = ubers;
  return MendSkeleton(out.skeleton, error);
}

ClothesPictures ReadClothesPictures(const std::string& filesDir, std::string_view key, std::span<const online::ModOutfit> mods) {
  ClothesPictures out;
  const games::ssx3::EventCharacter* who = Find(key);
  if (!who) return out;
  // cBEBoltInterface::getIconFile
  constexpr const char* kIcons[] = {"moby", "kaori", "arielle", "mac", "zoe", "grommet", "elise", "rocco", "psymon", "deiter"};
  constexpr const char* kArchives[] = {"moby", "kaori", "alleg", "mac", "zoe", "griff", "elise", "nate", "psymo", "viggo"};
  const size_t i = static_cast<size_t>(who->id);
  std::vector<u8> bytes;
  std::vector<games::common::ShapeImage> shapes;
  if (i < std::size(kIcons) && Archives(filesDir).Read(std::format("data/char/{}txp.big|{}_icons.ssh", kArchives[i], kIcons[i]), bytes) && games::common::ReadShapeFile(bytes, shapes)) {
    for (games::common::ShapeImage& s : shapes) {
      if (s.image.Empty()) continue;
      for (size_t a = 3; s.storedAlpha && a < s.image.rgba.size(); a += 4) s.image.rgba[a] = static_cast<u8>(std::min(255, s.image.rgba[a] * 2));
      out.pictures.push_back(std::move(s.image));
      out.names.push_back(std::move(s.shortName));
    }
  } else {
    log::Warn("SSX 3: the pictures of {}'s clothes can't be read", who->name);
  }
  for (const online::ModOutfit& m : mods) {
    if (m.icon.empty() || m.character != who->artKey) continue;
    constexpr u32 kEnough = 512;  // of a side, for the lists they are shown in
    Image icon = online::ReadPicture(m.icon);
    while (std::max(icon.width, icon.height) > kEnough && std::min(icon.width, icon.height) > 1) HalveImage(icon);
    if (!icon.Empty()) out.pictures.push_back(std::move(icon)), out.names.push_back(kModIcon + m.id);
  }
  return out;
}

std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error, std::span<const online::ModOutfit> mods, std::vector<online::BoardGame> boardGames) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return nullptr;
  };
  const games::ssx3::EventCharacter* who = Find(key);
  std::optional<Clothes> clothes;
  if (!who) return fail(std::format("SSX 3 has no rider {}", key));
  const std::vector<std::string> worn = online::ModPieces(online::CutModOutfit(outfit, online::kModOutfitMark));
  const online::OtherBoard board = online::CutOtherBoard(outfit, {});
  const UberChoices ubers = TakeUbers(outfit);
  if (!ReadClothes(filesDir, who->id, outfit, clothes)) return fail("The riders' outfits can't be read.");
  if (!clothes->HasChoice()) return fail(std::format("{} has no other clothes to wear.", who->name));
  ClothesPictures icons = ReadClothesPictures(filesDir, key, mods);
  std::vector<online::ModOutfit> theirs;
  std::copy_if(mods.begin(), mods.end(), std::back_inserter(theirs), [&](const online::ModOutfit& o) { return o.character == who->artKey; });
  return MakeWardrobe(std::move(*clothes), who->id, ubers, filesDir, std::move(icons.pictures), icons.names, board, online::MoreBoards({}, {}, {}, {}, {}, std::move(boardGames)), std::move(theirs), worn);
}

std::unique_ptr<online::Wardrobe> OpenClothes(const std::string& filesDir, std::string_view key, std::string_view wear, std::string* error) {
  const games::ssx3::EventCharacter* who = Find(key);
  std::optional<Clothes> clothes;
  const i32 painted = TakePainted(wear);
  if (!who || !ReadClothes(filesDir, who->id, wear, clothes) || !clothes->HasChoice()) {
    if (error) *error = "There are no other clothes to wear.";
    return nullptr;
  }
  ClothesPictures icons = ReadClothesPictures(filesDir, key);
  return MakeClothesList(std::move(*clothes), painted, filesDir, std::move(icons.pictures), icons.names);
}

// Every rider has the same models of the boards, which lie as for a regular rider, but for the surfboard: the goofy ones have
// theirs the other way round (BoardFlexH and BindingsH, the others M).
bool LiesGoofy(const OutfitFiles& outfit) {
  return std::any_of(outfit.models.begin(), outfit.models.end(), [](const OutfitFiles::Model& m) { return m.file.ends_with("board_bindingsh.mpf"); });
}

constexpr int kHiddenBoard = 1;  // the only one of a hidden character, which isn't a piece of its own

std::vector<online::RidersBoards> EveryonesBoards(const std::string& filesDir) {
  std::vector<online::RidersBoards> all;
  for (const games::ssx3::EventCharacter& who : games::ssx3::EventCharacters()) {
    std::optional<Clothes> clothes;
    if (!ReadClothes(filesDir, who.id, {}, clothes)) return all;
    const bool hidden = !clothes->HasChoice();
    if (std::string_view(who.artKey) == "legend") continue;  // on his bare feet
    online::RidersBoards& to = all.emplace_back(online::RidersBoards{.name = who.name, .boards = {}});
    if (hidden) to.boards.push_back({std::format("{}/{}", who.artKey, kHiddenBoard), "Board", ""});  // with everything that they have on
    for (const Piece& p : clothes->Pieces()) {
      if (p.IsBoard() && p.CanBeChosen()) to.boards.push_back({std::format("{}/{}", who.artKey, p.id), p.name, ""});
    }
  }
  return all;
}

bool LoadRiderBoard(const std::string& filesDir, std::string_view key, int piece, online::Figure& out, std::string* error) {
  const games::ssx3::EventCharacter* who = Find(key);
  std::optional<Clothes> clothes;
  const bool read = who && ReadClothes(filesDir, who->id, {}, clothes), hidden = read && !clothes->HasChoice() && piece == kHiddenBoard;
  const Piece* board = read && !hidden ? clothes->Find(piece) : nullptr;
  if (!hidden && (!board || !board->IsBoard() || !board->CanBeChosen() || (!board->worn && !clothes->Wear(piece, true)))) {
    if (error) *error = "there is no such board";
    return false;
  }
  RiderModel model;
  if (!ReadModel(filesDir, who->name, clothes->Files(), false, model, error) || !online::ValidFigure(model.figure, error)) return false;
  out = online::BoardOf(model.figure);
  if (LiesGoofy(clothes->Files())) online::TurnBoard(out);
  if (!out.vertices.empty()) return true;
  if (error) *error = "it can't be seen";
  return false;
}

bool LoadBoard(const std::string& filesDir, const BoardModel& type, const online::Painting& painting, online::Figure& out, std::string* error) {
  const std::string_view named = type.picture;
  for (const games::ssx3::EventCharacter& who : games::ssx3::EventCharacters()) {
    std::optional<Clothes> clothes;
    if (!ReadClothes(filesDir, who.id, {}, clothes)) break;
    if (type.rider ? type.rider != std::string_view(who.artKey) : !clothes->HasChoice()) continue;
    const auto& pieces = clothes->Pieces();
    const auto piece = std::find_if(pieces.begin(), pieces.end(), [&](const Piece& p) { return p.IsBoard() && p.CanBeChosen() && p.texture.find(named) != std::string::npos; });
    if (!type.rider && (piece == pieces.end() || (!piece->worn && !clothes->Wear(piece->id, true)))) continue;
    const auto paint = [&](const std::string& path, std::vector<games::common::ShapeImage>& shapes) {
      if (path.find(named) == std::string::npos || shapes.empty() || shapes[0].image.Empty() || !painting.textures.empty()) return;
      games::common::ShapeImage& board = shapes[0];
      if (std::exchange(board.storedAlpha, false)) online::WidenAlpha(board.image);
      const online::OutfitTexture& t = painting.textures.emplace_back(online::OutfitTexture{std::format("board/{}/0000.png", type.code), "Board", WithoutShine(board.image)});
      const auto found = painting.paint.find(t.path);
      if (found != painting.paint.end() && !found->second.Empty()) PaintOver(board.image, found->second);
    };
    RiderModel model;
    if (!ReadModel(filesDir, who.name, clothes->Files(), false, model, error, paint)) return false;
    out = online::BoardOf(model.figure);
    if (LiesGoofy(clothes->Files())) online::TurnBoard(out);
    if (!out.vertices.empty() && !painting.textures.empty()) return online::ValidFigure(out, error);
    painting.textures.clear();
  }
  if (error) *error = "there is no such board";
  return false;
}

std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& rider, const online::LightAround& light, std::string* error) {
  const RiderMoves* moves = MovesOf(rider);
  std::vector<u8> motion, program;
  Archives archives(filesDir);
  const int who = moves ? std::max(moves->Who().who, 0) : 0;
  constexpr int kOwnScenes = 10;  // the hidden characters, of all sizes, are as large as whose scene they have (GondolaScenes)
  if (!moves || !archives.Read("data/char/anm.big|data/char/fe.afl", motion)) {
    if (error) *error = "the menus' animations can't be read";
    return nullptr;
  }
  (void)platform::ReadFile(platform::JoinPath(filesDir, kProgram), program);
  // cFERider: the close-up head and hands. Without them they stand as they ride.
  std::shared_ptr<const online::Figure> finer;
  std::unique_ptr<const RiderMoves> closeUp;
  std::optional<Clothes> clothes;
  const bool dressed = ReadClothes(filesDir, moves->Who().who, moves->Who().wear, clothes);
  std::vector<i32> boardLists;
  if (dressed) boardLists = clothes->ListsIn(kBoards);
  const auto paint = [painted = moves->Who().painted](const std::string& path, std::vector<games::common::ShapeImage>& shapes) {
    for (size_t i = 0; painted && i < shapes.size(); ++i) {
      if (const auto of = painted->find({path, i}); of != painted->end()) shapes[i].image = of->second, shapes[i].storedAlpha = false;
    }
  };
  if (RiderModel model; dressed && ReadModel(filesDir, rider.name, clothes->Files(), true, model, nullptr, paint) && online::ValidFigure(model.figure, nullptr)) {
    finer = std::make_shared<online::Figure>(std::move(model.figure));
    closeUp = std::make_unique<RiderMoves>(std::vector<u8>{}, program, std::move(model.skeleton), moves->Who());
    moves = closeUp.get();
  }
  return MakeStanding(*moves, std::move(motion), GondolaScenes(archives, who), BuildOf(filesDir, who % kOwnScenes).size, program, light, moves->Who().effects.empty() ? std::vector<Image>{} : ThrownPictures(filesDir), std::move(finer), std::move(boardLists));
}

std::vector<Image> ThrownPictures(const std::string& filesDir) {
  constexpr std::pair<size_t, const char*> kThrown[] = {{5, "spry"}, {6, "impt"}, {14, "tmb1"}, {15, "tmb2"}, {16, "tmb3"}, {17, "tmb4"}, {18, "tmb5"},
                                                        {19, "tmb6"}, {20, "tmb7"}, {21, "tmb8"}, {22, "sprk"}, {23, "exlm"}, {24, "ospk"}, {25, "brth"},
                                                        {38, "bsha"}, {41, "rdha"}, {55, "btrl"}, {56, "wake"}, {57, "yrbn"}, {58, "orbn"}, {59, "rrbn"},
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
