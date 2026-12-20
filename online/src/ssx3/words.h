#pragma once

// SSX 3's own words, from the player's install (DATA/LOCALE/*.LOC; the decomp's util/localefile.cpp).
#include "ssx/core/types.h"

#include <string>
#include <string_view>
#include <vector>

namespace ssx::online::ssx3 {

class Words {
public:
  explicit Words(const std::string& filesDir);
  // By the name the game gives it, such as "kT_BoltHeader_Boards". Empty if there is none.
  std::string Find(const std::string& name) const;
  // By the hash of that name, as the game itself has them.
  std::u16string Letters(u32 hash) const;

private:
  std::vector<std::vector<u8>> files_;
};

}  // namespace ssx::online::ssx3
