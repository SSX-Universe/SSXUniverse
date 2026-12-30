#include "riders.h"

#include "animation/animbank.h"
#include "rider_archive.h"
#include "standing.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/ps2_skin.h"
#include "ssx/games/ssx/events.h"
#include "ssx/online/bytes.h"
#include "ssx/platform/file.h"

#include "ride/rider_stats.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <iterator>
#include <numeric>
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

// What those are made of whom nobody can be in the game (kBodyModelFiles, kHeadModelFiles, kRiderTextureFiles: animation/riderload.cpp),
// from gRiderRecords' kOwnRiders on. Their suit, boots, hat and board are called as they are.
struct Shared {
  std::string_view body, head, face;
};
constexpr Shared kShared[] = {
    {"m_small", "m_mot", "m_mot1"},           {"m_small", "m_knk", "m_knk"},           {"m_small", "m_knk", "m_knk"},         {"m_med", "m_ballcap", "m_ballcap"},
    {"m_med", "m_ballcap", "m_ballcap"},      {"m_med", "m_mot", "m_mot1"},            {"m_med", "m_ballcap", "m_ballcap"},   {"m_large", "m_large_toque", "m_toque"},
    {"m_large", "m_large_mot", "m_mot1"},     {"m_large", "m_large_toque", "m_toque"}, {"f_small", "f_toque", "f_toque"},     {"f_small", "f_mot", "f_mot"},
    {"f_med", "f_toque", "f_toque"},          {"f_med", "f_knk", "f_knk"},             {"f_med", "f_ballcap", "f_ballcap"},   {"f_large", "f_toque", "f_toque"}};

const Shared* SharedOf(int id) {
  const size_t at = static_cast<size_t>(id - games::ssx::kOwnRiders);
  return id >= games::ssx::kOwnRiders && at < std::size(kShared) ? &kShared[at] : nullptr;
}

}  // namespace

std::optional<Outfit> Outfit::Read(std::string_view text) {
  Outfit out;
  if (text.empty()) return out;
  out.mod = online::CutModOutfit(text);
  out.other = online::CutOtherBoard(text, kBoardTypes);
  const auto& all = games::ssx::EventCharacters();
  if (!out.other.rider.empty() && !std::any_of(all.begin(), all.end(), [&](const auto& c) { return out.other.rider == c.artKey && out.other.number < (c.id < games::ssx::kOwnRiders ? kBoards : 1); })) out.other = {};
  const char* const end = text.data() + text.size();
  const auto [dash, bad] = std::from_chars(text.data(), end, out.suit);
  if (bad != std::errc() || dash == end || *dash != '-') return std::nullopt;
  const auto [last, worse] = std::from_chars(dash + 1, end, out.board);
  if (worse != std::errc() || last != end || out.suit < 1 || out.suit > kSuits || out.board < 1 || out.board > kBoards) return std::nullopt;
  --out.suit, --out.board;
  return out;
}

std::string Outfit::Text() const { return *this == Outfit{} ? std::string() : std::format("{}-{}{}{}{}", suit + 1, board + 1, online::OtherBoardText(other, kBoardTypes), mod.empty() ? "" : "+", mod); }

