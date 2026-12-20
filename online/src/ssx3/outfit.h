#pragma once

// What an SSX 3 rider wears: the outfit table (DATA/CHAR/BOLTPS2.DAT), in which every piece is a model, a texture or only a
// rule, and the rules for wearing them together. Ported from the decomp's be/bedbbolt.cpp (the table), bedbprofile.cpp
// (wearing) and beintbolt.cpp (texture names).
#include "ssx/core/types.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::online::ssx3 {

struct OutfitFiles {
  // Paths into archives as the game writes them: "<archive>|<file in it>".
  struct Model {
    std::string file, name;  // the name of the finest of the models in it
    bool operator==(const Model&) const = default;
  };
  std::vector<Model> models;
  std::vector<std::string> textures;
};

// What a rider wears before anything is bought: the ten riders by the game's numbers, and 10 to 29 for the cheat characters,
// who wear all they have. Empty if the table has nothing for them.
OutfitFiles DefaultOutfit(std::span<const u8> table, int rider);

}  // namespace ssx::online::ssx3
