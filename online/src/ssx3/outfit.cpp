#include "outfit.h"

#include "bytes.h"

#include <algorithm>
#include <unordered_map>

namespace ssx::online::ssx3 {
namespace {

constexpr int kRiders = 10;  // with rules about what goes with what; the cheat characters have none
constexpr i32 kAlwaysWorn = 4;
constexpr u32 kOneOfItsKind = 1, kRulesAnyway = 8;

struct Piece {
  i32 id = 0, parent = 0;
  u8 kind = 0;  // of texture; 255 for none
  i32 cost = 0;
  u32 flags = 0;
  std::string modelName, model, texture;
  bool worn = false;
};

// When a piece is put on or taken off, and another is worn or not, a third goes on or comes off.
struct Rule {
  i32 piece = 0, other = 0, target = 0;
  bool on = false, otherWorn = false, targetOn = false;
};

class Wardrobe {
public:
  std::vector<Piece> pieces;
  std::vector<Rule> rules;

  Piece* Find(i32 id) {
    const auto found = byId_.find(id);
    return found != byId_.end() ? &pieces[found->second] : nullptr;
  }
  void Index() {
    for (size_t i = 0; i < pieces.size(); ++i) byId_[pieces[i].id] = i;
  }

  // cBEProfileLib::setBoltEquipped and checkBoltRules. The table is the game's own and its rules come to an end; a damaged
  // one's might not, so there is a limit.
  void Wear(i32 id, bool on) {
    Piece* piece = Find(id);
    if (!piece || ++steps_ > kMostSteps) return;
    const bool was = piece->worn;
    piece->worn = on;
    if (on && was) return;
    if (on && (piece->flags & kOneOfItsKind) != 0) {
      for (const Piece& other : pieces) {
        if (other.parent == piece->parent && other.id != id && (other.worn || (other.flags & kRulesAnyway) != 0)) Wear(other.id, false);
      }
    } else if (!on && (was || (piece->flags & kRulesAnyway) != 0)) {
      for (const Piece& other : pieces) {
        if (other.parent == id) Wear(other.id, false);
      }
    }
    if (on != was) Follow(id, on);
  }

private:
  static constexpr int kMostSteps = 100000;
  void Follow(i32 id, bool on) {
    for (const Rule& rule : rules) {
      if (rule.piece != id || rule.on != on || rule.target == -1) continue;
      if (rule.other != -1) {
        const Piece* other = Find(rule.other);
        if ((other && other->worn) != rule.otherWorn) continue;
      }
      Piece* target = Find(rule.target);
      if (!target || (target->worn == rule.targetOn && (target->worn || (target->flags & kRulesAnyway) == 0))) continue;
      if (rule.target == id) target->worn = rule.targetOn;
      else Wear(rule.target, rule.targetOn);
    }
  }
  std::unordered_map<i32, size_t> byId_;
  int steps_ = 0;
};

std::string Text(const Bytes& d, size_t strings, u32 at) {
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

OutfitFiles DefaultOutfit(std::span<const u8> table, int rider) {
  const Bytes d(table);
  constexpr size_t kPiece = 56, kRule = 12, kPair = 8;
  const size_t count = d.U32(4), piecesAt = 8;
  if (count > d.Size() / kPiece) return {};
  size_t at = piecesAt + count * kPiece;
  size_t starts[3], counts[3];
  for (size_t i = 0; i < 3; ++i) {
    counts[i] = d.U32(at);
    starts[i] = at + 4;
    const size_t size = i == 0 ? kRule : kPair;
    if (counts[i] > d.Size() / size) return {};
    at = starts[i] + counts[i] * size;
  }
  const size_t strings = at + 4;

  Wardrobe w;
  for (size_t i = 0; i < count; ++i) {
    const size_t p = piecesAt + i * kPiece;
    if (static_cast<i8>(d.U8(p)) != rider) continue;
    w.pieces.push_back({.id = d.I16(p + 4), .parent = d.I16(p + 6), .kind = d.U8(p + 3), .cost = d.I16(p + 14), .flags = d.U32(p + 52),
                        .modelName = Text(d, strings, d.U32(p + 24)), .model = Text(d, strings, d.U32(p + 40)), .texture = Text(d, strings, d.U32(p + 44))});
  }
  w.Index();
  if (rider < kRiders) {
    for (size_t i = 0; i < counts[0]; ++i) {
      const size_t r = starts[0] + i * kRule;
      if (static_cast<i8>(d.U8(r)) != rider) continue;
      w.rules.push_back({.piece = d.I16(r + 2), .other = d.I16(r + 6), .target = d.I16(r + 10), .on = d.U8(r + 1) != 0, .otherWorn = d.U8(r + 5) != 0, .targetOn = d.U8(r + 9) != 0});
    }
    for (size_t i = 0; i < counts[2]; ++i) {  // equipDefaultBolts
      const size_t p = starts[2] + i * kPair;
      if (static_cast<i8>(d.U8(p)) == rider) w.Wear(d.I16(p + 6), true);
    }
    for (size_t i = 0; i < w.pieces.size(); ++i) {
      if (w.pieces[i].cost == -1) w.Wear(w.pieces[i].id, true);
    }
    for (size_t i = 0; i < counts[1]; ++i) {  // what is worn on the mountain for what is worn close up
      const size_t p = starts[1] + i * kPair;
      if (static_cast<i8>(d.U8(p)) != rider) continue;
      const Piece* closeUp = w.Find(d.I16(p + 4));
      Piece* riding = w.Find(d.I16(p + 6));
      if (closeUp && closeUp->worn && riding) riding->worn = true;
    }
    if (Piece* always = w.Find(kAlwaysWorn)) always->worn = true;
  } else {
    for (Piece& p : w.pieces) p.worn = true;
  }

  OutfitFiles files;
  const auto add = [](auto& to, auto item) {
    if (std::find(to.begin(), to.end(), item) == to.end()) to.push_back(std::move(item));
  };
  for (const Piece& piece : w.pieces) {
    if (!piece.worn) continue;
    if (!piece.model.empty()) add(files.models, OutfitFiles::Model{piece.model, piece.modelName});
    if (piece.kind != 255 && !piece.texture.empty()) add(files.textures, FilledIn(piece, w.pieces));
  }
  return files;
}

}  // namespace ssx::online::ssx3