std::optional<RiderFacts> FactsOf(const std::string& filesDir, std::string_view key) {
  const auto& all = games::ssx::EventCharacters();
  const auto who = std::find_if(all.begin(), all.end(), [&](const auto& c) { return !key.empty() && key == c.artKey; });
  if (who == all.end()) return std::nullopt;
  RiderFacts facts;
  facts.id = static_cast<int>(who - all.begin()), facts.key = who->artKey, facts.name = who->name;
  const Shared* const shared = SharedOf(facts.id);
  if (shared) facts.body = std::string(shared->body) + "_body", facts.head = shared->head;
  facts.suits.resize(shared ? 1 : kSuits), facts.boards.resize(shared ? 1 : kBoards);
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
  facts.blood = static_cast<int>(std::min<u32>(d.U32(record + 0x34), 7));
  std::array<u8, ride::kRiderAbilities> abilities{};
  std::array<u8, kStats> averages{};
  for (size_t i = 0; i < abilities.size(); ++i) abilities[i] = d.U8(record + 8 + i);
  ride::averageRiderStats(averages.data(), abilities.data());
  for (size_t i = 0; i < facts.begins.size(); ++i) facts.begins[i] = static_cast<int>(static_cast<float>(averages[i]) * kShownShare + 0.5f);
  if (shared) {  // the tables of outfits and boards are the others'
    constexpr const char* kKinds[] = {"BX", "Freestyle", "Alpine"};
    facts.boards[0].kind = static_cast<BoardKind>(std::min<u32>(d.U32(record + 0x28), kBoardAlpine));
    facts.boards[0].name = std::format("Board ({})", kKinds[facts.boards[0].kind]);
    return facts;
  }
  for (u32 i = 0; i < facts.boards.size(); ++i) {
    const size_t at = games::common::OffsetInProgram(program, kBoardInfo + (id * kBoards + i) * kBoard, kBoard);
    if (at == 0) break;
    text(at, facts.boards[i].name);
    facts.boards[i].kind = static_cast<BoardKind>(std::min<u32>(d.U32(at + 8), kBoardAlpine));
    for (size_t k = 0; k < facts.boards[i].more.size(); ++k) facts.boards[i].more[k] = d.U8(at + 0x10 + k);
  }
  // Online every board is as good as the rider's best of its kind (bestOfKind in ride/main/riderstats.cpp).
  const auto worth = [](const RiderFacts::Board& b) { return std::accumulate(b.more.begin(), b.more.end(), 0); };
  for (RiderFacts::Board& board : facts.boards) {
    for (const RiderFacts::Board& other : facts.boards) {
      if (other.kind == board.kind && worth(other) > worth(board)) board.more = other.more;
    }
  }
  for (u32 i = 0; i < facts.suits.size(); ++i) {
    if (const size_t at = games::common::OffsetInProgram(program, kOutfits + (id * kSuits + i) * kOutfit, kOutfit); at != 0) text(at, facts.suits[i]);
  }
  return facts;
}

RiderPreview PreviewOf(const std::string& filesDir, int rider) {
  RiderPreview preview;
  // By where they are on the screen on which they are chosen (gCharSelCursor), from gRiderRecords' order; where the American version has them.
  constexpr int kPlaces[games::ssx::kOwnRiders] = {7, 3, 4, 0, 1, 6, 5, 2};
  constexpr u32 kCameras = 0x283D60, kCamera = 20, kPreviews = 0x283E00, kPreview = 12;
  const int like = StandsLike(rider);
  if (like < 0) return preview;
  const u32 place = static_cast<u32>(kPlaces[like]);
  std::vector<u8> program;
  (void)platform::ReadFile(platform::JoinPath(filesDir, "SLUS_200.95"), program);
  const online::Bytes d(program);
  const size_t camera = games::common::OffsetInProgram(program, kCameras + place * kCamera, kCamera), beside = games::common::OffsetInProgram(program, kPreviews + place * kPreview, kPreview);
  if (camera == 0 || beside == 0) return preview;
  const RiderPreview read{d.F32(camera + 12), d.F32(camera + 16), d.F32(beside), d.F32(beside + 4), d.F32(beside + 8)};
  const auto near = [](float v, float to, float by) { return std::abs(v - to) <= by; };  // false for no number
  if (near(read.yaw, 0.28f, 0.2f) && near(read.pitch, 0.06f, 0.2f) && near(read.boardX, 0.0f, 50.0f) && near(read.boardZ, 80.0f, 60.0f) && near(read.arrows, 110.0f, 90.0f)) preview = read;
  return preview;
}

online::RiderBoards BoardsOf(const RiderFacts& facts) {
  online::RiderBoards out{.key = facts.key, .name = facts.name, .boards = {}};
  for (const RiderFacts::Board& b : facts.boards) out.boards.push_back({.name = b.name, .type = b.kind, .worth = std::accumulate(b.more.begin(), b.more.end(), 0)});
  return out;
}

std::vector<online::RiderBoards> EveryonesBoards(const std::string& filesDir) {
  std::vector<online::RiderBoards> all;
  for (const auto& rider : games::ssx::EventCharacters()) {
    const std::optional<RiderFacts> facts = FactsOf(filesDir, rider.artKey);
    if (facts) all.push_back(BoardsOf(*facts));
  }
  return all;
}

