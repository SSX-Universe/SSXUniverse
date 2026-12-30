#include "riders.h"

#include "rider_archive.h"
#include "rider_model.h"
#include "standing.h"
#include "ssx/core/log.h"
#include "ssx/games/common/ea_shape.h"
#include "ssx/games/common/ps2_skin.h"
#include "ssx/games/tricky/events.h"
#include "ssx/online/bytes.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <numeric>
#include <utility>

namespace ssx::online::tricky {
namespace {

// kRiderModelParts and kHeadModelParts (animation/bdrload_data.inc): what each rider's files have for each distance. Most have
// the same, but for these.
struct Parts {
  std::string_view hair;            // such as "EddieHair", with the distance behind it
  std::string_view goggles = "Goggles3000";
  std::string_view pack = {};
  bool head = true;                 // the back of it, apart from the face, seen from near
};
Parts PartsOf(std::string_view key) {
  if (key == "eddie") return {.hair = "EddieHair"};
  if (key == "kaori") return {.hair = "KaoriHair", .goggles = {}, .pack = "KaoriPack"};
  if (key == "luther") return {.hair = "LutherHair"};
  if (key == "mac") return {.goggles = "Goggles23000"};
  if (key == "jp") return {.hair = "JPHair", .head = false};
  if (key == "psymon") return {.hair = "PsymonHair", .goggles = {}, .head = false};
  if (key == "seeiah") return {.head = false};
  if (key == "brodi") return {.hair = "BrodiHair", .head = false};
  if (key == "marisol") return {.hair = "MarisolHair"};
  if (key == "mmm") return {.goggles = {}, .pack = "KaoriPack", .head = false};  // his own, under that name
  return {};
}

void ReadShapes(std::span<const u8> file, std::vector<games::common::ShapeImage>& out, std::string_view what) {
  std::vector<games::common::ShapeImage> read;
  if (!games::common::ReadShapeFile(file, read)) log::Warn("SSX Tricky: {} can't be read", what);
  std::move(read.begin(), read.end(), std::back_inserter(out));
}

// Whom a cheat makes of Elise: another suit and another board's picture (gCheatMallora in cRosterFiller::setupPlayer). Only
// the board is here, of the type of Elise's first.
constexpr std::string_view kMallora = "mallora";

}  // namespace

std::optional<Outfit> Outfit::Read(std::string_view text) {
  Outfit out;
  if (text.empty()) return out;
  out.mod = online::CutModOutfit(text);
  out.other = online::CutOtherBoard(text, kBoardTypes);
  const auto& all = games::tricky::EventCharacters();
  if (!out.other.rider.empty() && out.other.number >= (out.other.rider == kMallora ? 1 : 0) && !std::any_of(all.begin(), all.end(), [&](const auto& c) { return out.other.rider == c.artKey && out.other.number < (c.cheat ? 1 : kBoards); })) out.other = {};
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
  const std::vector<games::tricky::EventCharacter>& all = games::tricky::EventCharacters();
  const auto who = std::find_if(all.begin(), all.end(), [&](const games::tricky::EventCharacter& c) { return !key.empty() && key == c.artKey; });
  if (who == all.end()) return std::nullopt;
  RiderFacts facts{.id = who->id, .key = who->artKey, .name = who->name};
  facts.cheat = who->cheat;
  constexpr int kStandsInFor = 1;  // RIDER_KAORI, whose moves he has whoever is chosen (cRosterFiller::setupPlayer)
  if (facts.cheat) facts.id = kStandsInFor;
  for (size_t i = 0; i < facts.suits.size(); ++i) facts.suits[i] = std::format("Outfit {}", i + 1);
  for (size_t i = 0; i < facts.boards.size(); ++i) facts.boards[i].name = std::format("Board {}", i + 1);

  // gRiderRecords, gBoardInfo and kCharacterOutfits, where the American version has them (the decomp's symbol_addrs.txt).
  constexpr u32 kRecords = 0x331EA8, kRecord = 0x38, kBoardInfo = 0x332148, kBoard = 20, kOutfits = 0x332C88, kOutfit = 8;
  std::vector<u8> program;
  (void)platform::ReadFile(platform::JoinPath(filesDir, "SLUS_203.26"), program);
  const online::Bytes d(program);
  const auto text = [&](u32 pointer, std::string& to) {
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
  const size_t record = games::common::OffsetInProgram(program, kRecords + static_cast<u32>(facts.id) * kRecord, kRecord);
  if (record != 0 && d.U32(record) == static_cast<u32>(facts.id)) {
    const float size = d.F32(record + 0x24);
    if (size >= 0.3f && size <= 3.0f) facts.size = size;
    facts.goofy = d.U32(record + 0x28) != 0;
    // kStatAttributes: which of the abilities each stat is the average of (cRosterFiller::averageStats).
    constexpr float kShownShare = 0.4f;
    const std::array<std::vector<size_t>, kStats> sources{{{3, 5}, {0, 11}, {4, 8}, {6, 12, 15}}};
    for (size_t i = 0; i < sources.size(); ++i) {
      int sum = 0;
      for (const size_t ability : sources[i]) sum += d.U8(record + 0xC + ability);
      facts.stats[i] = static_cast<int>(static_cast<float>(sum / static_cast<int>(sources[i].size())) * kShownShare + 0.5f);
      facts.most[i] = static_cast<int>(static_cast<float>(d.U8(record + 0x1C + i)) * kShownShare + 0.5f);
    }
  } else {
    log::Warn("SSX Tricky: the program doesn't say how large {} is", facts.name);
  }
  const u32 first = static_cast<u32>(facts.id);
  for (u32 i = 0; i < facts.boards.size(); ++i) {
    const size_t at = games::common::OffsetInProgram(program, kBoardInfo + (first * kBoards + i) * kBoard, kBoard);
    if (at == 0) break;
    text(static_cast<u32>(at), facts.boards[i].name);
    facts.boards[i].kind = static_cast<RiderFacts::Kind>(std::min<u32>(d.U32(at + 8), RiderFacts::Alpine));
    for (size_t k = 0; k < facts.boards[i].more.size(); ++k) facts.boards[i].more[k] = d.U8(at + 0x10 + k) / 10;  // fillStats
  }
  // Online every board is as good as the rider's best of its kind (bestOfKind in ride/main/riderstats.cpp).
  const auto worth = [](const RiderFacts::Board& b) { return std::accumulate(b.more.begin(), b.more.end(), 0); };
  for (RiderFacts::Board& board : facts.boards) {
    for (const RiderFacts::Board& other : facts.boards) {
      if (other.kind == board.kind && worth(other) > worth(board)) board.more = other.more;
    }
  }
  for (u32 i = 0; i < facts.suits.size(); ++i) {
    const size_t at = games::common::OffsetInProgram(program, kOutfits + (first * kSuits + i) * kOutfit, kOutfit);
    if (at != 0) text(static_cast<u32>(at), facts.suits[i]);
  }
  if (facts.cheat) {
    facts.size = 0.8f, facts.goofy = false;
    facts.stats = facts.most;
    facts.suits[0] = facts.boards[0].name = facts.name;
  }
  return facts;
}

int RiderFacts::Has(size_t stat, float abilities) const {
  return stats[stat] + static_cast<int>(std::clamp(abilities, 0.0f, 1.0f) * static_cast<float>(most[stat] - stats[stat]) + 0.5f);
}

online::RiderBoards BoardsOf(const RiderFacts& facts) {
  online::RiderBoards out{.key = facts.key, .name = facts.name, .boards = {}};
  for (const RiderFacts::Board& b : facts.boards) out.boards.push_back({.name = b.name, .type = b.kind, .worth = std::accumulate(b.more.begin(), b.more.end(), 0)});
  return out;
}

std::vector<online::RiderBoards> EveryonesBoards(const std::string& filesDir) {
  std::vector<online::RiderBoards> all;
  for (const auto& rider : games::tricky::EventCharacters()) {
    const std::optional<RiderFacts> facts = FactsOf(filesDir, rider.artKey);
    if (!facts) continue;
    online::RiderBoards& boards = all.emplace_back(BoardsOf(*facts));
    if (rider.cheat) boards.boards.resize(1);
  }
  const auto elise = std::find_if(all.begin(), all.end(), [](const online::RiderBoards& r) { return r.key == "elise"; });
  if (elise != all.end()) {
    online::RiderBoards::Board board = elise->boards.front();
    board.name = "Mallora";
    all.push_back({.key = std::string(kMallora), .name = "Mallora", .boards = {std::move(board)}});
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
  if (!facts) return fail(std::format("SSX Tricky has no rider {}", key));
  const std::optional<Outfit> worn = Outfit::Read(wear);
  if (!worn) log::Warn("SSX Tricky: this can't be worn: {}", wear);
  const Outfit outfit = facts->cheat ? Outfit{} : worn.value_or(Outfit{});
  const online::RiddenBoard rides = online::FindBoard(BoardsOf(*facts), outfit.board, outfit.other, outfit.other.None() ? std::vector<online::RiderBoards>{} : EveryonesBoards(filesDir), boardMods);
  out.name = facts->name;
  out.anatomy.size = facts->size;
  out.anatomy.goofy = facts->goofy;
  if (facts->key == std::string_view("jp")) out.notes.push_back({.at = online::BodyPart::Hips, .loose = true});
  out.otherBoard = outfit.other.guest;
  out.boardType = kBoardTypes[static_cast<size_t>(rides.type)].first;

  Archive models, boards, pictures;
  if (!models.Open(filesDir, "MDLPS2.BIG") || !boards.Open(filesDir, "BRDPS2.BIG") || !pictures.Open(filesDir, "TEXPS2.BIG")) return fail("the riders' files can't be read");
  std::vector<u8> body, head, board;
  const std::string model = (facts->cheat ? "zz_" : "") + facts->key;  // kBodyModelFilenames
  if (!models.Read(model + "_body.mpf", body) || !models.Read(model + "_head.mpf", head)) return fail(std::format("the model of {} is missing", facts->name));
  if (!boards.Read("board.mpf", board)) return fail("the model of the boards is missing");

  constexpr const char* kFar[] = {"3000", "1500", "750"};
  constexpr const char* kKinds[] = {"Bx", "Fr", "Al"};  // kBoardModelParts
  const Parts parts = PartsOf(facts->key);
  std::array<ModelFile, 3> files{{{body, {}}, {head, {}}, {board, {}}}};
  for (size_t far = 0; far < std::size(kFar); ++far) {
    const auto named = [&](std::string_view part) { return std::string(part) + kFar[far]; };
    files[0].names[far] = {named("Body")};
    if (!parts.pack.empty()) files[0].names[far].push_back(named(parts.pack));
    std::vector<std::string>& onHead = files[1].names[far];
    if (parts.head || far > 0) onHead.push_back(named("Head"));
    if (far == 0) {
      onHead.push_back("Face3000"), onHead.push_back("Eyes3000");
      if (!parts.goggles.empty()) onHead.emplace_back(parts.goggles);
    }
    if (!parts.hair.empty()) onHead.push_back(named(parts.hair));
    files[2].names[far] = {std::string(kKinds[rides.type]) + (facts->goofy ? "Goofy" : "")};
  }

  // The last outfit is the one before it, but shines all over (cBoarder::render).
  const bool master = outfit.suit == kSuits - 1;
  const int suit = std::min(outfit.suit, kSuits - 2) + 1;
  std::vector<games::common::ShapeImage> textures, maps, effects;
  const online::ModOutfit* const modOutfit = online::FindModOutfit(mods, facts->key, outfit.mod);
  const std::pair<const char*, std::string> dressed[] = {{"Suit", std::format("{}{}_suit", facts->key, suit)}, {"Boots", std::format("{}{}_boot", facts->key, suit)},
                                                         {"Head", facts->key + "_head"}, {"Headwear", facts->key + "_helm"}, {"Board", rides.rider == kMallora ? std::format("{}_bord", kMallora) : std::format("{}{}_bord", rides.rider, rides.number + 1)}};
  for (const auto& [name, file] : dressed) {
    std::vector<u8> bytes;
    if (!pictures.Read(file + ".ssh", bytes)) {
      log::Warn("SSX Tricky: {} has no {}.ssh", facts->name, file);
      continue;
    }
    std::vector<games::common::ShapeImage> read;
    ReadShapes(bytes, read, file);
    online::WearModOutfit(modOutfit, name, read);
    if (std::string_view(name) == "Board") online::WearModBoard(rides.mod, read);
    if (painting && painting->board == file.ends_with("_bord")) online::PaintShapes(*painting, "DATA/CHAR/TEXPS2/" + file, name, read);
    std::move(read.begin(), read.end(), std::back_inserter(textures));
  }
  std::vector<u8> bytes;
  if (platform::ReadFile(platform::JoinPath(filesDir, "DATA/TEXTURES/SPECMAP.SSH"), bytes)) ReadShapes(bytes, maps, "SPECMAP.SSH");
  if (master && platform::ReadFile(platform::JoinPath(filesDir, "DATA/TEXTURES/PARTICLE.SSH"), bytes)) ReadShapes(bytes, effects, "PARTICLE.SSH");
  const Shine shine{maps, master ? games::common::FindShape(effects, "envr") : nullptr};
  std::string why;
  auto joints = std::make_shared<RiderJoints>();
  joints->rider = facts->id;
  joints->cheat = facts->cheat;
  joints->rides = rides.stats, joints->kind = rides.type, joints->goofy = facts->goofy, joints->size = facts->size;
  if (!BuildRider(files, textures, shine, out, *joints, &why)) return fail(std::format("{} can't be put together: {}", facts->name, why));
  out.moves = std::move(joints);
  return true;
}

bool LoadBoard(const std::string& filesDir, int kind, const online::Painting& painting, online::Figure& out, std::string* error) {
  // Everybody's last board, the Uberboard, is bare metal with the bindings where the type has them.
  for (const games::tricky::EventCharacter& rider : games::tricky::EventCharacters()) {
    const std::optional<RiderFacts> facts = rider.cheat ? std::nullopt : FactsOf(filesDir, rider.artKey);
    if (!facts || facts->boards[kBoards - 1].kind != kind) continue;
    online::Character standing;
    if (!LoadRider(filesDir, rider.artKey, Outfit{.board = kBoards - 1}.Text(), standing, error, &painting)) return false;
    out = online::BoardOf(standing.figure);
    if (!out.vertices.empty()) return online::ValidFigure(out, error);
  }
  if (error) *error = "there is no board of that type";
  return false;
}

std::unique_ptr<online::Standing> StandRider(const std::string& filesDir, const online::Character& character, std::string* error) {
  Archive animations;
  std::vector<u8> clips;
  if (!animations.Open(filesDir, "ANM.BIG") || !animations.Read("feanim.afl", clips)) {
    if (error) *error = "the menus' animations can't be read";
    return nullptr;
  }
  return MakeStanding(character, std::move(clips), error);
}

namespace {

// The game's two lists, of a rider's outfits and of their boards (fe/fe3dstates_character.cpp). All of them can be had from
// the start, as the project's owner decided.
class TrickyWardrobe final : public online::Wardrobe {
public:
  TrickyWardrobe(RiderFacts facts, tricky::Outfit worn, std::span<const online::ModOutfit> mods, online::MoreBoards more) : facts_(std::move(facts)), worn_(std::move(worn)), more_(std::move(more)) {
    worn_.other = more_.Checked(worn_.other);
    std::copy_if(mods.begin(), mods.end(), std::back_inserter(mods_), [&](const online::ModOutfit& o) { return o.character == facts_.key; });
    if (!online::FindModOutfit(mods_, facts_.key, worn_.mod)) worn_.mod.clear();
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
    for (int i = 0; id == kSuitList && i < kSuits; ++i) list.push_back({.id = kSuitList + 1 + i, .name = facts_.suits[static_cast<size_t>(i)], .worn = worn_.mod.empty() && worn_.suit == i});
    if (id == kMods && !mods_.empty()) list.push_back({.id = kModSuits - 1, .name = "No Mod Outfit", .worn = worn_.mod.empty()});
    for (size_t i = 0; (id == kSuitList || id == kMods) && i < mods_.size(); ++i) list.push_back({.id = kModSuits + static_cast<i32>(i), .name = mods_[i].name, .worn = worn_.mod == mods_[i].id, .mod = true});
    for (int i = 0; id == kBoardList && i < kBoards; ++i) list.push_back({.id = kBoardList + 1 + i, .name = facts_.boards[static_cast<size_t>(i)].name, .worn = worn_.other.None() && worn_.board == i, .note = kBoardTypes[facts_.boards[static_cast<size_t>(i)].kind].second});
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
    if (id > kSuitList && id <= kSuitList + kSuits && (worn_.suit != id - kSuitList - 1 || !worn_.mod.empty())) worn_.suit = id - kSuitList - 1, worn_.mod.clear();
    else if (id > kBoardList && id <= kBoardList + kBoards && (worn_.board != id - kBoardList - 1 || !worn_.other.None())) worn_.board = id - kBoardList - 1, worn_.other = {};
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
    return tricky::Outfit{0, worn_.board, worn_.other, worn_.mod}.Text();  // over the default one, for whoever doesn't have the mod
  }

private:
  RiderFacts facts_;
  tricky::Outfit worn_;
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
    if (error) *error = std::format("SSX Tricky has no rider {}", key);
    return nullptr;
  }
  if (facts->cheat) {
    if (error) *error = std::format("{} has no other clothes to wear.", facts->name);
    return nullptr;
  }
  const Outfit worn = Outfit::Read(outfit).value_or(Outfit{});
  online::MoreBoards more(facts->key, "tricky", EveryonesBoards(filesDir), boards, kBoardTypes, std::move(games));
  return std::make_unique<TrickyWardrobe>(std::move(*facts), worn, mods, std::move(more));
}

}  // namespace ssx::online::tricky
