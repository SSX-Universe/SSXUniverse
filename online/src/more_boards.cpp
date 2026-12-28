#include "more_boards.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <charconv>
#include <format>

namespace ssx::online {
namespace {

constexpr i32 kOwners = kMoreBoards + 1;      // a list for each rider
constexpr i32 kOwnGame = kMoreBoards + 98, kModOwner = kMoreBoards + 99;  // the lists of this game's riders, and of its mods' boards
constexpr i32 kBoards = kMoreBoards + 100, kEach = 20;  // the boards of each
constexpr size_t kMostRiders = 30;            // for whom there are ids
constexpr i32 kEachGame = 1000000, kEachRider = 1000;  // from kGameBoards on: a game, its riders, their boards
static_assert(kBoards + static_cast<i32>(kMostRiders) * kEach <= kMoreBoardsEnd);

}  // namespace

OtherBoard CutOtherBoard(std::string_view& text, BoardTypeNames types) {
  const size_t at = text.find('@');
  if (at == std::string_view::npos) return {};
  const std::string_view what = text.substr(at + 1);
  text = text.substr(0, at);
  const size_t slash = what.find_first_of(":=/");
  if (slash == std::string_view::npos) return {};
  if (what[slash] != '/') {
    const bool mod = what[slash] == ':';
    const auto type = std::find_if(types.begin(), types.end(), [&](const auto& t) { return what.substr(0, slash) == t.first; });
    std::string id(what.substr(slash + 1));
    if (id.empty() || (type == types.end() && (mod || slash != 0))) return {};
    const int number = type == types.end() ? -1 : static_cast<int>(type - types.begin());
    return mod ? OtherBoard{.type = number, .mod = std::move(id)} : OtherBoard{.type = number, .guest = std::move(id)};
  }
  if (slash == 0) return {};
  OtherBoard out{.rider = std::string(what.substr(0, slash))};
  const char* const end = what.data() + what.size();
  const auto [last, bad] = std::from_chars(what.data() + slash + 1, end, out.number);
  if (bad != std::errc() || last != end || out.number < 1) return {};
  --out.number;
  return out;
}

std::string OtherBoardText(const OtherBoard& board, BoardTypeNames types) {
  const char* const type = board.type >= 0 && static_cast<size_t>(board.type) < types.size() ? types[static_cast<size_t>(board.type)].first : "";
  if (!board.mod.empty()) return *type ? std::format("@{}:{}", type, board.mod) : std::string();
  if (!board.guest.empty()) return std::format("@{}={}", type, board.guest);
  return board.rider.empty() ? std::string() : std::format("@{}/{}", board.rider, board.number + 1);
}

std::vector<RidersBoards> BoardsForOthers(std::span<const RiderBoards> all, BoardTypeNames types) {
  std::vector<RidersBoards> out;
  for (const RiderBoards& r : all) {
    RidersBoards& to = out.emplace_back(RidersBoards{.name = r.name, .boards = {}});
    for (size_t i = 0; i < r.boards.size(); ++i) {
      const RiderBoards::Board& b = r.boards[i];
      to.boards.push_back({std::format("{}/{}", r.key, i + 1), b.name, b.type >= 0 && static_cast<size_t>(b.type) < types.size() ? types[static_cast<size_t>(b.type)].first : ""});
    }
  }
  return out;
}

std::optional<std::pair<std::string_view, int>> BoardFor(std::string_view id) {
  const std::string text = std::format("@{}", id);
  const size_t slash = id.find('/');
  std::string_view cut = text;
  const OtherBoard board = CutOtherBoard(cut, {});
  if (slash == std::string_view::npos || board.rider.empty()) return std::nullopt;
  return std::pair{id.substr(0, slash), board.number};
}

int BoardLike(const RiderBoards& own, int type) {
  int best = 0, most = -1;
  bool same = false;
  for (size_t i = 0; i < own.boards.size(); ++i) {
    const RiderBoards::Board& b = own.boards[i];
    const bool is = b.type == type;
    if (is < same || (is == same && b.worth <= most)) continue;
    best = static_cast<int>(i), most = b.worth, same = is;
  }
  return best;
}

RiddenBoard FindBoard(const RiderBoards& rider, int own, const OtherBoard& other, std::span<const RiderBoards> all, std::span<const ModBoard> mods) {
  if (own < 0 || static_cast<size_t>(own) >= rider.boards.size()) own = 0;
  RiddenBoard out{.stats = own, .type = rider.boards.empty() ? 0 : rider.boards[static_cast<size_t>(own)].type, .rider = rider.key, .number = own};
  if (!other.guest.empty() && other.type < 0) return out;
  if (!other.mod.empty() || !other.guest.empty()) {
    out.type = other.type;
    out.stats = out.number = BoardLike(rider, out.type);
    const auto mod = std::find_if(mods.begin(), mods.end(), [&](const ModBoard& m) { return !other.mod.empty() && m.id == other.mod && m.type == other.type; });
    if (mod != mods.end()) out.mod = &*mod;
    if (!rider.boards.empty() && rider.boards[static_cast<size_t>(out.stats)].type == out.type) return out;
    for (const RiderBoards& r : all) {  // the first there is of the type, as its picture goes with the shape
      const auto same = std::find_if(r.boards.begin(), r.boards.end(), [&](const RiderBoards::Board& b) { return b.type == out.type; });
      if (same == r.boards.end()) continue;
      out.rider = r.key, out.number = static_cast<int>(same - r.boards.begin());
      break;
    }
    return out;
  }
  const auto whose = std::find_if(all.begin(), all.end(), [&](const RiderBoards& r) { return !other.rider.empty() && r.key == other.rider; });
  if (whose == all.end() || other.number < 0 || static_cast<size_t>(other.number) >= whose->boards.size()) return out;
  out.type = whose->boards[static_cast<size_t>(other.number)].type;
  out.stats = BoardLike(rider, out.type);
  out.rider = whose->key, out.number = other.number;
  return out;
}

std::optional<RidersBoards> ModBoardsForOthers(std::span<const ModBoard> mods, std::span<const BoardType> types) {
  RidersBoards out{.name = "Mods", .boards = {}};
  for (const ModBoard& m : mods) {
    if (m.name.empty() || m.type < 0 || static_cast<size_t>(m.type) >= types.size()) continue;  // one that was sent has no name
    const std::string& of = types[static_cast<size_t>(m.type)].id;
    const std::string type = of.substr(of.rfind('/') + 1);
    out.boards.push_back({std::format("{}:{}", type, m.id), m.name, type});
  }
  return out.boards.empty() ? std::nullopt : std::optional(std::move(out));
}

MoreBoards::MoreBoards(std::string rider, std::string_view game, std::vector<RiderBoards> all, std::span<const ModBoard> mods, BoardTypeNames types, std::vector<BoardGame> games)
    : rider_(std::move(rider)), all_(std::move(all)), types_(types) {
  if (all_.size() > kMostRiders) log::Error("More boards: only the first {} riders' are listed", kMostRiders), all_.resize(kMostRiders);
  std::copy_if(mods.begin(), mods.end(), std::back_inserter(mods_), [&](const ModBoard& m) { return m.type >= 0 && static_cast<size_t>(m.type) < types_.size(); });
  for (BoardGame& g : games) {
    if (!g.content) continue;
    const bool own = !game.empty() && game == g.content->GameId();
    games_.push_back({.of = std::move(g), .own = own, .boards = {}});
  }
  if ((!all_.empty() || !mods_.empty()) && std::none_of(games_.begin(), games_.end(), [](const Game& g) { return g.own; })) games_.insert(games_.begin(), Game{.of = {.name = "This game", .content = {}}, .own = true, .boards = {}});
}

const std::vector<RidersBoards>& MoreBoards::Game::Boards() const {
  if (!boards) {
    boards = of.content->Boards();
    if (boards->size() >= kEachGame / kEachRider) boards->resize(kEachGame / kEachRider - 1);
    for (RidersBoards& r : *boards) {
      if (r.boards.size() >= kEachRider) r.boards.resize(kEachRider - 1);
    }
  }
  return *boards;
}

int MoreBoards::TypeOf(std::string_view type) const {
  const auto found = std::find_if(types_.begin(), types_.end(), [&](const auto& t) { return type == t.first; });
  return found == types_.end() ? -1 : static_cast<int>(found - types_.begin());
}

std::vector<Wardrobe::Entry> MoreBoards::List(i32 id, int own, const OtherBoard& other) const {
  std::vector<Wardrobe::Entry> list;
  const auto type = [&](int t) { return t >= 0 && static_cast<size_t>(t) < types_.size() ? types_[static_cast<size_t>(t)].second : ""; };
  if (id == kMoreBoards) {
    for (size_t i = 0; i < games_.size(); ++i) {
      const Game& g = games_[i];
      const bool worn = g.own ? other.guest.empty() : !other.guest.empty() && ContentGame(other.guest) == g.of.content->GameId();
      list.push_back({.id = g.own ? kOwnGame : kGameBoards + static_cast<i32>(i) * kEachGame, .name = g.of.name, .opens = true, .worn = worn});
    }
  } else if (id == kOwnGame) {
    for (size_t i = 0; i < all_.size(); ++i) list.push_back({.id = kOwners + static_cast<i32>(i), .name = all_[i].name, .opens = true, .worn = other.None() ? all_[i].key == rider_ : all_[i].key == other.rider});
    if (!mods_.empty()) list.push_back({.id = kModOwner, .name = "Mods", .opens = true, .worn = !other.mod.empty()});
  } else if (id >= kGameBoards) {
    const size_t game = static_cast<size_t>((id - kGameBoards) / kEachGame), rider = static_cast<size_t>((id - kGameBoards) % kEachGame / kEachRider);
    if (game >= games_.size() || games_[game].own) return list;
    const std::vector<RidersBoards>& all = games_[game].Boards();
    const std::string prefix = std::string(games_[game].of.content->GameId()) + "/";
    const auto worn = [&](const RidersBoards::Board& b) { return !other.guest.empty() && other.guest == prefix + b.id; };
    if (rider == 0) {
      for (size_t i = 0; i < all.size(); ++i) list.push_back({.id = id + static_cast<i32>(i + 1) * kEachRider, .name = all[i].name, .opens = true, .worn = std::any_of(all[i].boards.begin(), all[i].boards.end(), worn)});
    } else if (rider <= all.size()) {
      i32 next = id;
      for (const RidersBoards::Board& b : all[rider - 1].boards) list.push_back({.id = ++next, .name = b.name, .worn = worn(b), .note = type(TypeOf(b.type))});
    }
  } else if (id == kModOwner) {
    for (size_t i = 0; i < mods_.size(); ++i) list.push_back({.id = kModBoards + static_cast<i32>(i), .name = mods_[i].name, .worn = other.mod == mods_[i].id && other.type == mods_[i].type, .note = type(mods_[i].type)});
  } else if (id >= kOwners && static_cast<size_t>(id - kOwners) < all_.size()) {
    const i32 owner = id - kOwners;
    const RiderBoards& r = all_[static_cast<size_t>(owner)];
    for (i32 i = 0; i < static_cast<i32>(std::min<size_t>(r.boards.size(), kEach)); ++i) {
      const bool worn = r.key == rider_ ? other.None() && own == i : other.rider == r.key && other.number == i;
      const RiderBoards::Board& b = r.boards[static_cast<size_t>(i)];
      list.push_back({.id = kBoards + owner * kEach + i, .name = b.name, .worn = worn, .note = type(b.type)});
    }
  }
  return list;
}

std::optional<Wardrobe::Entry> MoreBoards::Ridden(const OtherBoard& other) const {
  if (other.None()) return std::nullopt;
  std::vector<Wardrobe::Entry> list;
  if (!other.mod.empty()) {
    list = List(kModOwner, 0, other);
  } else if (!other.guest.empty()) {
    i32 open = kMoreBoards;
    for (int deep = 0; deep < 3; ++deep) {  // the games, that one's riders, that one's boards
      list = List(open, 0, other);
      const auto on = std::find_if(list.begin(), list.end(), [](const Wardrobe::Entry& e) { return e.worn; });
      if (on == list.end()) return std::nullopt;
      open = on->id;
    }
  } else {
    for (size_t i = 0; i < all_.size(); ++i) {
      if (all_[i].key == other.rider) list = List(kOwners + static_cast<i32>(i), 0, other);
    }
  }
  const auto worn = std::find_if(list.begin(), list.end(), [](const Wardrobe::Entry& e) { return e.worn; });
  if (worn == list.end()) return std::nullopt;
  worn->mod = true;
  return *worn;
}

bool MoreBoards::Press(i32 id, int& own, OtherBoard& other) const {
  OtherBoard now;
  int mine = own;
  if (id >= kGameBoards) {
    const size_t game = static_cast<size_t>((id - kGameBoards) / kEachGame), rider = static_cast<size_t>((id - kGameBoards) % kEachGame / kEachRider), board = static_cast<size_t>((id - kGameBoards) % kEachRider);
    if (game >= games_.size() || games_[game].own || rider == 0 || board == 0) return false;
    const std::vector<RidersBoards>& all = games_[game].Boards();
    if (rider > all.size() || board > all[rider - 1].boards.size()) return false;
    const RidersBoards::Board& b = all[rider - 1].boards[board - 1];
    now = {.type = TypeOf(b.type), .guest = std::format("{}/{}", games_[game].of.content->GameId(), b.id)};
  } else if (id >= kModBoards && static_cast<size_t>(id - kModBoards) < mods_.size()) {
    const ModBoard& m = mods_[static_cast<size_t>(id - kModBoards)];
    now = {.type = m.type, .mod = m.id};
  } else if (id >= kBoards && id < kMoreBoardsEnd) {
    const size_t owner = static_cast<size_t>((id - kBoards) / kEach);
    const int number = (id - kBoards) % kEach;
    if (owner >= all_.size() || static_cast<size_t>(number) >= all_[owner].boards.size()) return false;
    if (all_[owner].key == rider_) mine = number;  // it is one of their own
    else now = {.rider = all_[owner].key, .number = number};
  } else {
    return false;
  }
  if (now == other && mine == own) return false;
  own = mine, other = std::move(now);
  return true;
}

OtherBoard MoreBoards::Checked(const OtherBoard& other) const {
  if (!other.mod.empty()) return std::any_of(mods_.begin(), mods_.end(), [&](const ModBoard& m) { return m.id == other.mod && m.type == other.type; }) ? other : OtherBoard{};
  if (!other.guest.empty()) return Ridden(other) ? other : OtherBoard{};
  const auto whose = std::find_if(all_.begin(), all_.end(), [&](const RiderBoards& r) { return r.key == other.rider; });
  return whose != all_.end() && other.rider != rider_ && static_cast<size_t>(other.number) < whose->boards.size() ? other : OtherBoard{};
}

}  // namespace ssx::online