bool LoadRider(const std::string& filesDir, std::string_view key, std::string_view wear, online::Character& out, std::string* error, const online::Painting* painting, std::span<const online::ModOutfit> mods,
               std::span<const online::ModBoard> boardMods) {
  const auto fail = [&](std::string why) {
    if (error) *error = std::move(why);
    return false;
  };
  const std::optional<RiderFacts> facts = FactsOf(filesDir, key);
  if (!facts) return fail(std::format("SSX (2000) has no rider {}", key));
  const std::optional<Outfit> worn = Outfit::Read(wear);
  if (!worn) log::Warn("SSX (2000): this can't be worn: {}", wear);
  Outfit outfit = worn.value_or(Outfit{});
  if (static_cast<size_t>(outfit.suit) >= facts->suits.size()) outfit.suit = 0;
  if (static_cast<size_t>(outfit.board) >= facts->boards.size()) outfit.board = 0;
  const Shared* const shared = SharedOf(facts->id);
  const online::RiddenBoard rides = online::FindBoard(BoardsOf(*facts), outfit.board, outfit.other, outfit.other.None() ? std::vector<online::RiderBoards>{} : EveryonesBoards(filesDir), boardMods);
  out.name = facts->name;
  out.anatomy.size = facts->size;
  out.anatomy.goofy = facts->goofy;
  out.otherBoard = outfit.other.guest;
  out.boardType = kBoardTypes[static_cast<size_t>(rides.type)].first;

  // The first are those of the menus, bare-headed; the others race, in their hats and helmets (setForFrontEnd, setForRace).
  Archive near, far, pictures;
  if (!near.Open(filesDir, "MDLPS2HI.BIG") || !far.Open(filesDir, "MDLPS2.BIG") || !pictures.Open(filesDir, "TEXPS2.BIG")) return fail("the riders' files can't be read");
  std::vector<u8> bodyNear, headNear, bodyFar, headFar, board;
  const std::string body = shared ? facts->body : facts->key + "_body", head = shared ? facts->head : facts->key + "_head";
  if (shared ? !far.Read("models", body + "_lo.mpf", bodyFar) || !far.Read("models", head + "_lo.mpf", headFar)
             : !near.Read("models", body + "_hi.mpf", bodyNear) || !near.Read("models", head + "_hi.mpf", headNear)) return fail(std::format("the model of {} is missing", facts->name));
  if (!near.Read("models", "board.mpf", board) && !far.Read("models", "board.mpf", board)) return fail("the model of the boards is missing");
  if (!shared && (!far.Read("models", body + "_lo.mpf", bodyFar) || !far.Read("models", head + "_lo.mpf", headFar))) log::Warn("SSX (2000): {} has only one model", facts->name);

  constexpr const char* kFar[] = {"5000", "2500", "1200", "750"};
  constexpr const char* kKinds[] = {"Bx", "Fr", "Al"};
  const BoardKind kind = static_cast<BoardKind>(rides.type);
  const Extras extras = ExtrasOf(facts->key);
  std::vector<PartModels> models;
  const size_t first = shared ? 1 : 0;  // of kFar: the nearest that they have
  const auto add = [&](std::span<const u8> close, std::span<const u8> away, std::string_view name) {
    PartModels& m = models.emplace_back();
    for (size_t i = 0; i + first < std::size(kFar); ++i) {
      m.files[i] = i + first == 0 ? close : away;
      if (!m.files[i].empty()) m.names[i] = std::string(name) + kFar[i + first];
    }
  };
  add(bodyNear, bodyFar, "BodyBasic");
  models.push_back({});
  for (size_t i = 0; i + first < std::size(kFar); ++i) models.back().files[i] = board, models.back().names[i] = std::string(kKinds[kind]) + (facts->goofy ? "Goofy" : "");
  if (!extras.hair.empty()) add(headNear, headFar, extras.hair);
  if (!extras.onBody.empty()) add(bodyNear, bodyFar, extras.onBody);
  add(headNear, headFar, "HeadBasic");
  models.back().placed = !shared;  // kRiderModelFiles
  add(bodyNear, bodyFar, "GloveBasic");

  const online::ModOutfit* const modOutfit = shared ? nullptr : online::FindModOutfit(mods, facts->key, outfit.mod);
  std::vector<games::common::ShapeImage> textures;
  const auto picture = [&](const char* name, const std::string& file, bool needed) {
    std::vector<u8> bytes;
    std::vector<games::common::ShapeImage> read;
    if (!pictures.Read("textures", file + ".ssh", bytes) || !games::common::ReadShapeFile(bytes, read)) {
      if (needed) log::Warn("SSX (2000): {} has no {}.ssh", facts->name, file);
      return;
    }
    online::WearModOutfit(modOutfit, name, read);
    if (std::string_view(name) == "Board") online::WearModBoard(rides.mod, read);
    if (painting && painting->board == file.ends_with("_bord")) online::PaintShapes(*painting, "DATA/CHAR/TEXPS2/" + file, name, read, !shared && file.ends_with("_helm"));  // bare-headed in the menus
    std::move(read.begin(), read.end(), std::back_inserter(textures));
  };
  const std::string boardFile = rides.rider.find("_npc") != std::string::npos ? rides.rider + "_bord" : std::format("{}{}_bord", rides.rider, rides.number + 1);  // who has only one has no number to it
  if (shared) {
    picture("Suit", facts->key + "_suit", true), picture("Boots", facts->key + "_boot", true), picture("Board", boardFile, true), picture("Headwear", facts->key + "_helm", true);
    picture("Head", std::string(shared->face) + "_head", true);
  } else {
    picture("Suit", std::format("{}{}_suit", facts->key, outfit.suit + 1), true), picture("Boots", std::format("{}{}_boot", facts->key, outfit.suit + 1), true);
    for (const auto& [name, part] : {std::pair{"Face", "face"}, {"Hair", "hair"}, {"Head", "head"}, {"Headwear", "helm"}}) picture(name, std::format("{}_{}", facts->key, part), false);
    picture("Board", boardFile, true);
  }

  auto parts = std::make_shared<RiderParts>();
  parts->rider = facts->id, parts->rides = rides.stats, parts->kind = kind, parts->goofy = facts->goofy, parts->size = facts->size;
  if (std::string why; !BuildRider(models, textures, out, *parts, &why)) return fail(std::format("{} can't be put together: {}", facts->name, why));
  if (!shared && !out.simpler.empty()) {
    parts->finer = std::make_shared<const online::Figure>(std::exchange(out.figure, std::move(out.simpler.front())));
    out.simpler.erase(out.simpler.begin());
  }
  out.moves = std::move(parts);
  return true;
}

