#pragma once

// What an SSX 3 rider wears: the outfit table (DATA/CHAR/BOLTPS2.DAT), in which every piece is a model, a texture, a list
// of other pieces or only a rule, and the rules for wearing them together. Ported from the decomp's be/bedbbolt.cpp (the
// table), be/bedbprofile.cpp (wearing) and be/beintbolt.cpp (choosing, texture names).
#include "ssx/core/types.h"

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ssx::online::ssx3 {

struct OutfitFiles {
  // Paths into archives as the game writes them: "<archive>|<file in it>".
  struct Model {
    std::string file, name;  // the name of the finest of the models in it
    std::array<std::string, 2> simpler;  // and of those for farther away; empty for one that isn't seen from there
    bool operator==(const Model&) const = default;
  };
  std::vector<Model> models;
  std::vector<std::string> textures;
  std::vector<u8> kinds;  // of those (Piece::kind)
  std::vector<std::vector<i32>> wearers;  // and the pieces that are worn with each
  // What of it burns, smokes or sparks: each worn piece's effect kind and its two places (tCharBolt's SpecialID and
  // SpecialIDs; visualfx/boltonfx.cpp makes them emitters).
  struct Effect {
    i32 kind = -1;
    i32 places[2] = {-1, -1};
    i32 piece = -1;
    bool operator==(const Effect&) const = default;
  };
  std::vector<Effect> effects;
};

// A piece of the table (tCharBolt).
struct Piece {
  enum : u32 { kOneOfItsKind = 1, kForSale = 4, kRulesAnyway = 8, kCovers = 0x10, kList = 0x20, kRulesAgain = 0x1000 };
  i32 id = 0, parent = 0;
  i32 list = 0;    // the one it is in, -1 for the first (GroupID)
  i32 order = 0;   // in that list
  u8 kind = 0;     // of texture; 255 for none
  i8 effect = -1;  // what it gives off (SpecialID), -1 for nothing
  i8 effectPlaces[2] = {-1, -1};
  i32 cost = 0;
  u32 flags = 0;
  std::string name, icon, modelName, model, texture;
  std::array<std::string, 2> simplerNames;  // the models for farther away (tCharBolt::ModelNames, whose fourth is never used)
  bool worn = false;

  bool IsBoard() const { return kind == 4; }
  // Whether its texture is another piece's as well, such as the trousers' for a jacket: which one that is fills in the name.
  bool SharesTexture() const { return texture.find('$') != std::string::npos; }
  bool CanBePainted() const { return CanBeChosen() && !IsBoard() && kind < 7 && !texture.empty(); }
  bool IsList() const { return (flags & kList) != 0; }
  bool Shows() const { return !model.empty() || (kind != 255 && !texture.empty()) || effect != -1; }
  bool CanBeChosen() const { return (flags & kForSale) != 0 && !IsList() && !name.empty() && Shows(); }
};

// All one rider has, and what of it they wear. The game allows only so many polygons at once (ItemLimitWeight and
// gMaxRowWidth), for the PS2's memory; there is no such limit here.
class Clothes {
public:
  // In what they wear before anything is bought: the ten riders by the game's numbers, and 10 to 29 for the cheat
  // characters, who wear all they have. Empty if the table has nothing for them.
  Clothes(std::span<const u8> table, int rider);

  const std::vector<Piece>& Pieces() const { return pieces_; }
  const Piece* Find(i32 id) const;
  // The lists within a list, and those within them.
  std::vector<i32> ListsIn(i32 list) const;
  // Whether there is anything to choose, which cheat characters don't have.
  bool HasChoice() const;
  // Puts a piece on or takes it off, with all that the rules make of it (cBEBoltInterface::setEquipped). False, with
  // nothing changed, if that can't be.
  bool Wear(i32 id, bool on);

  // What is worn, as it differs from what they wear at first: "+564-458", by the pieces' ids, so that it stays the same
  // whatever else is in the table. Empty for no difference.
  std::string Text() const;
  // From such a text. What isn't known is left out.
  bool Read(std::string_view text);

  OutfitFiles Files() const;
  // For a piece that shares its texture: the files there are for it, by which piece of this kind is worn (across), and which of
  // the other kind with it (down), at most so many of each. Empty if there are none.
  std::vector<std::vector<std::string>> Sheets(i32 id, size_t most) const;

private:
  // Which piece is worn and which isn't, in their order.
  using Worn = std::vector<bool>;
  Worn WornNow() const;
  void Put(const Worn& worn);
  Piece* Get(i32 id) { return const_cast<Piece*>(Find(id)); }
  void Set(i32 id, bool on);
  void Follow(i32 id, bool on);
  void WearMissing();
  bool CoveredUnder(i32 id, int depth) const;

  // When a piece is put on or taken off, and another is worn or not, a third goes on or comes off.
  struct Rule {
    i32 piece = 0, other = 0, target = 0;
    bool on = false, otherWorn = false, targetOn = false;
  };
  struct Pair {
    i32 first = 0, second = 0;
  };
  bool cheat_ = false;
  std::vector<Piece> pieces_;
  std::unordered_map<i32, size_t> byId_;
  std::vector<Rule> rules_;
  std::vector<Pair> closeUps_;  // what is worn on the mountain for what is worn close up
  std::vector<Pair> usual_;     // under each of the first something is always worn: the second if nothing else is
  Worn first_;
  int steps_ = 0;
};

}  // namespace ssx::online::ssx3
