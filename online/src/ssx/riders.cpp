#include "riders.h"

#include "animation/animbank.h"
#include "rider_archive.h"
#include "standing.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/ps2_skin.h"
#include "ssx/games/ssx/events.h"
#include "ssx/online/bytes.h"
#include "ssx/platform/file.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <iterator>
#include <utility>

namespace ssx::online::ssx1 {
namespace {

// What some of them have besides a body, a head and gloves (kBodyMeshes, kHeadMeshes: animation/riderload.cpp).
struct Extras {
  std::string_view hair, onBody;  // with the distance behind it
};
Extras ExtrasOf(std::string_view key) {
  if (key == "kaori") return {"KaoriHair", "KaoriPack"};
  if (key == "zoe") return {"ZoeHair", "ZoeSweater"};
  if (key == "elise") return {"Elise2nd", {}};
  return {};
}

}  // namespace

std::optional<Outfit> Outfit::Read(std::string_view text) {
  Outfit out;
  if (text.empty()) return out;
  const char* const end = text.data() + text.size();
  const auto [dash, bad] = std::from_chars(text.data(), end, out.suit);
  if (bad != std::errc() || dash == end || *dash != '-') return std::nullopt;
  const auto [last, worse] = std::from_chars(dash + 1, end, out.board);
  if (worse != std::errc() || last != end || out.suit < 1 || out.suit > kSuits || out.board < 1 || out.board > kBoards) return std::nullopt;
  --out.suit, --out.board;
  return out;
}

std::string Outfit::Text() const { return *this == Outfit{} ? std::string() : std::format("{}-{}", suit + 1, board + 1); }

std::optional<RiderFacts> FactsOf(const std::string& filesDir, std::string_view key) {
  const auto& all = games::ssx::EventCharacters();
  const auto who = std::find_if(all.begin(), all.end(), [&](const auto& c) { return !key.empty() && key == c.artKey; });
  if (who == all.end()) return std::nullopt;
  RiderFacts facts;
  facts.id = static_cast<int>(who - all.begin()), facts.key = who->artKey, facts.name = who->name;
  for (size_t i = 0; i < facts.suits.size(); ++i) facts.suits[i] = std::format("Outfit {}", i + 1);
  for (size_t i = 0; i < facts.boards.size(); ++i) facts.boards[i].name = std::format("Board {}", i + 1);

  // gRiderRecords, gBoardInfo and kOutfits, where the American version has them.
  constexpr u32 kRecords = 0x27C380, kRecord = 0x3C, kBoardInfo = 0x27C920, kBoard = 20, kOutfits = 0x27DDC0, kOutfit = 8;
  std::vector<u8> program;
  (void)platform::ReadFile(platform::JoinPath(filesDir, "SLUS_200.95"), program);
  const online::Bytes d(program);
  const auto text = [&](size_t pointer, std::string& to) {
    std::string read;
    for (constexpr size_t kLongest = 40; read.size() < kLongest;) {
      const size_t at = games::common::OffsetInProgram(program, d.U32(pointer) + static_cast<u32>(read.size()), 1);
      const u8 c = at != 0 ? d.U8(at) : u8{0};
      if (c < ' ' || c > '~') break;
      read.push_back(static_cast<char>(c));
    }
    while (!read.empty() && read.back() == ' ') read.pop_back();
    if (!read.empty()) to = std::move(read);
  };
  const u32 id = static_cast<u32>(facts.id);
  const size_t record = games::common::OffsetInProgram(program, kRecords + id * kRecord, kRecord);
  if (record == 0 || d.U32(record) != id) {
    log::Warn("SSX (2000): the program doesn't say how large {} is", facts.name);
    return facts;
  }
  const float size = d.F32(record + 0x20);
  if (size >= 0.3f && size <= 3.0f) facts.size = size;
  facts.goofy = d.U32(record + 0x24) != 0;
  constexpr float kShownShare = 0.3f;  // as the rider's screen has them
  for (size_t i = 0; i < facts.stats.size(); ++i) facts.stats[i] = static_cast<int>(static_cast<float>(d.U8(record + 0x18 + i)) * kShownShare + 0.5f);
  for (u32 i = 0; i < facts.boards.size(); ++i) {
    const size_t at = games::common::OffsetInProgram(program, kBoardInfo + (id * kBoards + i) * kBoard, kBoard);
    if (at == 0) break;
    text(at, facts.boards[i].name);
    facts.boards[i].kind = static_cast<BoardKind>(std::min<u32>(d.U32(at + 8), kBoardAlpine));
    for (size_t k = 0; k < facts.boards[i].more.size(); ++k) facts.boards[i].more[k] = d.U8(at + 0x10 + k);
  }
  for (u32 i = 0; i < facts.suits.size(); ++i) {
    if (const size_t at = games::common::OffsetInProgram(program, kOutfits + (id * kSuits + i) * kOutfit, kOutfit); at != 0) text(at, facts.suits[i]);
  }
  return facts;
}

bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view wear, online::Character& out, std::string* error) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const std::optional<RiderFacts> facts = FactsOf(filesDir, key);
  if (!facts) return fail(std::format("SSX (2000) has no rider {}", key));
  const std::optional<Outfit> worn = Outfit::Read(wear);
  if (!worn) log::Warn("SSX (2000): this can't be worn: {}", wear);
  const Outfit outfit = worn.value_or(Outfit{});
  out.name = facts->name;
  out.anatomy.size = facts->size;
  out.anatomy.goofy = facts->goofy;

  // The first are those of the menus, bare-headed; the others race, in their hats and helmets (setForFrontEnd, setForRace).
  Archive near, far, pictures;
  if (!near.Open(filesDir, "MDLPS2HI.BIG") || !far.Open(filesDir, "MDLPS2.BIG") || !pictures.Open(filesDir, "TEXPS2.BIG")) return fail("the riders' files can't be read");
  std::vector<u8> bodyNear, headNear, bodyFar, headFar, board;
  if (!near.Read("models", facts->key + "_body_hi.mpf", bodyNear) || !near.Read("models", facts->key + "_head_hi.mpf", headNear)) return fail(std::format("the model of {} is missing", facts->name));
  if (!near.Read("models", "board.mpf", board) && !far.Read("models", "board.mpf", board)) return fail("the model of the boards is missing");
  if (!far.Read("models", facts->key + "_body_lo.mpf", bodyFar) || !far.Read("models", facts->key + "_head_lo.mpf", headFar)) log::Warn("SSX (2000): {} has only one model", facts->name);

  constexpr const char* kFar[] = {"5000", "2500", "1200", "750"};
  constexpr const char* kKinds[] = {"Bx", "Fr", "Al"};
  const BoardKind kind = facts->boards[static_cast<size_t>(outfit.board)].kind;
  const Extras extras = ExtrasOf(facts->key);
  std::vector<PartModels> models;
  const auto add = [&](std::span<const u8> close, std::span<const u8> away, std::string_view name) {
    PartModels& m = models.emplace_back();
    for (size_t i = 0; i < std::size(kFar); ++i) {
      m.files[i] = i == 0 ? close : away;
      if (!m.files[i].empty()) m.names[i] = std::string(name) + kFar[i];
    }
  };
  add(bodyNear, bodyFar, "BodyBasic");
  models.push_back({});
  models.back().files.fill(board), models.back().names.fill(std::string(kKinds[kind]) + (facts->goofy ? "Goofy" : ""));
  if (!extras.hair.empty()) add(headNear, headFar, extras.hair);
  if (!extras.onBody.empty()) add(bodyNear, bodyFar, extras.onBody);
  add(headNear, headFar, "HeadBasic");
  models.back().placed = true;
  add(bodyNear, bodyFar, "GloveBasic");

  std::vector<games::common::ShapeImage> textures;
  const auto picture = [&](const std::string& file, bool needed) {
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> read;
    if (!pictures.Read("textures", file, bytes) || !games::common::ReadShapeFile(bytes, read)) {
      if (needed) log::Warn("SSX (2000): {} has no {}", facts->name, file);
      return;
    }
    std::move(read.begin(), read.end(), std::back_inserter(textures));
  };
  picture(std::format("{}{}_suit.ssh", facts->key, outfit.suit + 1), true), picture(std::format("{}{}_boot.ssh", facts->key, outfit.suit + 1), true);
  picture(std::format("{}{}_bord.ssh", facts->key, outfit.board + 1), true);
  for (const char* part : {"face", "hair", "head", "helm"}) picture(std::format("{}_{}.ssh", facts->key, part), false);

  auto parts = std::make_shared<RiderParts>();
  parts->rider = facts->id, parts->rides = outfit.board, parts->kind = kind, parts->goofy = facts->goofy, parts->size = facts->size;
  if (std::string why; !BuildRider(models, textures, out, *parts, &why)) return fail(std::format("{} can't be put together: {}", facts->name, why));
  if (!out.simpler.empty()) {
    parts->finer = std::make_shared<const online::Figure>(std::exchange(out.figure, std::move(out.simpler.front())));
    out.simpler.erase(out.simpler.begin());
  }
  out.moves = std::move(parts);
  return true;
}