bool LoadBoard(const std::string& filesDir, int kind, const online::Painting& painting, online::Figure& out, std::string* error) {
  // The first of the riders' own that is one of them.
  for (const auto& rider : games::ssx::EventCharacters()) {
    const std::optional<RiderFacts> facts = rider.id < games::ssx::kOwnRiders ? FactsOf(filesDir, rider.artKey) : std::nullopt;
    if (!facts || facts->boards[0].kind != kind) continue;
    online::Character standing;
    if (!LoadRider(filesDir, rider.artKey, {}, standing, error, &painting)) return false;
    out = online::BoardOf(standing.figure);
    if (!out.vertices.empty()) return online::ValidFigure(out, error);
  }
  if (error) *error = "there is no board of that type";
  return false;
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
  return MakeStanding(character, std::move(clips), PreviewOf(filesDir, static_cast<const RiderParts&>(*character.moves).rider), error);
}

namespace {

// The game's two lists, of a rider's outfits and of their boards (the character's screen, fe). All of them can be had from the
// start, as in the other games here.
class RiderWardrobe final : public online::Wardrobe {
public:
  RiderWardrobe(RiderFacts facts, ssx1::Outfit worn, std::span<const online::ModOutfit> mods, online::MoreBoards more) : facts_(std::move(facts)), worn_(std::move(worn)), more_(std::move(more)) {
    worn_.other = more_.Checked(worn_.other);
    std::copy_if(mods.begin(), mods.end(), std::back_inserter(mods_), [&](const online::ModOutfit& o) { return o.character == facts_.key; });
    if (!online::FindModOutfit(mods_, facts_.key, worn_.mod)) worn_.mod.clear();
    if (worn_.suit >= Suits()) worn_.suit = 0;
    if (worn_.board >= Boards()) worn_.board = 0;
  }

  // They are dressed as a whole, so any part of them shows the outfit.
  void ShowOnly(const Shown& shown) override { outfits_ = std::find(shown.regions.begin(), shown.regions.end(), true) != shown.regions.end(), boards_ = shown.board; }

