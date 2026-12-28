#include "ssx/core/json.h"

#include "ssx/core/types.h"

#include <algorithm>
#include <charconv>
#include <format>

namespace ssx {
namespace {

constexpr int kDeepest = 32;  // lists in lists; nobody writes more, and each level takes stack

class Parser {
public:
  Parser(std::string_view text, std::string& error) : text_(text), error_(error) {}

  bool Document(JsonValue& out) {
    if (text_.starts_with("\xEF\xBB\xBF")) at_ = 3;
    if (!Value(out, 0)) return false;
    Space();
    return at_ == text_.size() || Fail("there is something after the end");
  }

private:
  bool Fail(std::string_view what) {
    const size_t end = std::min(at_, text_.size());
    error_ = std::format("line {}: {}", 1 + std::count(text_.begin(), text_.begin() + static_cast<std::ptrdiff_t>(end), '\n'), what);
    return false;
  }
  void Space() {
    while (at_ < text_.size() && (text_[at_] == ' ' || text_[at_] == '\t' || text_[at_] == '\n' || text_[at_] == '\r')) ++at_;
  }
  bool Take(char c) {
    Space();
    if (at_ >= text_.size() || text_[at_] != c) return false;
    ++at_;
    return true;
  }

  bool Value(JsonValue& out, int depth) {
    if (depth > kDeepest) return Fail("too many lists inside each other");
    Space();
    if (at_ >= text_.size()) return Fail("it ends too early");
    switch (text_[at_]) {
      case '{': return Object(out, depth);
      case '[': return Array(out, depth);
      case '"': out.type = JsonValue::Type::String; return String(out.text);
      default: break;
    }
    for (const auto& [word, type, value] : {std::tuple{"true", JsonValue::Type::Bool, true}, {"false", JsonValue::Type::Bool, false}, {"null", JsonValue::Type::Null, false}}) {
      if (!text_.substr(at_).starts_with(word)) continue;
      at_ += std::string_view(word).size();
      out.type = type, out.boolean = value;
      return true;
    }
    const char* const begin = text_.data() + at_;
    const auto [end, problem] = std::from_chars(begin, text_.data() + text_.size(), out.number);
    const char last = end > begin ? end[-1] : '\0';
    // from_chars also knows "inf" and "nan", which JSON doesn't.
    if (problem != std::errc() || !((last >= '0' && last <= '9') || last == '.') || !(*begin == '-' || (*begin >= '0' && *begin <= '9')))
      return Fail("a value was expected (text goes in \"quotes\")");
    out.type = JsonValue::Type::Number;
    at_ += static_cast<size_t>(end - begin);
    return true;
  }

  bool Object(JsonValue& out, int depth) {
    out.type = JsonValue::Type::Object;
    ++at_;
    while (!Take('}')) {
      if (!out.members.empty()) {
        if (!Take(',')) return Fail("a comma or } is missing");
        if (Take('}')) return true;
      }
      Space();
      if (at_ >= text_.size() || text_[at_] != '"') return Fail("a name in \"quotes\" was expected");
      auto& [name, value] = out.members.emplace_back();
      if (!String(name)) return false;
      if (!Take(':')) return Fail(std::format("a : is missing after \"{}\"", name.substr(0, 40)));
      if (!Value(value, depth + 1)) return false;
    }
    return true;
  }

  bool Array(JsonValue& out, int depth) {
    out.type = JsonValue::Type::Array;
    ++at_;
    while (!Take(']')) {
      if (!out.items.empty()) {
        if (!Take(',')) return Fail("a comma or ] is missing");
        if (Take(']')) return true;
      }
      if (!Value(out.items.emplace_back(), depth + 1)) return false;
    }
    return true;
  }

  bool Hex4(u32& out) {
    if (text_.size() - at_ < 4) return false;
    const char* const begin = text_.data() + at_;
    const auto [end, problem] = std::from_chars(begin, begin + 4, out, 16);
    at_ += 4;
    return problem == std::errc() && end == begin + 4;
  }

  bool String(std::string& out) {
    ++at_;
    while (at_ < text_.size()) {
      const char c = text_[at_++];
      if (c == '"') return true;
      if (c == '\n') return --at_, Fail("a \" is missing at the end of a text");
      if (c != '\\') {
        out += c;
        continue;
      }
      if (at_ >= text_.size()) break;
      switch (const char e = text_[at_++]) {
        case '"': case '\\': case '/': out += e; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'n': out += '\n'; break;
        case 'r': out += '\r'; break;
        case 't': out += '\t'; break;
        case 'u': {
          u32 code = 0;
          if (!Hex4(code)) return Fail("four digits were expected after \\u");
          if (code >= 0xD800 && code < 0xDC00 && text_.substr(at_).starts_with("\\u")) {
            const size_t before = at_;
            u32 low = 0;
            at_ += 2;
            if (Hex4(low) && low >= 0xDC00 && low < 0xE000) code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
            else at_ = before;
          }
          if (code >= 0xD800 && code < 0xE000) code = 0xFFFD;  // half a letter
          if (code < 0x80) {
            out += static_cast<char>(code);
          } else if (code < 0x800) {
            out += static_cast<char>(0xC0 | (code >> 6)), out += static_cast<char>(0x80 | (code & 0x3F));
          } else if (code < 0x10000) {
            out += static_cast<char>(0xE0 | (code >> 12)), out += static_cast<char>(0x80 | ((code >> 6) & 0x3F)), out += static_cast<char>(0x80 | (code & 0x3F));
          } else {
            out += static_cast<char>(0xF0 | (code >> 18)), out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F)), out += static_cast<char>(0x80 | (code & 0x3F));
          }
          break;
        }
        default: return Fail("a \\ in a text has to be written \\\\");
      }
    }
    return Fail("it ends in the middle of a text");
  }

  std::string_view text_;
  std::string& error_;
  size_t at_ = 0;
};

}  // namespace

const JsonValue* JsonValue::Find(std::string_view name) const {
  for (auto it = members.rbegin(); it != members.rend(); ++it) {
    if (it->first == name) return &it->second;
  }
  return nullptr;
}

const std::string* JsonValue::Text(std::string_view name) const {
  const JsonValue* v = Find(name);
  return v && v->type == Type::String ? &v->text : nullptr;
}

bool ParseJson(std::string_view text, JsonValue& out, std::string& error) {
  out = {};
  return Parser(text, error).Document(out);
}

std::string JsonQuoted(std::string_view text) {
  std::string out = "\"";
  for (const char c : text) {
    if (c == '"' || c == '\\') out += '\\', out += c;
    else if (static_cast<unsigned char>(c) < 0x20) out += c == '\n' ? "\\n" : " ";
    else out += c;
  }
  return out + '"';
}

}  // namespace ssx