std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& character, std::string* error) {
  const int bank = MenuBank(character);
  Archive animations;
  std::vector<u8> clips;
  if (bank < 0) {
    if (error) *error = "they aren't one of SSX (2000)'s riders";
    return nullptr;
  }
  const std::string_view path = game::kAnimationFiles[bank];
  if (!animations.Open(filesDir, "ANM.BIG") || !animations.Read("animations", std::string(path.substr(path.rfind('/') + 1)), clips)) {
    if (error) *error = "the menus' animations can't be read";
    return nullptr;
  }
  return MakeStanding(character, std::move(clips), error);
}

namespace {

// The game's two lists, of a rider's outfits and of their boards (the character's screen, fe). All of them can be had from the
// start, as in the other games here.
class RiderWardrobe final : public online::Wardrobe {
public:
  RiderWardrobe(RiderFacts facts, ssx1::Outfit worn) : facts_(std::move(facts)), worn_(worn) {}

  std::vector<Entry> List(i32 id) const override {
    std::vector<Entry> list;
    if (id == kTop) {
      list.push_back({.id = kSuitList, .name = "Outfits", .opens = true});
      list.push_back({.id = kBoardList, .name = "Boards", .opens = true});
    }
    for (int i = 0; id == kSuitList && i < kSuits; ++i) list.push_back({.id = kSuitList + 1 + i, .name = facts_.suits[static_cast<size_t>(i)], .worn = worn_.suit == i});
    for (int i = 0; id == kBoardList && i < kBoards; ++i) list.push_back({.id = kBoardList + 1 + i, .name = facts_.boards[static_cast<size_t>(i)].name, .worn = worn_.board == i});
    return list;
  }
  bool Press(i32 id) override {
    if (id > kSuitList && id <= kSuitList + kSuits && worn_.suit != id - kSuitList - 1) worn_.suit = id - kSuitList - 1;
    else if (id > kBoardList && id <= kBoardList + kBoards && worn_.board != id - kBoardList - 1) worn_.board = id - kBoardList - 1;
    else return false;  // there is always one on
    return true;
  }
  const std::vector<Image>& Pictures() const override { return none_; }
  std::string Outfit() const override { return worn_.Text(); }

private:
  RiderFacts facts_;
  ssx1::Outfit worn_;
  std::vector<Image> none_;
};

}  // namespace

std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error) {
  std::optional<RiderFacts> facts = FactsOf(filesDir, key);
  if (!facts) {
    if (error) *error = std::format("SSX (2000) has no rider {}", key);
    return nullptr;
  }
  return std::make_unique<RiderWardrobe>(std::move(*facts), Outfit::Read(outfit).value_or(Outfit{}));
}

}  // namespace ssx::online::ssx1
