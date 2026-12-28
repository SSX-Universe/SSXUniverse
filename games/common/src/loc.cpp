#include "ssx/games/common/loc.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <format>
#include <map>
#include <optional>

namespace ssx::games::common {
namespace {

using Bytes = std::vector<u8>;

u32 Le32(std::span<const u8> d, size_t at) { return d[at] | (u32{d[at + 1]} << 8) | (u32{d[at + 2]} << 16) | (u32{d[at + 3]} << 24); }
void PutLe32(Bytes& d, size_t at, u32 v) {
  for (int i = 0; i < 4; ++i) d[at + static_cast<size_t>(i)] = static_cast<u8>(v >> (8 * i));
}

// Halves of a pair that stand alone go through as they are, so that nothing of a file is lost.
std::string FromUtf16(std::span<const u8> d, size_t at) {
  std::string out;
  for (; at + 2 <= d.size(); at += 2) {
    u32 c = d[at] | (u32{d[at + 1]} << 8);
    if (c == 0) break;
    if (c >= 0xD800 && c < 0xDC00 && at + 4 <= d.size() && (d[at + 3] & 0xFC) == 0xDC) {
      c = 0x10000 + ((c - 0xD800) << 10) + ((d[at + 2] | (u32{d[at + 3]} << 8)) - 0xDC00);
      at += 2;
    }
    if (c < 0x80) out += static_cast<char>(c);
    else if (c < 0x800) out += static_cast<char>(0xC0 | c >> 6), out += static_cast<char>(0x80 | (c & 63));
    else if (c < 0x10000) out += static_cast<char>(0xE0 | c >> 12), out += static_cast<char>(0x80 | (c >> 6 & 63)), out += static_cast<char>(0x80 | (c & 63));
    else out += static_cast<char>(0xF0 | c >> 18), out += static_cast<char>(0x80 | (c >> 12 & 63)), out += static_cast<char>(0x80 | (c >> 6 & 63)), out += static_cast<char>(0x80 | (c & 63));
  }
  return out;
}

Bytes ToUtf16(std::string_view s) {
  Bytes out;
  const auto put = [&](u32 c) { out.push_back(static_cast<u8>(c)), out.push_back(static_cast<u8>(c >> 8)); };
  for (size_t i = 0; i < s.size();) {
    const u8 first = static_cast<u8>(s[i++]);
    const int more = first < 0x80 ? 0 : first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : -1;
    u32 c = more == 0 ? first : first & (0x3Fu >> std::max(more, 0));
    for (int k = 0; k < more; ++k) {
      if (i >= s.size() || (static_cast<u8>(s[i]) & 0xC0) != 0x80) {
        c = 0xFFFD;
        break;
      }
      c = c << 6 | (static_cast<u8>(s[i++]) & 63);
    }
    if (more < 0 || c > 0x10FFFF) c = 0xFFFD;
    if (c == 0) continue;  // it would end the text
    if (c >= 0x10000) put(0xD800 + ((c - 0x10000) >> 10)), put(0xDC00 + ((c - 0x10000) & 0x3FF));
    else put(c);
  }
  return out;
}

struct Layout {
  size_t texts = 0;           // of LOCL
  u32 count = 0;
  std::vector<u32> hashes;
  std::vector<u32> entries;   // which of LOCL's each index is
};

bool ReadLayout(std::span<const u8> d, Layout& out) {
  if (d.size() < 36 || std::memcmp(d.data(), "LOCH", 4) != 0) return false;
  out.texts = Le32(d, 16);
  if (out.texts < 20 || out.texts > d.size() - 16 || std::memcmp(d.data() + out.texts, "LOCL", 4) != 0) return false;
  out.count = Le32(d, out.texts + 12);
  if (out.count > (d.size() - out.texts - 16) / 4) return false;
  for (u32 i = 0; i < out.count; ++i) {
    if (Le32(d, out.texts + 16 + size_t{i} * 4) >= d.size() - out.texts) return false;
  }
  if (std::memcmp(d.data() + 20, "LOCT", 4) == 0) {
    for (size_t at = 36; at + 8 <= out.texts; at += 8) {
      if (Le32(d, at + 4) >= out.count) return false;
      out.hashes.push_back(Le32(d, at)), out.entries.push_back(Le32(d, at + 4));
    }
  } else {
    for (u32 i = 0; i < out.count; ++i) out.entries.push_back(i);
  }
  return true;
}

// The table's rows, however a spreadsheet wrote them: quotes round what has a comma, a quote or a new line in it.
std::vector<std::vector<std::string>> Rows(std::string_view s) {
  if (s.starts_with("\xEF\xBB\xBF")) s.remove_prefix(3);
  // Some countries' spreadsheets part them otherwise. The first two cells never have one of these themselves.
  const size_t mark = s.find_first_of(",;\t\n");
  const char comma = mark == std::string_view::npos || s[mark] == '\n' ? ',' : s[mark];
  std::vector<std::vector<std::string>> rows(1, {""});
  bool quoted = false;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    std::string& cell = rows.back().back();
    if (quoted) {
      if (c != '"') cell += c;
      else if (i + 1 < s.size() && s[i + 1] == '"') cell += '"', ++i;
      else quoted = false;
    } else if (c == '"' && cell.empty()) {
      quoted = true;
    } else if (c == comma) {
      rows.back().emplace_back();
    } else if (c == '\n') {
      rows.push_back({""});
    } else if (c != '\r') {
      cell += c;
    }
  }
  return rows;
}

std::optional<u32> Number(std::string_view s) {
  while (!s.empty() && s.front() == ' ') s.remove_prefix(1);
  while (!s.empty() && s.back() == ' ') s.remove_suffix(1);
  const bool hex = s.starts_with("0x") || s.starts_with("0X");
  if (hex) s.remove_prefix(2);
  u32 v = 0;
  const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), v, hex ? 16 : 10);
  if (s.empty() || error != std::errc() || end != s.data() + s.size()) return {};
  return v;
}