  std::vector<Entry> List(i32 id) const override {
    if (online::MoreBoards::Has(id)) return more_.List(id, worn_.board, worn_.other);
    if (id == kTop && outfits_ != boards_) id = outfits_ ? kSuitList : kBoardList;
    std::vector<Entry> list;
    if (id == kTop) {
      list.push_back({.id = kSuitList, .name = "Outfits", .opens = true});
      list.push_back({.id = kBoardList, .name = "Boards", .opens = true});
    }
    for (int i = 0; id == kSuitList && i < Suits(); ++i) list.push_back({.id = kSuitList + 1 + i, .name = facts_.suits[static_cast<size_t>(i)], .worn = worn_.mod.empty() && worn_.suit == i});
    if (id == kMods && !mods_.empty()) list.push_back({.id = kModSuits - 1, .name = "No Mod Outfit", .worn = worn_.mod.empty()});
    for (size_t i = 0; (id == kSuitList || id == kMods) && i < mods_.size(); ++i) list.push_back({.id = kModSuits + static_cast<i32>(i), .name = mods_[i].name, .worn = worn_.mod == mods_[i].id, .mod = true});
    for (int i = 0; id == kBoardList && i < Boards(); ++i) list.push_back({.id = kBoardList + 1 + i, .name = facts_.boards[static_cast<size_t>(i)].name, .worn = worn_.other.None() && worn_.board == i, .note = kBoardTypes[facts_.boards[static_cast<size_t>(i)].kind].second});
    if (id == kBoardList) {
      if (std::optional<Entry> ridden = more_.Ridden(worn_.other)) list[static_cast<size_t>(worn_.board)].under = true, list.push_back(std::move(*ridden));
      list.push_back(more_.Way());
    }
    return list;
  }
  bool Press(i32 id) override {
    if (online::MoreBoards::Has(id)) return more_.Press(id, worn_.board, worn_.other);
    if (id == kModSuits - 1) return !std::exchange(worn_.mod, {}).empty();
    if (id >= kModSuits && static_cast<size_t>(id - kModSuits) < mods_.size()) {
      const std::string& mod = mods_[static_cast<size_t>(id - kModSuits)].id;
      if (worn_.mod == mod) return false;
      worn_.mod = mod;
      return true;
    }
    if (id > kSuitList && id <= kSuitList + Suits() && (worn_.suit != id - kSuitList - 1 || !worn_.mod.empty())) worn_.suit = id - kSuitList - 1, worn_.mod.clear();
    else if (id > kBoardList && id <= kBoardList + Boards() && (worn_.board != id - kBoardList - 1 || !worn_.other.None())) worn_.board = id - kBoardList - 1, worn_.other = {};
    else return false;  // there is always one on
    return true;
  }
  bool WearMod(std::string_view id) override {
    if (!online::FindModOutfit(mods_, facts_.key, id)) return false;
    worn_.mod = id;
    return true;
  }
  std::string Board() const override {
    const std::optional<Entry> ridden = more_.Ridden(worn_.other);
    return ridden ? ridden->name : facts_.boards[static_cast<size_t>(worn_.board)].name;
  }
  const std::vector<Image>& Pictures() const override { return none_; }
  std::string Outfit() const override {
    if (worn_.mod.empty()) return worn_.Text();
    return ssx1::Outfit{0, worn_.board, worn_.other, worn_.mod}.Text();  // over the default one, for whoever doesn't have the mod
  }

private:
  int Suits() const { return static_cast<int>(facts_.suits.size()); }
  int Boards() const { return static_cast<int>(facts_.boards.size()); }
  RiderFacts facts_;
  ssx1::Outfit worn_;
  std::vector<online::ModOutfit> mods_;  // theirs
  online::MoreBoards more_;
  bool outfits_ = true, boards_ = true;  // which of them are listed
  std::vector<Image> none_;
};

}  // namespace

std::unique_ptr<online::Wardrobe> OpenWardrobe(const std::string& filesDir, std::string_view key, std::string_view outfit, std::string* error, std::span<const online::ModOutfit> mods,
                                               std::span<const online::ModBoard> boards, std::vector<online::BoardGame> games) {
  std::optional<RiderFacts> facts = FactsOf(filesDir, key);
  if (!facts) {
    if (error) *error = std::format("SSX (2000) has no rider {}", key);
    return nullptr;
  }
  online::MoreBoards more(facts->key, "ssx", EveryonesBoards(filesDir), boards, kBoardTypes, std::move(games));
  return std::make_unique<RiderWardrobe>(std::move(*facts), Outfit::Read(outfit).value_or(Outfit{}), mods, std::move(more));
}

}  // namespace ssx::online::ssx1
