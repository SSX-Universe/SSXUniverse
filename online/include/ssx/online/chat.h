// What players of a party say to each other in the lobby, and what of it is shown. Everything is filtered on the way out and
// again on every machine it gets to, as what arrives is never trusted.
#pragma once

#include "ssx/core/types.h"

#include <string>
#include <string_view>

namespace ssx::online {

inline constexpr size_t kChatMaxChars = 120;               // that can be typed
inline constexpr size_t kChatMaxBytes = kChatMaxChars * 3;  // of UTF-8, which is what others are held to

// Valid text on one line that fits, with stars in place of swearing, slurs, links, addresses and phone numbers. Empty if nothing is
// left of it. Words are found in other spellings too: sh1t, s.h.i.t, shiiit, letters of other alphabets that look the same.
// The same again changes nothing more.
std::string FilterChat(std::string_view text);

}  // namespace ssx::online
