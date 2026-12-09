#pragma once

#include <string_view>

namespace ssx::render {

// Decodes one code point from UTF-8 and advances `i`. Malformed input yields U+FFFD
// and consumes one byte, so the loop always makes progress.
inline char32_t DecodeUtf8(std::string_view s, size_t& i) {
  const unsigned char c0 = static_cast<unsigned char>(s[i]);
  auto cont = [&](size_t k) -> int {
    if (i + k >= s.size()) return -1;
    const unsigned char c = static_cast<unsigned char>(s[i + k]);
    return (c & 0xC0) == 0x80 ? (c & 0x3F) : -1;
  };
  if (c0 < 0x80) {
    ++i;
    return c0;
  }
  if ((c0 & 0xE0) == 0xC0) {
    const int a = cont(1);
    if (a >= 0) {
      i += 2;
      return static_cast<char32_t>(((c0 & 0x1F) << 6) | a);
    }
  } else if ((c0 & 0xF0) == 0xE0) {
    const int a = cont(1), b = cont(2);
    if (a >= 0 && b >= 0) {
      i += 3;
      return static_cast<char32_t>(((c0 & 0x0F) << 12) | (a << 6) | b);
    }
  } else if ((c0 & 0xF8) == 0xF0) {
    const int a = cont(1), b = cont(2), c = cont(3);
    if (a >= 0 && b >= 0 && c >= 0) {
      i += 4;
      return static_cast<char32_t>(((c0 & 0x07) << 18) | (a << 12) | (b << 6) | c);
    }
  }
  ++i;
  return 0xFFFD;
}

}  // namespace ssx::render
