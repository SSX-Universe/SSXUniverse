#include "outfit.h"

#include "bytes.h"

#include <algorithm>
#include <charconv>
#include <format>

namespace ssx::online::ssx3 {
namespace {

constexpr int kRiders = 10;  // with rules about what goes with what; the cheat characters have none
constexpr i32 kAlwaysWorn = 4;

std::string TextAt(const Bytes& d, size_t strings, u32 at) {
  std::string text;
  if (at == 0) return text;
  for (size_t i = strings + at - 1; i < d.Size() && d.U8(i) != 0 && text.size() < 255; ++i) text.push_back(static_cast<char>(d.U8(i)));
  return text;
}

// A '$' in a texture's name is a letter that another worn piece of the same kind fills in.
std::string FilledIn(const Piece& piece, const std::vector<Piece>& pieces) {
  std::string name = piece.texture;
  for (const Piece& other : pieces) {
    if (name.find('$') == std::string::npos) break;
    if (!other.worn || other.kind != piece.kind || other.id == piece.id) continue;
    for (size_t i = 0; i < std::min(name.size(), other.texture.size()); ++i) {
      if (name[i] == '$' && other.texture[i] != '$') name[i] = other.texture[i];
    }
  }
  return name;
}

}  // namespace

Clothes::Clothes(std::span<const u8> table, int rider) : cheat_(rider >= kRiders) {
  const Bytes d(table);
  constexpr size_t kPiece = 56, kRule = 12, kPair = 8;
  const size_t count = d.U32(4), piecesAt = 8;
  if (count > d.Size() / kPiece) return;
  size_t at = piecesAt + count * kPiece;
  size_t starts[3], counts[3];
  for (size_t i = 0; i < 3; ++i) {
    counts[i] = d.U32(at);
    starts[i] = at + 4;
    const size_t size = i == 0 ? kRule : kPair;
    if (counts[i] > d.Size() / size) return;
    at = starts[i] + counts[i] * size;
  }
  const size_t strings = at + 4;

  for (size_t i = 0; i < count; ++i) {
    const size_t p = piecesAt + i * kPiece;
    if (static_cast<i8>(d.U8(p)) != rider) continue;
    const auto text = [&](size_t field) { return TextAt(d, strings, d.U32(p + field)); };
    pieces_.push_back({.id = d.I16(p + 4), .parent = d.I16(p + 6), .list = d.I16(p + 8), .order = d.I16(p + 10), .kind = d.U8(p + 3),
                       .effect = static_cast<i8>(d.U8(p + 0x11)), .effectPlaces = {static_cast<i8>(d.U8(p + 0x12)), static_cast<i8>(d.U8(p + 0x13))},
                       .cost = d.I16(p + 14), .flags = d.U32(p + 52), .name = text(20), .icon = text(48), .modelName = text(24), .model = text(40), .texture = text(44), .simplerNames = {text(28), text(32)}});
  }
  for (size_t i = 0; i < pieces_.size(); ++i) byId_[pieces_[i].id] = i;
  if (cheat_) {
    for (Piece& p : pieces_) p.worn = true;
    return;
  }
  const auto own = [&](size_t which, size_t size, auto add) {
    for (size_t i = 0; i < counts[which]; ++i) {
      if (const size_t r = starts[which] + i * size; static_cast<i8>(d.U8(r)) == rider) add(r);
    }
  };
  own(0, kRule, [&](size_t r) {
    rules_.push_back({.piece = d.I16(r + 2), .other = d.I16(r + 6), .target = d.I16(r + 10), .on = d.U8(r + 1) != 0, .otherWorn = d.U8(r + 5) != 0, .targetOn = d.U8(r + 9) != 0});
  });
  own(1, kPair, [&](size_t r) { closeUps_.push_back({d.I16(r + 4), d.I16(r + 6)}); });
  own(2, kPair, [&](size_t r) { usual_.push_back({d.I16(r + 4), d.I16(r + 6)}); });

  // cBEProfileLib::equipDefaultBolts
  for (const Pair& p : usual_) Set(p.second, true);
  for (size_t i = 0; i < pieces_.size(); ++i) {
    if (pieces_[i].cost == -1) Set(pieces_[i].id, true);
  }
  steps_ = 0;
  first_ = WornNow();
}

const Piece* Clothes::Find(i32 id) const {
  const auto found = byId_.find(id);
  return found != byId_.end() ? &pieces_[found->second] : nullptr;
}

bool Clothes::HasChoice() const {
  return !cheat_ && std::any_of(pieces_.begin(), pieces_.end(), [](const Piece& p) { return p.CanBeChosen(); });
}

Clothes::Worn Clothes::WornNow() const {
  Worn worn;
  for (const Piece& p : pieces_) worn.push_back(p.worn);
  return worn;
}

void Clothes::Put(const Worn& worn) {
  for (size_t i = 0; i < pieces_.size(); ++i) pieces_[i].worn = worn[i];
}

// cBEProfileLib::setBoltEquipped. The table is the game's own and its rules come to an end; a damaged one's might not, so
// there is a limit.
void Clothes::Set(i32 id, bool on) {
  constexpr int kMostSteps = 100000;
  Piece* piece = Get(id);
  if (!piece || ++steps_ > kMostSteps) return;
  const bool was = piece->worn;
  piece->worn = on;
  if (on && was) return;
  if (on && (piece->flags & Piece::kOneOfItsKind) != 0) {
    for (const Piece& other : pieces_) {
      if (other.parent == piece->parent && other.id != id && (other.worn || (other.flags & Piece::kRulesAnyway) != 0)) Set(other.id, false);
    }
  } else if (!on && (was || (piece->flags & Piece::kRulesAnyway) != 0)) {
    for (const Piece& other : pieces_) {
      if (other.parent == id) Set(other.id, false);
    }
  }
  if (on != was) Follow(id, on);
}

// cBEProfileLib::checkBoltRules
void Clothes::Follow(i32 id, bool on) {
  for (const Rule& rule : rules_) {
    if (rule.piece != id || rule.on != on || rule.target == -1) continue;
    if (rule.other != -1) {
      const Piece* other = Find(rule.other);
      if ((other && other->worn) != rule.otherWorn) continue;
    }
    Piece* target = Get(rule.target);
    if (!target || (target->worn == rule.targetOn && (target->worn || (target->flags & Piece::kRulesAnyway) == 0))) continue;
    if (rule.target == id) target->worn = rule.targetOn;
    else Set(rule.target, rule.targetOn);
  }
}

// Whether something that counts as clothes is worn among what hangs from a piece (cBEBoltDB::listChildBolts).
bool Clothes::CoveredUnder(i32 id, int depth) const {
  constexpr int kDeepest = 32;  // a damaged table can go round in circles
  return depth < kDeepest && std::any_of(pieces_.begin(), pieces_.end(), [&](const Piece& p) {
    return p.parent == id && ((p.worn && (p.flags & Piece::kCovers) != 0) || CoveredUnder(p.id, depth + 1));
  });
}

std::vector<i32> Clothes::ListsIn(i32 list) const {
  std::vector<i32> found{list};
  for (size_t i = 0; i < found.size(); ++i) {
    for (const Piece& p : pieces_) {
      if (p.IsList() && p.list == found[i] && std::find(found.begin(), found.end(), p.id) == found.end()) found.push_back(p.id);
    }
  }
  found.erase(found.begin());
  return found;
}

// cBEProfileLib::equipMissingDefaults
void Clothes::WearMissing() {
  for (const Pair& p : usual_) {
    if (!CoveredUnder(p.first, 0)) Set(p.second, true);
  }
}

bool Clothes::Wear(i32 id, bool on) {
  if (cheat_ || !Find(id)) return false;
  Set(id, on);
  Get(id)->worn = on;
  WearMissing();
  bool again = false;  // cBEProfileLib::checkRuleBolts
  for (const Piece& p : pieces_) {
    if ((p.flags & Piece::kRulesAgain) == 0 || !p.worn) continue;
    again = true;
    Follow(p.id, true);
  }
  if (again) WearMissing();
  steps_ = 0;
  return true;
}

std::string Clothes::Text() const {
  std::string text;
  for (size_t i = 0; i < first_.size(); ++i) {
    if (pieces_[i].worn != first_[i]) text += std::format("{}{}", pieces_[i].worn ? '+' : '-', pieces_[i].id);
  }
  return text;
}

bool Clothes::Read(std::string_view text) {
  if (cheat_) return text.empty();
  const Worn before = WornNow();
  Put(first_);
  for (size_t at = 0; at < text.size();) {
    const bool on = text[at] == '+';
    i32 id = -1;
    const auto [end, problem] = std::from_chars(text.data() + at + 1, text.data() + text.size(), id);
    if ((!on && text[at] != '-') || problem != std::errc() || id < 0) {
      Put(before);
      return false;
    }
    if (Piece* piece = Get(id)) piece->worn = on;
    at = static_cast<size_t>(end - text.data());
  }
  WearMissing();
  steps_ = 0;
  return true;
}

OutfitFiles Clothes::Files() const {
  Clothes riding = *this;
  for (const Pair& p : closeUps_) {  // cBEBoltDB::equipFlaggedBolts
    const Piece* closeUp = Find(p.first);
    if (Piece* other = riding.Get(p.second); closeUp && closeUp->worn && other) other->worn = true;
  }
  if (Piece* always = riding.Get(kAlwaysWorn); always && !cheat_) always->worn = true;

  OutfitFiles files;
  const auto add = [](auto& to, auto item) {
    if (std::find(to.begin(), to.end(), item) == to.end()) to.push_back(std::move(item));
  };
  for (const Piece& piece : riding.pieces_) {
    if (!piece.worn) continue;
    if (!piece.model.empty()) add(files.models, OutfitFiles::Model{piece.model, piece.modelName, piece.simplerNames});
    if (piece.kind != 255 && !piece.texture.empty()) {
      const std::string texture = FilledIn(piece, riding.pieces_);
      add(files.textures, texture);
      files.kinds.resize(files.textures.size(), piece.kind), files.wearers.resize(files.textures.size());
      files.wearers[static_cast<size_t>(std::find(files.textures.begin(), files.textures.end(), texture) - files.textures.begin())].push_back(piece.id);
    }
    if (piece.effect != -1) files.effects.push_back({piece.effect, {piece.effectPlaces[0], piece.effectPlaces[1]}, piece.id});
  }
  return files;
}

std::vector<std::vector<std::string>> Clothes::Sheets(i32 id, size_t most) const {
  const Piece* const piece = Find(id);
  std::vector<std::vector<std::string>> sheets;
  if (!piece || !piece->SharesTexture()) return sheets;
  std::vector<std::string> same, others;
  for (const Piece& p : pieces_) {
    if (p.kind != piece->kind || !p.SharesTexture() || p.texture.size() != piece->texture.size()) continue;
    bool alike = true, fills = true;
    for (size_t i = 0; i < p.texture.size(); ++i) {
      const bool open = p.texture[i] == '$', own = piece->texture[i] == '$';
      alike = alike && open == own, fills = fills && !(open && own);
    }
    std::vector<std::string>& to = alike ? same : others;
    if ((alike || fills) && std::find(to.begin(), to.end(), p.texture) == to.end()) to.push_back(p.texture);
  }
  const auto some = [&](std::vector<std::string>& of) {  // from all over the list
    std::vector<std::string> few;
    for (size_t i = 0; i < std::min(of.size(), most); ++i) few.push_back(of[i * of.size() / std::min(of.size(), most)]);
    of = std::move(few);
  };
  some(same), some(others);
  for (const std::string& other : others) {
    std::vector<std::string>& row = sheets.emplace_back();
    for (std::string name : same) {
      for (size_t i = 0; i < name.size(); ++i) {
        if (name[i] == '$') name[i] = other[i];
      }
      row.push_back(std::move(name));
    }
  }
  return sheets;
}

}  // namespace ssx::online::ssx3
