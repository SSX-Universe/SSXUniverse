#pragma once

#include "ssx/core/types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::games::common {

// The games' texts (.LOC): LOCH, in newer ones LOCT (a hash for each text), and LOCL with the texts in UTF-16. The layout and what a
// text's index is are as in SSX-Library's LOC.cs, so that tools made with it say the same.
struct LocText {
  u32 hash = 0;
  std::string text;  // UTF-8
};
struct LocFile {
  bool hashed = false;
  std::vector<LocText> texts;  // by index: in the order of the hashes where there are any
};
bool ReadLoc(std::span<const u8> bytes, LocFile& out);

// As a table for mods: "index,hash,text" and a line for each, in UTF-8. The hash is empty where the file has none.
std::string LocToCsv(const LocFile& loc);

// Puts the texts of such a table in. One is found by its hash, or by its index where the table has no hash. Lines that say what
// `original` does change nothing, so that a table can have all of the game's texts and still leave other mods' alone. Returns how
// many lines there are of no use; -1 if either isn't what it should be.
int ApplyLocCsv(std::vector<u8>& bytes, const LocFile& original, std::string_view csv);

}  // namespace ssx::games::common