// Spreadsheets write a line's end their own way; the games only have the one.
std::string OneKindOfLine(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '\r' || i + 1 >= s.size() || s[i + 1] != '\n') out += s[i];
  }
  return out;
}

}  // namespace

bool ReadLoc(std::span<const u8> d, LocFile& out) {
  Layout l;
  if (!ReadLayout(d, l)) return false;
  out = {};
  out.hashed = !l.hashes.empty();
  for (size_t i = 0; i < l.entries.size(); ++i) {
    out.texts.push_back({out.hashed ? l.hashes[i] : 0, FromUtf16(d, l.texts + Le32(d, l.texts + 16 + size_t{l.entries[i]} * 4))});
  }
  return true;
}

std::string LocToCsv(const LocFile& loc) {
  std::string csv = "\xEF\xBB\xBFindex,hash,text\r\n";  // the mark tells spreadsheets that it is UTF-8
  for (size_t i = 0; i < loc.texts.size(); ++i) {
    csv += std::format("{},{},\"", i, loc.hashed ? std::format("0x{:08X}", loc.texts[i].hash) : "");
    for (const char c : loc.texts[i].text) csv += c == '"' ? "\"\"" : std::string(1, c);
    csv += "\"\r\n";
  }
  return csv;
}

int ApplyLocCsv(std::vector<u8>& bytes, const LocFile& original, std::string_view csv) {
  Layout l;
  if (!ReadLayout(bytes, l)) return -1;
  std::map<u32, size_t> byHash;
  for (size_t i = 0; i < l.hashes.size(); ++i) byHash.emplace(l.hashes[i], i);
  int useless = 0, used = 0;
  for (const std::vector<std::string>& row : Rows(csv)) {
    if (row.size() == 1 && row[0].empty()) continue;  // an empty line
    const std::optional<u32> index = Number(row[0]), hash = row.size() > 1 ? Number(row[1]) : std::nullopt;
    if (!index && !hash) {
      useless += used == 0 && useless == 0 && row[0].find_first_of("iI") != std::string::npos ? 0 : 1;  // the first line has the names
      continue;
    }
    size_t at = index.value_or(0xFFFFFFFF);
    if (hash && !l.hashes.empty()) {
      const auto found = byHash.find(*hash);
      at = found == byHash.end() ? l.entries.size() : found->second;
    }
    if (row.size() < 3 || at >= l.entries.size()) {
      ++useless;
      continue;
    }
    ++used;
    const std::string text = OneKindOfLine(row[2]);
    if (at < original.texts.size() && OneKindOfLine(original.texts[at].text) == text) continue;
    // At the end, which leaves all others where they are.
    if (bytes.size() % 2 != 0) bytes.push_back(0);
    const size_t place = bytes.size();
    const Bytes wide = ToUtf16(text);
    bytes.insert(bytes.end(), wide.begin(), wide.end());
    bytes.insert(bytes.end(), 4, 0);
    PutLe32(bytes, l.texts + 16 + size_t{l.entries[at]} * 4, static_cast<u32>(place - l.texts));
  }
  if (used == 0 && useless > 0) return -1;
  PutLe32(bytes, l.texts + 4, static_cast<u32>(bytes.size() - l.texts));
  return useless;
}

}  // namespace ssx::games::common
