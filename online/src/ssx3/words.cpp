#include "words.h"

#include "bx/hashname.h"
#include "bytes.h"
#include "ssx/platform/filesystem.h"

#include <algorithm>

namespace ssx::online::ssx3 {
namespace {

void AddUtf8(std::string& to, u32 c) {
  if (c < 0x80) {
    to.push_back(static_cast<char>(c));
  } else if (c < 0x800) {
    to.push_back(static_cast<char>(0xC0 | c >> 6));
    to.push_back(static_cast<char>(0x80 | (c & 0x3F)));
  } else {
    to.push_back(static_cast<char>(0xE0 | c >> 12));
    to.push_back(static_cast<char>(0x80 | (c >> 6 & 0x3F)));
    to.push_back(static_cast<char>(0x80 | (c & 0x3F)));
  }
}

}  // namespace

Words::Words(const std::string& filesDir) {
  for (const char* file : {"DATA/LOCALE/CMNAMER.LOC", "DATA/LOCALE/FEAMER.LOC", "DATA/LOCALE/OVAMER.LOC"}) {
    if (std::vector<u8> bytes; platform::ReadFile(platform::JoinPath(filesDir, file), bytes)) files_.push_back(std::move(bytes));
  }
}

std::string Words::Find(const std::string& name) const {
  std::string text;
  for (const char16_t c : Letters(game::GetHashValue32(name.c_str()))) AddUtf8(text, c);
  return text;
}

std::u16string Words::Letters(u32 hash) const {
  constexpr size_t kMostLetters = 512;
  for (const std::vector<u8>& file : files_) {
    // A header, the strings' hashes with their numbers, then the strings: where each begins, and 16-bit letters.
    const Bytes d(file);
    const size_t table = d.U32(4), strings = d.U32(16), count = d.U32(strings + 12);
    if (!d.Has(strings, 16) || count > d.Size() / 4) continue;
    const size_t pairs = table + d.U32(table + 4);
    for (size_t i = 0; i < count && pairs + i * 8 < strings; ++i) {
      if (d.U32(pairs + i * 8) != hash) continue;
      const size_t number = d.U32(pairs + i * 8 + 4);
      if (number >= count) break;
      std::u16string text;
      for (size_t at = strings + d.U32(strings + 16 + number * 4), end = at + kMostLetters * 2; at < end && d.U16(at) != 0; at += 2) text += static_cast<char16_t>(d.U16(at));
      return text;
    }
  }
  return {};
}

}  // namespace ssx::online::ssx3
