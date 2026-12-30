#pragma once

// What a name in an archive from a stranger has to be, for the readers here.
#include "ssx/core/types.h"

#include <algorithm>
#include <cstring>
#include <string>

namespace ssx::vfs {

// Whether every part of a path is a plain name that any of our systems can have.
inline bool SafeName(const std::string& name) {
  if (name.empty() || name.size() > 160) return false;
  for (size_t at = 0; at <= name.size();) {
    const size_t end = std::min(name.find('/', at), name.size());
    const std::string part = name.substr(at, end - at);
    // Windows drops a dot or a space at the end, so that such a name is another one's.
    if (part.empty() || part.back() == '.' || part.back() == ' ') return false;
    at = end + 1;
  }
  return std::none_of(name.begin(), name.end(), [](char c) { return static_cast<u8>(c) < 32 || std::strchr(":*?\"<>|", c) != nullptr; });
}

inline bool ValidUtf8(const std::string& s) {
  for (size_t i = 0; i < s.size();) {
    const u8 c = static_cast<u8>(s[i]);
    const size_t more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 9;
    if (more == 9 || s.size() - i <= more) return false;
    for (size_t k = 1; k <= more; ++k) {
      if ((static_cast<u8>(s[i + k]) & 0xC0) != 0x80) return false;
    }
    i += more + 1;
  }
  return true;
}

}  // namespace ssx::vfs
